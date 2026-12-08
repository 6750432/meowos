# MeowOS v1.0-core

自研 64 位内核分支。0.9 的 Thin Client 保持在 `main`，这里从零换地基喵。

## M0（已完成）

- 自写 MeowBoot 加载 64 位内核；
- PAE + 4 级页表 + EFER.LME + CR0.PG；
- 2 MiB identity page 覆盖 0..2 MiB；
- far jump 到 64 位 code selector 0x08。

## M1a（纯汇编）

- 64 位 IDT，48 个 gate；
- 0..31 异常入口；
- 32..47 IRQ 入口；
- PIC remap 到 `0x20..0x2F`；
- PIT 100 Hz；
- PS/2 键盘 IRQ1。

## M1b（纯汇编）

- 64 位 GDT：null / code / data / TSS；
- TSS 104 字节，RSP0=0x90000，I/O map base=0x68；
- `ltr 0x18`；
- higher-half **alias**：PML4[511] -> PDPT[510] -> 2 MiB page；
- 64 位入口先跳 `0xFFFFFFFF80101000`；
- bump 物理页分配器，起始 0x300000；
- 串口实测：

```text
MeowBoot 0.9
MeowOS v1.0 x86_64 M1b: GDT/TSS/higher-half alias
PMM 00300000
.....
```

## 还没做

- 真正的 higher-half 重链接（现在是 alias，代码仍链接在 1 MiB）；
- 完整物理页位图/释放；
- 4 KiB 页表版 far jump 仍有 bug，暂用 2 MiB 页；
- 异常错误码/CS/EIP 完整栈帧；
- 用户态、调度器、VFS。

## 构建 / 运行

```bash
make -C v1.0-core
qemu-system-x86_64 -m 256M -display none -serial stdio \
  -drive file=v1.0-core/build/meowos64.img,format=raw,if=ide -boot c
```
