#!/usr/bin/env python3
"""MeowOS 宿主侧基准测试喵。

从 QEMU 串口和 guest 交互，用宿主墙钟计时，避免 PIT tick 漂移影响结果。
需要 qemu-system-i386；有 /dev/kvm 时默认开 KVM。
"""

import os
import shlex
import shutil
import statistics
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMAGE = os.path.join(ROOT, "build", "meowos.img")


class Guest:
    def __init__(self, qemu, extra, kvm):
        cmd = [qemu, "-m", "64M", "-display", "none", "-serial", "stdio",
               "-monitor", "none", "-no-reboot"]
        if kvm:
            cmd.append("-enable-kvm")
        cmd += extra + ["-drive", "file=%s,format=raw,if=ide" % IMAGE, "-boot", "c"]
        self.proc = subprocess.Popen(
            cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, env=os.environ.copy())

    def wait_prompt(self, timeout=60):
        data = b""
        start = time.perf_counter()
        while b"meow> " not in data:
            ch = self.proc.stdout.read(1)
            if not ch:
                raise RuntimeError("QEMU ended before prompt")
            data += ch
            if time.perf_counter() - start > timeout:
                raise TimeoutError("prompt timeout")
        return data

    def send(self, text, timeout=60):
        if isinstance(text, str):
            text = text.encode()
        self.proc.stdin.write(text)
        self.proc.stdin.flush()
        start = time.perf_counter()
        self.wait_prompt(timeout)
        return time.perf_counter() - start

    def close(self):
        try:
            self.send("shutdown\n", 10)
            self.proc.wait(timeout=10)
        except Exception:
            self.proc.kill()


def median_ms(values):
    return statistics.median(values) * 1000.0


def main():
    qemu = os.environ.get("QEMU", "qemu-system-i386")
    if shutil.which(qemu) is None and not os.path.isfile(qemu):
        print("SKIP: qemu-system-i386 not found")
        return 0
    if not os.path.exists(IMAGE):
        print("SKIP: build/meowos.img not found; run make first")
        return 0

    extra = shlex.split(os.environ.get("QEMU_EXTRA", ""))
    kvm = os.path.exists("/dev/kvm") and os.environ.get("MEOW_NO_KVM") != "1"
    g = Guest(qemu, extra, kvm)
    try:
        start = time.perf_counter()
        g.wait_prompt()
        boot = time.perf_counter() - start

        g.send("fn fib(n) meow\n"
               "    if n <= 1 meow\n"
               "        return n meow\n"
               "    return fib(n-1) + fib(n-2) meow\n\n")
        fib22 = [g.send("say fib(22) meow\n") for _ in range(5)]
        fib25 = [g.send("say fib(25) meow\n") for _ in range(5)]

        loops = []
        strings = []
        for _ in range(5):
            loops.append(g.send("let s = 0 meow\n"
                                "repeat 100000 times meow\n"
                                "    s = s + i meow\n\n"))
            g.send("let s = 0 meow\n")
            strings.append(g.send("let parts = [] meow\n"
                                  "repeat 10000 times meow\n"
                                  "    push(parts, str(i)) meow\n\n"))
            g.send("let parts = [] meow\n")
    finally:
        g.close()

    print("MeowOS benchmark")
    print("  accelerator: %s" % ("KVM" if kvm else "TCG"))
    print("  boot to prompt: %.1f ms" % (boot * 1000.0))
    print("  fib(22)  (~57k calls):  %.1f ms" % median_ms(fib22))
    print("  fib(25)  (~243k calls): %.1f ms" % median_ms(fib25))
    print("  loop 100k:              %.1f ms" % median_ms(loops))
    print("  strings 10k:            %.1f ms" % median_ms(strings))
    return 0


if __name__ == "__main__":
    sys.exit(main())
