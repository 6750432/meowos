#!/usr/bin/env bash
# MeowOS 冒烟测试喵。
# 需要 qemu-system-i386；没有就礼貌地跳过。
# 用法：
#   make test
#   QEMU=/path/to/qemu-system-i386 QEMU_EXTRA="-L /path/to/qemu/share" make test

set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
QEMU="${QEMU:-qemu-system-i386}"
QEMU_EXTRA="${QEMU_EXTRA:-}"
LOG="$(mktemp)"
trap 'rm -f "$LOG"' EXIT

if ! command -v "$QEMU" >/dev/null 2>&1 && [ ! -x "$QEMU" ]; then
    echo "SKIP: 找不到 QEMU（$QEMU）喵。装一个 qemu-system-i386 再跑喵。"
    exit 0
fi

{
    sleep 2
    cat <<'CMDS'
help
ls
pkg install primes
run primes.meow
pkg install cat
run cat.meow
grep MeowOS hello.meow
wc hello.meow
cp hello.meow copy.meow
rm copy.meow
say 42 meow
let x = 7 meow
say x * 6 meow
while x < 10 meow
    x = x + 1 meow

say x meow
fn add(a, b) meow
    return a + b meow

say add(20, 22) meow
let xs = [1, 2, 3] meow
say sum(xs) meow
say "喵=" + str(7) meow
run fib.meow
run fizzbuzz.meow
run cats.meow
run 喵语.meow
say missing meow
shutdown
CMDS
} | timeout 45 "$QEMU" -m 64M -display none -serial stdio -monitor none \
    -no-reboot $QEMU_EXTRA -drive file="$ROOT/build/meowos.img",format=raw,if=ide -boot c >"$LOG" 2>&1
STATUS=$?

cat "$LOG"

if [ "$STATUS" -ne 0 ] && [ "$STATUS" -ne 33 ]; then
    echo "FAIL: QEMU 退出码 $STATUS 喵。"
    exit 1
fi

fail=0
check() {
    if ! grep -qF "$1" "$LOG"; then
        echo "FAIL: 输出里找不到：$1"
        fail=1
    fi
}

check "MeowOS 0.4"
check "[ok] MeowLang engine loaded"
check "MeowOS commands"
check "fib.meow"
check "installed primes"
check "29"
check "meow!"
check "MeowOS says hello!"
check "lines,"
check "copied hello.meow"
check "42"
check "10"
check "6"
check "55"
check "MeowPurr"
check "I am Mimi"
check "喵～ 你好，喵OS！"
check "还没记住"
check "shutting down"

if [ "$fail" -ne 0 ]; then
    echo "喵呜～ 冒烟测试有几项没过喵。"
    exit 1
fi

echo "喵～ 冒烟测试全部通过喵！"
