#!/usr/bin/env bash
# tests/run-pkg.sh — publish to a temporary registry and run a consumer.
set -euo pipefail

repo=$(cd "$(dirname "$0")/.." && pwd)
mita=${MITA:-mita}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/mita-gpio-pkg.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

registry="$tmp/registry"
export MITA_REGISTRY="$registry"

"$mita" tiga valomovo "$repo"

mkdir -p "$tmp/consumer"
cat > "$tmp/consumer/mita.pkg" <<EOF
(mita-package
  (name "gpio-consumer")
  (version "0.1.0")
  (main "main.mita")
  (registry "$registry")
  (dependencies (dep "gpio" "^0.1.0")))
EOF
cat > "$tmp/consumer/main.mita" <<'EOF'
(movoin "gpio_linux.mita")
(beru (gpio/version))
(beru (gpio/root))
EOF

"$mita" tiga tomo "$tmp/consumer" >/dev/null
out=$("$mita" tiga domu "$tmp/consumer")
echo "$out"
echo "$out" | grep -q '0.1.0' || {
  echo "FAIL: consumer did not load gpio" >&2
  exit 1
}
echo "package smoke test passed"
