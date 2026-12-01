# gpio

GPIO for [MITA](https://github.com/mitalang/mita), with one small API for
Linux SBCs and ESP32-family boards.

- **Linux (VM and native)**: sysfs at `/sys/class/gpio`, pure MITA ports.
  No C shim and no build step.
- **ESP32**: a real ESP-IDF component. `driver/gpio.h` is called directly
  from `mite`; there is no sysfs or VFS emulation.
- **One public API**: `gpio/export`, `gpio/direction`, `gpio/read`,
  `gpio/write`, `gpio/toggle`, `gpio/with`, `gpio/blink`, `gpio/wait`, and
  `-at root` variants for tests and custom roots.

## Files

| File | Purpose |
|---|---|
| `gpio.mita` | public API, no platform calls |
| `linux.mita` | Linux sysfs backend (VM + native) |
| `esp32.mita` | ESP-IDF backend (native ESP32) |
| `gpio_linux.mita` | VM bundle: `gpio.mita` + `linux.mita` |
| `gpio_esp32.mita` | VM bundle: `gpio.mita` + `esp32.mita` |
| `esp32/mita_gpio_idf.c` | ESP-IDF component (defines `mita_ffi_int`) |
| `scripts/esp32-install.sh` | adds the component to a generated IDF project |

## Install

Clone next to your project and use a path dependency:

```lisp
(mita-package
  (name "app")
  (version "0.1.0")
  (main "main.mita")
  (dependencies (dep "gpio" (path "../gpio"))))
```

```lisp
; main.mita
(movoin "gpio_linux.mita")

(display (gpio/read 17))
```

```bash
mita tiga tomo .
mita tiga domu .
```

Without the package manager, load the files directly:

```bash
# VM
mita gpio.mita linux.mita app.mita

# native Linux (no movoin: the native backend does not implement it)
mita sada gpio.mita linux.mita app.mita -o app
./app
```

For a registry, publish the package with `mita tiga valomovo` and depend on
`(dep "gpio" "^0.1.0")`. The GitHub repository is the source; the registry is
a separate `index/` + `packages/` tree.

## Quick start

```lisp
; Blink GPIO 17 on Linux.
(zido ((delay (muhe () (mite "libc.so.6" "usleep" 500000))))
  (in
    (gpio/setup 17 "out")
    (gpio/blink 17 5 delay)
    (gpio/unexport 17)))
```

```lisp
; ESP32: blink GPIO 2.
(gpio/setup 2 "out")
(gpio/blink 2 10 (muhe () (gpio/delay-ms 500)))
(gpio/unexport 2)
```

```bash
# Linux, VM
mita gpio.mita linux.mita examples/blink.mita

# Linux, native
mita sada gpio.mita linux.mita examples/blink.mita -o blink
./blink

# ESP32
mita sada --target esp32c3 gpio.mita esp32.mita examples/esp32_blink.mita -o build
scripts/esp32-install.sh build
cd build && idf.py build
```

The Linux examples default to pin 17; edit the pin for your board. Exporting
usually needs root or membership in the `gpio` group.

## API

Default root: `/sys/class/gpio`.

| Function | Result |
|---|---|
| `(gpio/root)` | default root string |
| `(gpio/export pin)` / `(gpio/export-at root pin)` | `1`, idempotent |
| `(gpio/unexport pin)` / `(gpio/unexport-at root pin)` | `1`, idempotent |
| `(gpio/exported? pin)` / `(gpio/exported-at? root pin)` | `da` / `nye` |
| `(gpio/direction pin "in")` / `...-at` | `1` |
| `(gpio/active-low pin flag)` / `...-at` | `1` |
| `(gpio/edge pin "both")` / `...-at` | `1` |
| `(gpio/read pin)` / `(gpio/read-at root pin)` | `1` or `0` |
| `(gpio/write pin value)` / `(gpio/write-at root pin value)` | `1` or `0` |
| `(gpio/toggle pin)` / `...-at` | new value |
| `(gpio/setup pin dir)` / `...-at` | pin |
| `(gpio/with pin dir thunk)` / `...-at` | thunk result; unexports on exit |
| `(gpio/blink pin times delay)` / `...-at` | `0` |
| `(gpio/wait pin expected timeout-ms delay)` / `...-at` | `da` / `nye` |

Values are normalized: `0`, `nye`, and `nil` are low; everything else is
high. `direction` accepts `"in"` or `"out"`; `edge` accepts `"none"`,
`"rising"`, `"falling"`, or `"both"`. `blink` and `wait` take a
zero-argument delay thunk, or `nil` for no delay. See
[`docs/api.md`](docs/api.md) for details and examples.

## ESP32

ESP32 builds use ESP-IDF directly:

1. `mita sada --target esp32c3 gpio.mita esp32.mita app.mita -o build`
2. `scripts/esp32-install.sh build` copies `esp32/mita_gpio_idf.c` into
   `build/main/` and adds it to `idf_component_register(SRCS ...)`.
3. `cd build && idf.py build`

The component defines `mita_ffi_int` (the MITA runtime omits it when built
with `MITA_ESP_IDF=1`) and dispatches to `gpio_config` / `gpio_set_level` /
`gpio_get_level`. `gpio/delay-ms` uses `vTaskDelay`. See
[`esp32/README.md`](esp32/README.md) for limitations.

## Tests

```bash
MITA=mita tests/run.sh                  # VM + native Linux against a fake sysfs
MITA_ROOT=/path/to/mita tests/run-esp32-host.sh   # ESP-IDF component host test
MITA=mita tests/run-pkg.sh              # local registry publish + consumer
```

`tests/run.sh` builds a fake sysfs tree, runs the same test file in the VM
and as a native binary, and checks the files the library wrote.

## Notes

- Linux support uses sysfs. Pin numbers are the kernel's global sysfs
  numbers, not SoC line numbers; check `gpioinfo` or
  `/sys/kernel/debug/gpio` to map them.
- `/dev/gpiochip` (chardev ioctl) is the modern Linux interface and is
  planned for a later release; it needs either a C shim or core support.
- The native backend does not implement `movoin` or `tigasada`, so native
  builds pass `gpio.mita` and a backend file directly.
- `sys_file_exists` is regular-file-only in both runtimes; the Linux backend
  checks the pin's `value` file, not the pin directory.
- Edge is stored on both backends; interrupt dispatch is not implemented in
  v0.1. Use polling with `gpio/wait`.

## License

MIT. See [LICENSE](LICENSE).
