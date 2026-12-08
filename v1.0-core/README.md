# MeowOS v1.0-core

自研 64 位内核分支。0.9 的 Thin Client 保持在 `main`，这里从零换地基喵。

## M0（已完成）

```text
MeowBoot (MBR + stage2)
  -> 32-bit trampoline at 1 MiB
  -> PAE + 4-level paging + EFER.LME + CR0.PG
  -> far jump to 64-bit code selector 0x08
  -> 64-bit kmain64()
  -> serial: MeowOS v1.0 x86_64 long mode
```

M0 使用 **2 MiB identity page** 覆盖 0..2 MiB，内核、GDT、栈都在里面喵。  
4 KiB 页表版本已试过，但 far jump 会 page fault；M0 先用 2 MiB 页，M1 再上 higher-half 和完整页表喵。

## M1a（纯汇编，已完成）

不链 C，`kernel/kmain64.S` 直接汇编成机器码喵：

- 64 位 IDT，48 个 gate；
- 0..31 CPU 异常入口；
- 32..47 IRQ 入口；
- PIC remap 到 `0x20..0x2F`；
- PIT 100 Hz，IRQ0 每秒打印 `.`；
- PS/2 键盘 IRQ1，打印 `K` + scancode；
- 串口输出，不依赖 libc。

预期串口喵：

```text
MeowBoot 0.9
MeowOS v1.0 x86_64 M1: IDT/PIC/PIT/keyboard
.....
```

## 构建 / 运行

```bash
make -C v1.0-core
qemu-system-x86_64 -m 256M -display none -serial stdio \
  -drive file=v1.0-core/build/meowos64.img,format=raw,if=ide -boot c
```

## 下一步 M1b

- 64 位 GDT/TSS；
- higher-half 内核；
- 物理页分配器；
- 异常错误码/CS/EIP 完整打印；
- 4 KiB 页表版 far jump 修复喵。
