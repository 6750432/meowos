# MeowOS v1.0-core

自研 64 位内核分支。0.9 的 Thin Client 保持在 `main`，这里从零换地基喵。

## M0：long mode

- 自写 MeowBoot 加载 64 位内核；
- PAE + 4 级页表 + EFER.LME + CR0.PG；
- 2 MiB identity page；
- far jump 到 64 位 code selector 0x08。

## M1a / M1b：内核基础设施

- 64 位 IDT，48 个 gate；
- PIC remap、PIT 100 Hz、PS/2 键盘 IRQ；
- 64 位 GDT + TSS；
- higher-half alias；
- bump 物理页分配器。

## M2：ring3 + syscall（已完成）

- GDT 用户 code/data 项；
- TSS RSP0=0x90000；
- 2 MiB 页 US 位；
- 用户代码复制到 `0x180000`；
- 用户栈 `0x1A0000`；
- `iretq` 进 CPL3；
- `int 0x80` 门，DPL=3；
- `syscall_entry` 读取 `eax/ebx/ecx`，打印用户字符串。

串口实测喵：

```text
MeowBoot 0.9
MeowOS v1.0 x86_64 M2: ring3 + int 0x80
PMM 00300000
USER HELLO
```

用户代码是裸机器码字节，内核是纯汇编，不链 C/libc喵。

## 还没做

- syscall 返回 / exit；
- 多进程调度；
- 真 higher-half 重链接；
- 4 KiB 页表 far jump 修复；
- 异常完整栈帧；
- VFS / 用户态 libc / 应用。

## 构建 / 运行

```bash
make -C v1.0-core
qemu-system-x86_64 -m 256M -display none -serial stdio \
  -drive file=v1.0-core/build/meowos64.img,format=raw,if=ide -boot c
```
