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

## M2：ring3 + syscall

- GDT 用户 code/data 项；
- TSS RSP0=0x90000；
- 2 MiB 页 US 位；
- 用户代码复制到 `0x180000`；
- 用户栈 `0x1A0000`；
- `iretq` 进 CPL3；
- `int 0x80` 门，DPL=3；
- `syscall_entry` 可返回。

## M3：最小 VFS（已完成）

## M4：可写 VFS + 目录（已完成）

- 8 项 inode 表；
- 根 `/`、`/dev`、`/tmp`、`/home`；
- `/hello.txt` 可写文件；
- `open` / `read` / `write` / `seek` / `mkdir` / `readdir`；
- 用户态裸机器码验证：
  - 写 `/hello.txt`；
  - `mkdir("/tmp/d")`；
  - 创建并写 `/tmp/d/a.txt`；
  - 读回 `DIR OK`；
  - `readdir("/")` 返回 `dev`。

串口：

```text
MeowOS v1.0 x86_64 M4: VFS dirs
PMM 00300000
VFS2 OK
DIR OK
dev
```

限制：路径是扁平表，没有真正 parent 校验；`readdir` 只列根目录第一级；没有 unlink；掉电不保存喵。

内核里有一个只读 RAM 文件喵：

```text
hello.txt: "Hello from MeowFS VFS!
"
```

syscall ABI喵：

| eax | 调用 | 参数 | 返回 |
|---:|---|---|---|
| 1 | write | ebx=fd, ecx=buf, edx=len | len |
| 2 | exit | - | 不返回 |
| 3 | open | ebx=path, ecx=flags | fd |
| 4 | read | ebx=fd, ecx=buf, edx=len | len |
| 5 | close | ebx=fd | 0 |

用户态裸机器码程序喵：

1. `open("hello.txt")`
2. `read(fd, 0x181000, 64)`
3. `write(1, 0x181000, len)`
4. `exit()`

串口实测喵：

```text
MeowBoot 0.9
MeowOS v1.0 x86_64 M3: VFS syscalls
PMM 00300000
Hello from MeowFS VFS!
```

用户代码和内核都是纯汇编/裸机器码，不链 C/libc喵。

## M5a：抢占式双用户任务（已完成）

- 进程表 4 项；
- 两个用户进程共享 2 MiB 地址空间；
- 独立用户栈 `0x1A0000` / `0x1B0000`；
- PIT 100Hz 抢占；
- 保存/恢复 15 个通用寄存器 + RIP/CS/RFLAGS/RSP/SS；
- `getpid` syscall；
- 用户程序按 PID 打印 `A`/`B`。

串口：

```text
MeowOS v1.0 x86_64 M5: preemptive tasks
AAAAAAABBBBBBBB...
```

还没做 fork/exec、独立 PML4、wait喵。

## M5b：spawn 风格进程加载（已完成）

- syscall 10 `spawn`：找空闲进程槽；
- 新进程 RIP=`0x180000`，RSP=`0x1B0000`，PID 自增；
- 父进程返回子 PID，子进程从用户程序入口开始跑；
- 抢占式 PIT 继续切换。

串口：

```text
MeowOS v1.0 x86_64 M5: preemptive tasks
PPPPPPCCCCCCPPPPPPCCCCCC...
```

## M5c：fork/exec（已完成）

- `fork` syscall 10：复制当前 iret 帧，子进程从 `int 0x80` 后继续，RAX=0；
- 子进程独立用户栈；
- `exec` syscall 11：重置当前进程到用户入口；
- `wait` syscall 12：占位返回 0；
- 抢占调度下父/子交替输出。

串口：

```text
MeowOS v1.0 x86_64 M5c: fork/exec
PPPPPPPCCCCCCCC...
```

## M5d：第二镜像 exec（已完成）

- 用户镜像 1：`0x180000`，fork 测试；
- 用户镜像 2：`0x1C0000`，exec 目标；
- `exec` 重置当前进程到第二镜像，用户栈 `0x1D0000`；
- 串口 `P`/`E` 交替。

仍是共享 2 MiB 地址空间，没有独立 PML4喵。

## M6：用户态最小 libc（已完成）

纯汇编 `user/lib.S`：

- `lib_write`
- `lib_putc`
- `lib_puts`
- `lib_strlen`
- `lib_memcpy`
- `lib_memset`
- `lib_puthex`

串口：

```text
MeowOS v1.0 x86_64 M6: user libc
PMM 00300000
LIBC OK
000000001234ABCD
```

## M7a：ATA PIO 读扇区（已完成）

- primary slave，LBA28；
- 初始化/等待 DRQ；
- `ata_read_sector` 用 `rep insw`；
- 启动读 LBA8，串口打印前 4 字节。

串口：

```text
ATA 0000004100000054000000410000004F
```

即 `ATAO`。

## M7b：VFS 持久化（已完成）

- 开机从 LBA8 读 512 字节到 `/hello.txt` 数据区；
- 文件 `write` 后写回 LBA8；
- 两次启动验证：

```text
boot1: ATA ATAOK... / ATAOK / VFS7 OK
boot2: ATA VFS7...  / VFS7 OK
```

不是完整 MeowFS2，只是单文件单扇区持久化喵。

## M8a：CPU RLE 软解（文本管线，已完成）

- 用户态 RLE 解码器；
- 16×8 字符帧；
- 输出到串口，不碰 GPU；
- 后续替换为 VGA framebuffer / JPEG / H.264。

串口：

```text
RLE VIDEO 16x8
#  #  #  #  #  #  #  #
...
```

## M8b：VGA framebuffer（已完成）

- stage2 设 VGA mode 13h，320×200×8；
- CPU 解码 RLE 到 `0xA0000` framebuffer；
- QEMU GTK 实测显示 8 条色带；
- 串口仍正常，不再污染输出。

## M8c-a：CPU BMP 解码（已完成）

- 用户态解析 16×16 24bpp BMP；
- BGR → RGB332；
- 最近邻放大到 320×200；
- 写 VGA framebuffer；
- 内核设置 3-3-2 DAC 调色板。

QEMU 截图显示 16×16 色块放大图喵。

## M8c-b：JPEG SOF 解析（已完成）

- 用户态扫描 JPEG marker；
- 识别 SOF0/SOF2；
- 大端读取宽高；
- 串口：`JPEG SOF 0000000000000010x0000000000000010`。

像素解码（DQT/DHT/SOS/IDCT）还没做喵。

## M8d：Bad Apple 10 秒 dirty tile（已完成）

- 真实 10 秒片源：320×192 1bpp，125 帧，BAR1 256,970 B；
- QEMU `fw_cfg` 加载（`opt/meow/bar`，上限 512 KiB）；
- 16×16 dirty tile 解码到 VGA mode 13h；
- 修复 tile 行大小端：`movzwl` 后 `rolw $8`，消除 8 像素半行互换造成的竖白条；
- 每行查表展开成 2 个 qword 写入，dirty 呈现约 20,570 cycles/帧；
- PIT channel 2 校准 TSC，按绝对截止时间跑 12fps；
- 125 帧播放 10.437s，最后一帧保持，不再进入后续 JPEG/RLE demo。

串口：

```text
BAR1 dirty player
BAR1 done
```

停帧 full/dirty 的 `0xA0000` 64,000 B 完全一致。细节见
`docs/BADAPPLE.md`。

## 还没做

- 多进程调度；
- 可写文件系统/目录/持久化；
- 用户态 libc；
- 真 higher-half 重链接；
- 4 KiB 页表 far jump 修复；
- 异常完整栈帧；
- Bad Apple 音频/全曲；
- CPU 软解 H.264/AAC。

## 构建 / 运行

```bash
make -C v1.0-core
qemu-system-x86_64 -enable-kvm -m 256M -display gtk -serial stdio \
  -drive file=v1.0-core/build/meowos64.img,format=raw,if=ide -boot c \
  -fw_cfg name=opt/meow/bar,file=/tmp/ba.bar
```

不带 `-fw_cfg` 时仍进入旧的 JPEG/RLE demo：

```bash
qemu-system-x86_64 -m 256M -display none -serial stdio \
  -drive file=v1.0-core/build/meowos64.img,format=raw,if=ide -boot c
```
