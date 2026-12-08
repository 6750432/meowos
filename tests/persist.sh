#!/bin/sh
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
QEMU=${QEMU:-qemu-system-i386}
DATA=$(mktemp /tmp/meowdata.XXXXXX)
trap 'rm -f "$DATA" /tmp/meow-persist-*.log' EXIT
truncate -s 8M "$DATA"
run() {
  timeout 30 "$QEMU" -m 64M -display none -serial stdio -monitor none -no-reboot \
    ${QEMU_EXTRA:-} -drive file="$ROOT/build/meowos.img",format=raw,if=ide -boot c \
    -drive file="$DATA",format=raw,if=ide,index=1
}
{ sleep 2; printf 'edit persist.txt\nhello persistent meow\nmeowend\nshutdown\n'; } | run >/tmp/meow-persist-1.log 2>&1 || true
{ sleep 2; printf 'cat persist.txt\nshutdown\n'; } | run >/tmp/meow-persist-2.log 2>&1 || true
if grep -q 'hello persistent meow' /tmp/meow-persist-2.log; then
  echo "喵～ persistence test passed"
else
  echo "persistence test FAILED"; tail -20 /tmp/meow-persist-2.log; exit 1
fi
