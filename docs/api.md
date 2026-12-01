# gpio API

The public API lives in `gpio.mita` and is platform-independent. Load one
backend after it:

- `linux.mita` — Linux sysfs (VM and native).
- `esp32.mita` — ESP-IDF (native ESP32).

Every function that touches a pin has a default-root form and an `-at root`
form. The default root is `/sys/class/gpio`; the ESP32 backend ignores the
root but keeps the same signature.

## Values and errors

- `write` and `active-low` normalize values: `0`, `nye`, and `nil` are `0`;
  every other value is `1`.
- `read` returns `1` or `0`.
- Errors raise a string beginning with `gpio:`. Use `platasi` / `platamuhe`
  to catch them.
- Pins must be non-negative integers. Exported pins must exist before
  `read`, `write`, `direction`, `active-low`, or `edge`.

## Lifecycle

### `(gpio/export pin)` / `(gpio/export-at root pin)`

Exports a pin. Idempotent: exporting an already-exported pin returns `1`
without writing to `export`.

```lisp
(gpio/export 17)              ; => 1
(gpio/exported? 17)           ; => da
```

### `(gpio/unexport pin)` / `(gpio/unexport-at root pin)`

Unexports a pin. Idempotent.

### `(gpio/exported? pin)` / `(gpio/exported-at? root pin)`

Returns `da` or `nye`.

### `(gpio/direction pin direction)` / `(gpio/direction-at root pin direction)`

`direction` is `"in"` or `"out"`. Returns `1`.

### `(gpio/active-low pin flag)` / `(gpio/active-low-at root pin flag)`

Writes `active_low`. Returns `1`. The ESP32 backend applies the flag to
reads and writes.

### `(gpio/edge pin edge)` / `(gpio/edge-at root pin edge)`

`edge` is `"none"`, `"rising"`, `"falling"`, or `"both"`. Returns `1`.
v0.1 stores the edge but does not dispatch interrupts; use polling.

## I/O

### `(gpio/read pin)` / `(gpio/read-at root pin)`

Returns `1` or `0`. Raises when the pin is not exported or the value file
cannot be read.

```lisp
(gpio/read 17)                ; => 0
```

### `(gpio/write pin value)` / `(gpio/write-at root pin value)`

Writes high or low and returns the normalized value.

```lisp
(gpio/write 17 1)             ; => 1
(gpio/write 17 nye)           ; => 0
```

### `(gpio/toggle pin)` / `(gpio/toggle-at root pin)`

Reads the pin, writes the inverse, and returns the new value.

## Convenience

### `(gpio/setup pin direction)` / `(gpio/setup-at root pin direction)`

Exports the pin and sets its direction. Returns the pin.

### `(gpio/with pin direction thunk)` / `(gpio/with-at root pin direction thunk)`

Calls `thunk` with the pin and always unexports it, even when the thunk
raises (`plataunta`). Returns the thunk's result.

```lisp
(gpio/with 17 "out"
  (muhe (pin)
    (in
      (gpio/write pin 1)
      (gpio/read pin))))
```

### `(gpio/blink pin times delay)` / `(gpio/blink-at root pin times delay)`

Writes high, calls `(delay)`, writes low, calls `(delay)`, and repeats
`times` times. `delay` is a zero-argument thunk or `nil`. Returns `0`.

```lisp
(zido ((delay (muhe () (mite "libc.so.6" "usleep" 500000))))
  (gpio/blink 17 5 delay))
```

### `(gpio/wait pin expected timeout-ms delay)` / `(gpio/wait-at root pin expected timeout-ms delay)`

Polls up to `timeout-ms / 10` times until the pin equals `expected`.
`delay` is a zero-argument thunk called between samples; use one that sleeps
about 10 ms. `nil` means no delay (a busy poll). Returns `da` or `nye`.

```lisp
; Wait up to one second for the pin to go high.
(gpio/wait 17 1 1000 (muhe () (mite "libc.so.6" "usleep" 10000)))
```

## Defaults

| Default wrapper | `-at` form |
|---|---|
| `gpio/export` | `gpio/export-at` |
| `gpio/unexport` | `gpio/unexport-at` |
| `gpio/exported?` | `gpio/exported-at?` |
| `gpio/direction` | `gpio/direction-at` |
| `gpio/active-low` | `gpio/active-low-at` |
| `gpio/edge` | `gpio/edge-at` |
| `gpio/read` | `gpio/read-at` |
| `gpio/write` | `gpio/write-at` |
| `gpio/toggle` | `gpio/toggle-at` |
| `gpio/setup` | `gpio/setup-at` |
| `gpio/with` | `gpio/with-at` |
| `gpio/blink` | `gpio/blink-at` |
| `gpio/wait` | `gpio/wait-at` |

## Platform notes

### Linux

The backend uses `/sys/class/gpio`. It needs permission to write `export`
and the pin files; run as root or add the user to the `gpio` group.

### ESP32

Pin numbers are SoC GPIO numbers (`0` through the chip's `GPIO_NUM_MAX - 1`),
not Linux sysfs numbers. The backend ignores the root and calls ESP-IDF
directly.

`esp32.mita` calls `mite` names implemented by
`esp32/mita_gpio_idf.c`:

| `mite` name | IDF call |
|---|---|
| `gpio_export` | `gpio_config` (input) |
| `gpio_unexport` | `gpio_reset_pin` |
| `gpio_exported` | exported table |
| `gpio_direction` | `gpio_set_direction` |
| `gpio_active_low` | per-pin flag |
| `gpio_edge` | per-pin flag |
| `gpio_read` | `gpio_get_level` |
| `gpio_write` | `gpio_set_level` |
| `gpio_delay` | `vTaskDelay` |

`gpio/delay-ms` is an ESP32 convenience wrapper around `gpio_delay`.
