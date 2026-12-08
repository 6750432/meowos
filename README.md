# 喵OS / MeowOS 0.1

```text
  /\_/\   MeowOS 0.1
 ( o.o )  a tiny pure-C operating system
  > ^ <   with a MeowLang shell
```

> 一台用纯 C 写的、壳子是喵言喵语的小电脑喵。

喵OS 是一个 32 位 x86 的爱好操作系统喵：Multiboot 启动，自带 VGA/串口控制台、GDT/IDT、PIC、PIT、PS/2 键盘、8 MiB 堆、内存文件系统，以及一个用 C 重写的喵言喵语解释器喵。

内核不链接 libc，不依赖任何第三方运行时喵。启动只需要一个 Multiboot 加载器（QEMU 的 `-kernel` 或 GRUB）喵。

---

## 30 秒开机喵

需要：`gcc`、`binutils`、`make`；想在电脑上跑还需要 `qemu-system-i386` 喵。

```bash
cd 喵OS
make
make run
```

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

不想装 QEMU 也可以只编译出 `build/meowos.elf`，或者用 GRUB 做 ISO 喵：

```bash
make iso          # 需要 grub-mkrescue、xorriso、mtools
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
| `clear` / `清屏` | 清屏 |
| `uptime` / `时间` | 开机多久了喵 |
| `mem` / `内存` | 堆使用量 |
| `reboot` / `重启` | 重启 |
| `shutdown` / `关机` | 关机（QEMU 会退出） |

内置程序：`hello.meow`、`fib.meow`、`fizzbuzz.meow`、`cats.meow`、`喵语.meow`、`readme.txt` 喵。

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

## 它是怎么拼起来的喵

```text
BIOS / QEMU / GRUB
        │  Multiboot 1
        ▼
boot/boot.S  ── 清 BSS、设栈、gdt_flush
        │
        ▼
kernel/kmain.c
  ├── console.c    VGA 文本 + COM1 串口
  ├── gdt/idt/pic  中断骨架
  ├── timer.c      PIT 100 Hz
  ├── keyboard.c   PS/2 键盘
  ├── heap.c       8 MiB first-fit 堆
  ├── fs.c         16 个文件的 RAM 文件系统
  ├── shell.c      行编辑、命令、多行缓冲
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
├── boot/            Multiboot 头、启动栈、ISR 入口
├── include/         内核/语言的纯 C 头文件
├── kernel/          VGA/串口、GDT/IDT/PIC、PIT、键盘、堆、RAMFS、shell
├── lang/            喵言喵语的 lexer / parser / value / interpreter
├── examples/        和 RAMFS 里一样的示例程序
├── docs/            语言手册、架构笔记
├── editors/vscode/  .meow 语法高亮
├── tests/smoke.sh   QEMU 冒烟测试
├── Makefile
└── linker.ld
```

---

## 第三方依赖：能少则少喵

**内核本身**：

- 不链接 libc；
- 不链接 libgcc；
- 没有第三方库、没有包管理器运行时；
- 只用 GCC 的 freestanding 编译能力和 binutils 链接器喵。

**构建时需要**：

- `gcc`（需要支持 `-m32` 代码生成）；
- `binutils`（`ld`、`nm`、`objcopy`）；
- `make`。

**运行时/启动时需要**（可选）：

- `qemu-system-i386` 用来在电脑上跑喵；
- 或 GRUB + `xorriso` + `mtools` 做 ISO 喵。

想给喵OS 加用户程序？现在最简单的方式是用 `edit` 写一个 `.meow` 文件，或者用语言里的 `写文件()`/`write()` 生成一个程序，然后 `run` 它喵。内核保持很小，功能按需往上加喵。

---

## 测试喵

```bash
make test
```

`tests/smoke.sh` 会启动 QEMU，跑一遍帮助、文件系统、变量、循环、函数、列表、字典、内置程序、中文输出和错误路径喵。

没有 QEMU 时它会打印 `SKIP` 并退出，不会假装测试通过喵。

当前验证环境：QEMU 10.2 + SeaBIOS，`-kernel` 直接启动和 GRUB ISO 启动都通过喵。

---

## 限制喵

- 单核、单任务、ring 0，没有用户态、分页、进程调度喵；
- RAM 文件系统掉电就忘喵；
- 没有磁盘、网络、声卡、图形模式喵；
- VGA 文本模式只有 ASCII 字形，中文请用串口控制台（`make run` 默认就是串口）喵；
- 这是爱好操作系统，不是安全边界，建议在 QEMU 里玩喵。

---

## License

MIT，随便摸喵。
