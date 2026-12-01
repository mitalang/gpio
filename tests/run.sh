#!/usr/bin/env bash
# tests/run.sh — fake-sysfs tests for the Linux backend, VM and native.
set -euo pipefail

repo=$(cd "$(dirname "$0")/.." && pwd)
mita=${MITA:-mita}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/mita-gpio-test.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

fail() {
  echo "FAIL: $*" >&2
  exit 1
}

setup() {
  rm -rf "$tmp/root" "$tmp/root2"
  mkdir -p "$tmp/root/gpio17"
  mkdir -p "$tmp/root2/gpio18"
  : > "$tmp/root/export"
  : > "$tmp/root/unexport"
  printf 'in\n'   > "$tmp/root/gpio17/direction"
  printf '0\n'    > "$tmp/root/gpio17/value"
  printf '0\n'    > "$tmp/root/gpio17/active_low"
  printf 'none\n' > "$tmp/root/gpio17/edge"
  : > "$tmp/root2/export"
  : > "$tmp/root2/unexport"
  printf 'in\n'   > "$tmp/root2/gpio18/direction"
  printf '0\n'    > "$tmp/root2/gpio18/value"
  printf '0\n'    > "$tmp/root2/gpio18/active_low"
  printf 'none\n' > "$tmp/root2/gpio18/edge"
}

check_file() {
  local path=$1 expected=$2 actual
  actual=$(cat "$path")
  [ "$actual" = "$expected" ] || fail "$path: expected '$expected', got '$actual'"
}

check_files() {
  check_file "$tmp/root/export" "19"
  check_file "$tmp/root/unexport" "17"
  check_file "$tmp/root/gpio17/direction" "out"
  check_file "$tmp/root/gpio17/value" "0"
  check_file "$tmp/root/gpio17/active_low" "1"
  check_file "$tmp/root/gpio17/edge" "both"
  check_file "$tmp/root2/unexport" "18"
}

run_vm() {
  echo "== VM =="
  "$mita" "$repo/gpio.mita" \
          "$repo/linux.mita" \
          "$repo/tests/gpio_test.mita" -- "$tmp/root" | tee "$tmp/vm.out"
  grep -q PASS "$tmp/vm.out" || fail "VM did not print PASS"
  check_files
  echo "vm ok"
}

run_native() {
  echo "== native =="
  local mt=${MLIR_TRANSLATE:-}
  if [ -z "$mt" ] && [ -x /usr/lib/llvm-19/bin/mlir-translate ]; then
    mt=/usr/lib/llvm-19/bin/mlir-translate
  fi
  if [ -z "$mt" ] && ! command -v mlir-translate >/dev/null 2>&1; then
    echo "native skipped: mlir-translate not found"
    return 0
  fi
  [ -n "$mt" ] && export MLIR_TRANSLATE="$mt"

  "$mita" sada --target x86_64-unknown-linux-gnu \
      "$repo/gpio.mita" \
      "$repo/linux.mita" \
      "$repo/tests/gpio_test.mita" \
      -o "$tmp/gpio_test"
  "$tmp/gpio_test" "$tmp/root" | tee "$tmp/native.out"
  grep -q PASS "$tmp/native.out" || fail "native did not print PASS"
  check_files
  echo "native ok"
}

setup
run_vm

setup
run_native

echo "all gpio tests passed"
