# MeowOS v1.0-core

自研 64 位内核分支。0.9 的 Thin Client 保持在 `main`，这里从零换地基喵。

## M0（已完成）

```text
MeowBoot (MBR + stage2)
  -> 32-bit trampoline at 1 MiB
  -> PAE + 4-level paging + EFER.LME + CR0.PG
  -> far jump to 64-bit code selector 0x08
  -> 64-bit C kmain64()
  -> serial: MeowOS v1.0 x86_64 long mode
```

M0 使用 **2 MiB identity page** 覆盖 0..2 MiB，内核、GDT、栈都在里面喵。  
4 KiB 页表版本已试过，但 far jump 会 page fault；M0 先用 2 MiB 页，M1 再上 higher-half 和完整页表喵。

## 构建 / 运行

```bash
make -C v1.0-core
qemu-system-x86_64 -m 256M -display none -serial stdio \
  -drive file=v1.0-core/build/meowos64.img,format=raw,if=ide -boot c
```

预期串口输出喵：

```text
MeowBoot 0.9
MeowOS v1.0 x86_64 long mode
M0: trampoline + 4-level paging + 64-bit C
```

## 下一步 M1

- higher-half 内核；
- 物理页分配器；
- 64 位 GDT/IDT/TSS；
- 异常/IRQ 栈帧；
- PIT / 键盘；
- 不再依赖 2 MiB 单页喵。
