# 喵OS / MeowOS 0.9

```text
  /\_/\   MeowOS 0.9
 ( o.o )  a tiny pure-C operating system
  > ^ <   with a MeowLang shell
```

> 一台用纯 C 写的、壳子是喵言喵语的最小 live 发行版喵。

喵OS 0.9 是一个**完整的最小 live 发行版**喵：32 位 x86、自写 MeowBoot（BIOS 引导）启动、VBE 帧缓冲/串口控制台、GDT/IDT/PIC/PIT、PS/2 键盘、8 MiB 堆、RAM 文件系统、shell、编辑器、基础文件工具、可选喵包，以及用 C 重写的喵言喵语解释器喵。

界面是二次元柔和配色喵：夜空蓝背景、薄荷绿正文、天空蓝标题、樱花粉/薰衣草紫提示喵。

内核不链接 libc、不链接 libgcc、没有第三方运行时库喵。**运行时和引导链第三方依赖为零**：512 字节 MBR + 8 KiB stage2 的 MeowBoot 自己读盘、进保护模式、把内核搬到 1 MiB 喵。Multiboot ELF 也保留，方便 `-kernel` 开发喵。

---

## 30 秒开机喵

需要：`gcc`、`binutils`、`make`；想在电脑上跑还需要 `qemu-system-i386` 喵。

```bash
cd 喵OS
make
make run            # 开发运行
make dist           # 生成可分发 IMG + ELF + 源码包 + SHA256SUMS
```

`make dist` 会产出：

```text
dist/meowos-0.9.0/meowos-0.9.0.img
dist/meowos-0.9.0/meowos-0.9.0.elf
dist/meowos-0.9.0/SHA256SUMS
dist/meowos-0.9.0-src.tar.gz
```

也可以直接把发行镜像喂给 QEMU 喵：

```bash
qemu-system-i386 -m 64M -drive file=dist/meowos-0.9.0/meowos-0.9.0.img,format=raw,if=ide -boot c
```

## MeowTube 0.9 喵

0.9 的入口是一个极简 UI 喵：

```text
meow> tube
```

菜单喵：

```text
[1] play fw_cfg clip   / 本地片段
[2] BiliBridge netplay / 联网看
[3] persistent files   / 文件
Esc / q                / 回 shell
```

本地播放支持 MWV2 音频；联网播放是 160×90 RGB332 over UDP，guest 4× 放大喵。

`make run` 默认用串口控制台，所以中文能正常显示喵：

```text
meow> say "hello MeowOS" meow
hello MeowOS
meow> run fib.meow
fib( 1 ) =  1
...
meow> run 喵语.meow
喵～ 你好，喵OS！
我有3条鱼喵
meow> shutdown
shutting down... / 关机喵...
```

没有 QEMU 的话，装一个再跑喵：

```bash
sudo apt install qemu-system-x86 gcc make
```

不装 QEMU 也可以只编译出 `build/meowos.img`（136 KiB 自启动磁盘镜像）喵：

```bash
make img          # 512B MBR + 8K stage2 + 128K kernel
make run          # QEMU 从这张镜像启动
make iso          # 可选：GRUB ISO，需要 grub-mkrescue/xorriso/mtools
make dist         # IMG + ELF + 源码 + 校验和，不需要 GRUB
```

---

## 开机以后能做什么喵

| 命令 | 作用 |
| --- | --- |
| `help` / `帮助` | 命令和语言小抄 |
| `ls` / `列` | 列出内存文件 |
| `cat FILE` / `看 FILE` | 看文件 |
| `run FILE` / `跑 FILE` | 运行喵言喵语程序 |
| `edit FILE` / `写 FILE` | 多行编辑，输入 `meowend` 结束 |
| `rm FILE` / `删 FILE` | 删除文件 |
| `cp SRC DST` / `mv SRC DST` | 复制 / 移动文件 |
| `wc FILE` / `head FILE [N]` | 行数/词数/字节数，前 N 行 |
| `grep PAT FILE` / `echo TEXT` | 文本搜索 / 打印 |
| `df` / `空间` | RAM 文件系统用量 |
| `pkg [list/install/remove]` / `包` | 查看、安装、移除可选喵包 |
| `clear` / `清屏` | 清屏 |
| `uptime` / `时间` | 开机多久了喵 |
| `mem` / `内存` | 堆使用量 |
| `reboot` / `重启` | 重启 |
| `shutdown` / `关机` | 关机（QEMU 会退出） |

内置程序：`hello.meow`、`fib.meow`、`fizzbuzz.meow`、`cats.meow`、`喵语.meow`、`readme.txt` 喵。

可选喵包：`guess`（猜数字）、`sort`（冒泡排序）、`primes`（素数）、`cat`（ASCII 猫）喵。

```text
meow> pkg install primes
installed primes -> primes.meow
meow> run primes.meow
2
3
5
...
meow> pkg remove primes
removed primes.meow
```

包就是写进 RAM 文件系统的 `.meow` 源码，所以重启会忘喵；这是 live 发行的取舍喵。

---

## 喵言喵语 in MeowOS

每句话用 `喵` 结尾喵。没有中文输入法也不怕：`meow` 和 `;` 是等价的句尾喵。

```meow
# 这是注释喵；悄悄话 也是注释喵
let fish = 3 meow
say "fish = " + str(fish) meow

if fish > 2 meow
    say "enough fish" meow
else meow
    say "still hungry" meow
```

中文写法完全一样喵：

```meow
记住 鱼 是 3 喵
说 "鱼 = " + 字(鱼) 喵

如果 鱼 > 2 喵
    说 "够吃喵" 喵
不然 喵
    说 "还饿喵" 喵
```

函数、循环、列表、字典喵：

```meow
fn fib(n) meow
    if n <= 1 meow
        return n meow
    return fib(n-1) + fib(n-2) meow

repeat 10 times meow
    say fib(i) meow

let cats = [
    {"name": "Mimi", "age": 3},
    {"name": "Daju", "age": 5}
] meow

for cat in cats meow
    say cat["name"] + " is " + str(cat["age"]) meow
```

交互式输入多行代码时，**用一个空行结束代码块**喵；放进文件的程序不需要空行喵。

### 和 Python 版喵言喵语的差别喵

喵OS 的 C 引擎是“内核子集”，主打小和稳喵：

- 只有整数，没有小数喵；
- 函数是全局的，没有闭包、默认参数、一等函数喵；
- 字符串插值只支持 `{变量名}`，复杂表达式请用 `+` 和 `字()` 喵；
- 没有 `try/catch`、类、模块喵；
- 递归深度上限 32，函数最多 8 个参数，每层作用域最多 64 个变量喵；
- 字典键只允许数字、字、真假喵。

完整语法见 [`docs/语言.md`](docs/语言.md) 喵。

---

## 内置喵法喵

| 喵法 | English | 作用 |
| --- | --- | --- |
| `长(x)` | `len` | 字/列表/字典长度（字按 UTF-8 字符数） |
| `整(x)` / `字(x)` / `类型(x)` | `int` / `str` / `type` | 转换和类型 |
| `范围(a[,b[,c]])` | `range` | 整数范围 |
| `推` / `弹` / `插` / `删` | `push` / `pop` / `insert` / `remove` | 列表操作 |
| `排` / `反` / `合` / `切` | `sort` / `reverse` / `join` / `split` | 排序、反转、拼接、切分 |
| `含` / `键` / `值` | `contains` / `keys` / `values` | 查找和字典 |
| `和` / `最大` / `最小` / `绝对值` | `sum` / `max` / `min` / `abs` | 数学小帮手 |
| `随机` / `时间` | `random` / `time` | 随机数、开机 tick |
| `清屏` | `clear` | 清屏 |
| `读文件` / `写文件` / `列文件` / `删文件` | `read` / `write` / `files` / `delete` | RAM 文件系统 |
| `喵叫([提示])` | `input` | 读一行输入 |

---

## 在 MeowOS 里看 B 站喵（0.9 MeowVideo）

0.9 加了 **640×480×32 帧缓冲控制台 + MWV1 视频播放器**，已经能真的播放一段 B 站视频喵。宿主机负责 B 站下载/解码，MeowOS 负责显示喵：

```bash
# 宿主机：需要 yt-dlp + ffmpeg + python3
tools/bili2mwv.sh 'https://www.bilibili.com/video/BV...' 10 /tmp/meow.mwv

# 启动带视频的 MeowOS
make run-video VIDEO=/tmp/meow.mwv
```

进系统后喵：

```text
meow> play
```

播放格式喵：

- 320×180、30fps、RGB332；
- 2× 最近邻放大到 640×360，上下黑边；
- PIT 节拍同步，空格暂停，Esc 退出；
- MWV2 带 8-bit mono 11.025kHz 音频；MWV1 是无声喵；
- 还不是独立 B 站客户端喵。

`play` 通过 QEMU `fw_cfg` 读取 `/tmp/meow.mwv`，不经过 guest 网络喵。B 站下载/解码在宿主机完成，所以这是“MeowOS 当播放器/显示器”的第一阶段喵。

---

## 联网看 B 站喵（0.9 BiliBridge）

0.9 加了 RTL8139 + ARP/IPv4/UDP，视频可以走网络而不是 `fw_cfg` 喵。

终端 A 先跑宿主机桥喵：

```bash
# 单文件
python3 tools/netbridge.py /tmp/bili.mwv

# 播放列表 + 循环
python3 tools/netbridge.py --loop /tmp/a.mwv /tmp/b.mwv

# 直接给 B 站 URL，自动下载再播
tools/bilibridge.sh --loop 'https://www.bilibili.com/video/BV...'
```

终端 B 启动 MeowOS 喵：

```bash
make run-net
```

guest 里喵：

```text
meow> netplay
```

协议是极简的 MWV-over-UDP 喵：

- `MBM1` 元数据：宽、高、fps、帧大小、帧数；
- `MBP1` 分片：帧号、片号、总片数、长度、数据；
- 160×90 RGB332 分片传输，guest 4× 放大到 640×360；
- QEMU user-net `hostfwd` 把 UDP 1234 转发到 guest 12345；
- 还是**宿主机负责 B 站下载/解码**，guest 只收帧和显示喵；
- 支持多片段播放列表和 `--loop` 循环；
- 每 30 帧重发一次元数据，guest 可以中途加入/重连喵。

这版还没有声音，也不是独立 B 站客户端喵。

---

## 持久化喵（0.9 MeowFS）

0.9 加了 **ATA PIO + MeowFS**，文件可以跨重启保留喵。

数据盘是 primary slave，8 MiB 原始镜像喵：

```bash
make data        # 生成 build/meowdata.img
make run         # 自动挂上数据盘
```

MeowFS 布局喵：

```text
LBA 0        superblock: magic/version/next_sector
LBA 1..4     32 个文件表项
LBA 8..      文件数据（当前最多 4 KiB/文件）
```

行为喵：

- 开机把磁盘文件加载进 RAMFS；
- `write()`/`edit`/`cp` 写文件时同步到磁盘；
- `rm` 同步删除表项；
- 数据盘不存在时退回纯 RAMFS，不影响启动喵。

实测喵：第一轮 `edit persist.txt` 写入，`shutdown` 后重新启动，`ls` 仍能看到 `persist.txt (22 bytes)`，`cat` 输出 `hello persistent meow`喵。

限制喵：单文件 4 KiB、32 个表项、删除不回收扇区、没有目录喵。

---

## 声音喵（0.9 SB16）

0.9 给 `play` 加了 **SB16 8-bit mono PCM + A/V 同步**喵。

MWV2 格式在视频帧前面放一段 PCM 喵：

```text
MWV2 header (32B)
  magic, w, h, fps, fmt
  frame_size, frames
  audio_rate, audio_size, channels, bits
audio bytes (u8 mono)
video frames (RGB332)
```

播放时喵：

- 先把音频读进内存；
- 启动 SB16 DMA；
- 再按 30fps 读视频帧；
- 5 秒视频 + 5 秒音频同时开始，结束一起停喵。

`tools/bili2mwv.sh` 现在会同时抽 11.025kHz 8-bit mono PCM 喵。

默认 `make run-video` 把声音录到 WAV 方便测试喵：

```bash
make run-video VIDEO=/tmp/bili-audio.mwv
# 输出 /tmp/meow-audio.wav
```

想直接听声音，用宿主音频后端喵：

```bash
make run-video VIDEO=/tmp/bili-audio.mwv \
  AUDIODEV="-audiodev pa,id=snd0"
```

测试结果喵：5 秒片段捕获到 **876,544 字节 PCM**，约 5.0 秒，RMS 约 4340，不是静音喵。

---

## 性能喵（0.9 release）

0.9 把函数调用的堆分配改成了 **32 层静态帧池**，并默认用 `-O3 -march=i686 -fomit-frame-pointer` 编译喵。宿主侧墙钟基准（QEMU 10.2 + KVM，i7-6700，5 次中位数）喵：

| 项目 | 0.1 | 0.9 |
| --- | --- | --- |
| 开机到提示符 | ~160 ms | **~220 ms**（自写引导器读盘；`-kernel` 直启约 150 ms） |
| `fib(25)`（约 24.3 万次递归调用） | ~486 ms | **~110–115 ms** |
| `fib(22)`（约 5.7 万次调用） | ~96 ms | **~20–40 ms**（宿主噪声较大） |
| `repeat 100000` 简单循环 | ~31 ms | **~35–46 ms** |
| 生成 1 万字符串 + 列表 | ~33 ms | **~30–33 ms** |

- 递归函数调用约 **210 万次/秒**（fib(25) 24.3 万次 / 0.115 s）；
- 简单循环约 **220–270 万次迭代/秒**；
- 文本输出仍受串口 115200 baud 限制（约 11.5 KB/s），打印密集型程序会先撞到串口墙喵；
- 无 KVM 的纯 TCG 会明显更慢，但 shell 交互仍然可用喵。

跑自己的基准喵：

```bash
make bench
```

完整方法与数据见 [`docs/性能.md`](docs/性能.md) 喵。

---

## 它是怎么拼起来的喵

```text
BIOS / QEMU
        │  MeowBoot：MBR(512B) + stage2(8K)
        │  INT 13h LBA → 0x10000 → 保护模式 → 1 MiB
        ▼
boot/boot.S  ── 清 BSS、设栈、gdt_flush
        │
        ▼
kernel/kmain.c
  ├── console.c    VBE 帧缓冲 + COM1 串口
  ├── gdt/idt/pic  中断骨架
  ├── timer.c      PIT 100 Hz
  ├── keyboard.c   PS/2 键盘
  ├── heap.c       8 MiB first-fit 堆
  ├── fs.c         16 个文件的 RAM 文件系统
  ├── shell.c      行编辑、命令、多行缓冲、基础工具
  ├── pkg.c        可选喵包
  └── lang/        喵言喵语 C 引擎
        ├── lexer.c  中文/英文别名、喵、缩进
        ├── parser.c 递归下降 + 语法树
        ├── value.c  引用计数值
        └── interp.c 作用域、函数、内置喵法
```

启动时只有 `boot.S` 和 `isr.S` 两小段汇编，其余全是 freestanding C 喵。

更细的架构笔记在 [`docs/架构.md`](docs/架构.md) 喵。

```text
喵OS/
├── boot/            MeowBoot MBR/stage2、Multiboot 入口、ISR
├── include/         内核/语言的纯 C 头文件
├── kernel/          VGA/串口、GDT/IDT/PIC、PIT、键盘、堆、RAMFS、shell
├── lang/            喵言喵语的 lexer / parser / value / interpreter
├── examples/        和 RAMFS 里一样的示例程序
├── docs/            语言手册、架构笔记
├── editors/vscode/  .meow 语法高亮
├── tests/smoke.sh   QEMU 冒烟测试
├── tests/bench.py   宿主侧性能基准
├── Makefile         make / run / img / iso / dist / test / bench
└── linker.ld
```

---

## 第三方依赖：能少则少喵

**运行时**：

- 内核不链接 libc、不链接 libgcc、不链接任何第三方运行时；
- 没有动态库、没有 Python、没有包管理器依赖；
- 引导链也是自己的：**MeowBoot MBR + stage2**，不依赖 GRUB 喵；`meowos-0.9.0.elf` 也可以直接交给 QEMU `-kernel` 或任意 Multiboot 加载器喵。

**构建时需要**：

- `gcc`（支持 `-m32` freestanding 代码生成）；
- `binutils`（`ld`、`nm`、`objcopy`）；
- `make`；
- 标准 Unix 工具：`dd`、`truncate`、`stat`、`awk`、`printf`、`sha256sum`、`tar`；
- 做可选 GRUB ISO 时才需要 `grub-mkrescue`、`xorriso`、`mtools`；`make dist` 不需要喵；
- 跑 QEMU 时需要 `qemu-system-i386`（可选）喵；
- `make bench` 需要宿主 Python 3（只是测试脚本，不是系统依赖）喵。

**用户程序**：

- `pkg install NAME` 从内置喵包目录安装 `.meow` 程序到 RAM 文件系统；
- 也可以 `edit` 手写程序，或 `write()`/`写文件()` 生成程序；
- 包和文件都是 live 的，重启会忘喵。

0.9 已经把 GRUB、网络视频、声音和持久化都接上了；1.0 的候选工作是原生 TLS/H.264、UEFI、用户态和 installer喵。

---

## 测试喵

```bash
make test
```

`tests/smoke.sh` 会启动 QEMU，跑一遍帮助、文件系统、基础工具、喵包、变量、循环、函数、列表、字典、内置程序、中文输出和错误路径喵。

`make bench` 会跑宿主侧墙钟基准，输出开机、fib(25)、10 万次循环和 1 万字符串的耗时喵。

没有 QEMU 时脚本会打印 `SKIP` 并退出，不会假装测试通过喵。

当前验证环境：QEMU 10.2 + SeaBIOS，自写 MeowBoot 镜像、`-kernel` 直启和可选 GRUB ISO 都通过喵。

---

## 限制喵

- 这是 **live 最小发行版**，不是可安装的桌面发行版喵；
- 单核、单任务、ring 0，没有用户态、分页、进程调度喵；
- MeowFS 单文件 4 KiB、32 个表项、删除不回收扇区、没有目录喵；
- 网络播放是 160×90 UDP 薄客户端，guest 内没有 TLS/HTTP/B 站 API/H.264喵；
- 声音是 8-bit mono 11.025kHz，网络流目前不带音频喵；
- VBE 走 QEMU stdvga/Bochs VBE，真机 VBE BIOS/UEFI 还没接喵；
- 帧缓冲控制台只有 8×16 ASCII 字形，中文请用串口控制台喵；
- 语言是整数子集，32 位整数溢出会回绕；长循环不能 Ctrl-C 中断喵；
- 这是爱好操作系统，不是安全边界，建议在 QEMU 里玩喵。

---

## License

MIT，随便摸喵。
