#!/usr/bin/env bash
# tests/run-esp32-host.sh — host test for the ESP-IDF component.
#
# The component is compiled against stub ESP-IDF headers and linked with the
# real MITA runtime built with -DMITA_ESP_IDF (which omits mita_ffi_int).
set -euo pipefail

repo=$(cd "$(dirname "$0")/.." && pwd)
mita_root=${MITA_ROOT:-}
if [ -z "$mita_root" ]; then
  if [ -d /root/mita/runtime ]; then
    mita_root=/root/mita
  else
    echo "set MITA_ROOT to the MITA checkout" >&2
    exit 1
  fi
fi
cc=${CC:-clang}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/mita-gpio-esp32-host.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

common=(-std=c11 -DMITA_ESP_IDF
        -I "$mita_root/runtime"
        -I "$repo/tests/esp32_stub")

echo "== syntax =="
"$cc" "${common[@]}" -Wall -Wextra -Werror -fsyntax-only "$repo/esp32/mita_gpio_idf.c"

echo "== compile =="
"$cc" "${common[@]}" -Wall -Wextra -Werror -c "$repo/esp32/mita_gpio_idf.c" -o "$tmp/mita_gpio_idf.o"
"$cc" "${common[@]}" -w -c "$mita_root/runtime/mita_runtime.c" -o "$tmp/mita_runtime.o"
"$cc" "${common[@]}" -Wall -Wextra -Werror -c "$repo/tests/esp32_host_test.c" -o "$tmp/esp32_host_test.o"

echo "== link =="
"$cc" "$tmp/esp32_host_test.o" "$tmp/mita_gpio_idf.o" "$tmp/mita_runtime.o" \
      -o "$tmp/esp32_host_test" -lm

echo "== run =="
"$tmp/esp32_host_test"
