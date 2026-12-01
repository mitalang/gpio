# ESP32 backend

The ESP32 backend uses **ESP-IDF directly** (`driver/gpio.h`). It does not
emulate sysfs and does not register a VFS.

## How it works

- `esp32.mita` calls `mite` names such as `gpio_export`, `gpio_write`, and
  `gpio_read`.
- `esp32/mita_gpio_idf.c` implements `mita_ffi_int` and dispatches those
  names to `gpio_config`, `gpio_set_direction`, `gpio_set_level`,
  `gpio_get_level`, and `gpio_reset_pin`.
- The MITA runtime omits `mita_ffi_int` when built with `MITA_ESP_IDF=1`,
  which is exactly what `mita sada` sets for generated IDF projects. The
  component therefore becomes the firmware's FFI entry point.
- `gpio_delay` is implemented with `vTaskDelay`; `delay-ms` in
  `esp32.mita` exposes it.

## Build

```bash
mita sada --target esp32c3 gpio.mita esp32.mita app.mita -o build
scripts/esp32-install.sh build
cd build
idf.py build
```

`esp32-install.sh` copies the C file into `build/main/` and adds it to the
`idf_component_register(SRCS ...)` line. The generated project is rewritten
by every `mita sada`, so re-run the script after regenerating it.

The script requires a working ESP-IDF environment (`IDF_PATH`, or
`MITA_IDF_PATH`, plus the usual `idf.py` setup). The component itself has no
extra dependencies beyond `driver`.

## Limitations

- This component owns `mita_ffi_int` in the firmware. Other `mite` calls are
  not available until the MITA core grows an FFI registry.
- `gpio_edge` records the requested edge but does not dispatch interrupts in
  v0.1. Use `gpio/read` polling for now.
- Active-low is applied to reads and writes.
- Pins must be exported before use; `gpio_export` configures the pin as an
  input, and `gpio_direction` switches it to output.
- The host test (`tests/run-esp32-host.sh`) compiles the component against
  stub headers and links the real `MITA_ESP_IDF` runtime, but it is not a
  hardware test.
