# MITA GPIO — design

Date: 2026-12-01
Status: implemented (v0.1.0)
Package: `github.com/mitalang/gpio` (third-party, not core)

## Intent

A small GPIO package for MITA that works on Linux SBCs and ESP32-family
boards through one public API, in both the bytecode VM and `mita sada`
native builds.

## Why

MITA can read and write files through ports, but it has no GPIO layer.
Users want to export a pin, set its direction, read/write/toggle it, and
run the same program in the VM, as a native Linux binary, and on an ESP32
built with ESP-IDF.

## Goals

- Package `gpio` v0.1.0: `mita.pkg` + `gpio.mita`.
- One backend-agnostic public API in `gpio.mita`.
- Linux backend: sysfs at `/sys/class/gpio` using `open-output-file` /
  `write-string` / `close-port` for writes and `sys_read_file` /
  `sys_file_exists` for reads. No C shim, no build step.
- ESP32 backend: a real ESP-IDF component (`driver/gpio.h`) exposed to MITA
  through `mite`; no sysfs emulation and no VFS.
- Every operation has an `-at root` form for tests and custom roots; the
  default root is `/sys/class/gpio` (ignored by the ESP32 backend).
- Examples, API docs, fake-sysfs tests for VM + native, and a host test for
  the ESP32 component.

## Non-goals for v0.1

- `/dev/gpiochip` ioctl backend (modern Linux chardev; roadmap).
- PWM, I2C, SPI, interrupts, edge waiting.
- Modifying the MITA core.

## Approaches considered

1. `sys_write_file` / `sys_read_file` only — simplest, but the native
   runtime has no `sys_write_file`, so native Linux is impossible.
2. Custom C shim called through `mite` on Linux — works, but adds a
   per-architecture `.so` build step for no gain over ports.
3. ESP32 sysfs-compatible VFS — same MITA code, but it emulates a
   filesystem on a chip that has none; rejected in favour of direct IDF.
4. **Backend split — chosen.**
   - `gpio.mita`: public API, no platform calls.
   - `linux.mita`: sysfs backend via MITA ports.
   - `esp32.mita`: IDF backend via `mite` (`gpio_export`, `gpio_write`, …).
   - `esp32/mita_gpio_idf.c`: ESP-IDF component that implements those
     `mite` names with `gpio_config` / `gpio_set_level` / `gpio_get_level`.
5. `/dev/gpiochip` ioctl — deferred; needs a C shim or core support.

## Why the ESP32 component works

The native runtime omits `mita_ffi_int` / `mita_ffi_str` when compiled with
`MITA_ESP_IDF=1`. The generated ESP-IDF `main` component sets that define.
The GPIO component is added to the same `main` component and defines
`mita_ffi_int`; the MITA object calls it for every `mite` expression. The
component dispatches on the function-name string:

| `mite` name | IDF call |
|---|---|
| `gpio_export` | `gpio_config` (input), mark exported |
| `gpio_unexport` | `gpio_reset_pin` |
| `gpio_exported` | exported table lookup |
| `gpio_direction` | `gpio_set_direction` |
| `gpio_active_low` | per-pin flag |
| `gpio_edge` | per-pin flag (interrupt dispatch is v0.2) |
| `gpio_read` | `gpio_get_level`, xor active-low |
| `gpio_write` | `gpio_set_level`, xor active-low |
| `gpio_delay` | `vTaskDelay` |

The override was validated on the host: a program calling `mite` linked
against a `MITA_ESP_IDF` runtime plus a component defining `mita_ffi_int`
printed the component's value.

Limitation: on ESP32 this component owns `mita_ffi_int`, so other `mite`
calls in the same firmware are not available until the core grows an FFI
registry. The README says so.

## API

Default root is `/sys/class/gpio`.

| Function | Meaning |
|---|---|
| `(gpio/root)` | default root string |
| `(gpio/export pin)` / `(gpio/export-at root pin)` | export, idempotent |
| `(gpio/unexport pin)` / `(gpio/unexport-at root pin)` | unexport, idempotent |
| `(gpio/exported? pin)` / `(gpio/exported-at? root pin)` | is the pin exported |
| `(gpio/direction pin dir)` / `(gpio/direction-at root pin dir)` | `"in"` or `"out"` |
| `(gpio/active-low pin flag)` / `...-at` | write `active_low` |
| `(gpio/edge pin edge)` / `...-at` | `"none"`, `"rising"`, `"falling"`, `"both"` |
| `(gpio/read pin)` / `(gpio/read-at root pin)` | `1` or `0` |
| `(gpio/write pin value)` / `(gpio/write-at root pin value)` | write 1/0, returns 1/0 |
| `(gpio/toggle pin)` / `(gpio/toggle-at root pin)` | read, write inverse, return new value |
| `(gpio/setup pin dir)` / `(gpio/setup-at root pin dir)` | export + direction |
| `(gpio/with pin dir thunk)` / `(gpio/with-at root pin dir thunk)` | setup, call thunk, always unexport |
| `(gpio/blink-at root pin times delay)` | 1, delay, 0, repeat |
| `(gpio/wait-at root pin expected timeout-ms delay)` | poll until expected or timeout |

Notes:

- Values are normalized: `0`, `nye`, and `nil` become 0; everything else 1.
- `read` asks the backend for `0`/`1`/`-1`; `-1` becomes a clean `gpio`
  error naming the pin.
- `with-at` uses `plataunta` so unexport runs on error.
- `blink`/`wait` take a zero-argument delay thunk. This keeps the public API
  free of platform-specific sleep calls; the Linux example passes a
  `usleep` thunk, the ESP32 example passes `gpio_delay`.
- No global mutable root: default wrappers call `-at "/sys/class/gpio"`.
- The library uses plain top-level `sada` definitions named `gpio/...` (no
  `tigasada`, no `movoin` inside the library), because the native backend
  does not implement either form. Native users pass the files explicitly.

## Repository layout

```text
gpio/
├── mita.pkg
├── gpio.mita            # public API
├── linux.mita           # sysfs backend
├── esp32.mita           # IDF backend
├── gpio_linux.mita      # VM bundle: movoin gpio.mita + linux.mita
├── gpio_esp32.mita      # VM bundle: movoin gpio.mita + esp32.mita
├── README.md
├── LICENSE
├── .gitignore
├── docs/api.md
├── docs/superpowers/specs/2026-12-01-gpio-design.md
├── examples/
│   ├── read.mita
│   ├── blink.mita          # Linux: delay via libc usleep
│   └── button.mita         # Linux: poll value
├── tests/
│   ├── gpio_test.mita
│   ├── run.sh
│   ├── esp32_host_test.c
│   └── esp32_stub/...
├── esp32/
│   ├── mita_gpio_idf.c
│   └── README.md
└── scripts/esp32-install.sh
```

## Implementation notes

- `gpio.mita`: pin validation (`pin >= 0`), value normalization, backend
  result checks, `with` cleanup, `blink`, `wait`.
- `linux.mita`: path helpers, file write helper, `exported?` via the
  `value` file (both runtimes' `sys_file_exists` is regular-file-only),
  value parse from the first character of `sys_read_file`, write through
  `open-output-file`.
- `esp32.mita`: one-line wrappers around `(mite "mita-gpio" "gpio_*" ...)`;
  the library name is ignored by the component.
- `esp32/mita_gpio_idf.c`: exported table (`GPIO_NUM_MAX`), active-low
  flags, direction, edge strings, argument extraction from `mita_value`,
  `mita_ffi_int` dispatch, `mita_ffi_str` returns nil.
- `scripts/esp32-install.sh <project>` copies the C file into
  `<project>/main/` and inserts it into `idf_component_register(SRCS ...)`
  idempotently. The component has no constructor or startup hook.

## Testing

- `tests/run.sh` builds a fake sysfs tree (`export`, `unexport`,
  `gpio17/{direction,value,active_low,edge}`), runs `gpio_test.mita` in the
  VM, checks the resulting files, then builds and runs the same test with
  `mita sada` and checks them again.
- The test covers export/unexport idempotence, direction, active_low, edge,
  read/write/toggle, `with` cleanup, blink, wait, and missing-pin errors.
- `tests/esp32_stub/` provides minimal ESP-IDF headers; the component is
  compiled with `clang -fsyntax-only`, and a host test links the real
  `MITA_ESP_IDF` runtime to exercise the dispatcher with simulated GPIO
  state.
- A package smoke test publishes to a temporary local registry and runs a
  consumer through `tiga tomo` + `tiga domu`.

## Release

- Init a git repo at `/root/mitalang/gpio`, remote
  `https://github.com/mitalang/gpio.git`; commit locally, no push.
- `mita.pkg` v2 with name `gpio`, version `0.1.0`, no dependencies.
- README documents the path-dependency and local-registry workflows, plus
  the Linux/native/ESP32 commands.
