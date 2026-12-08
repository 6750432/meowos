# MeowOS v1.0-core Roadmap

目标：从 M3 只读 VFS 做到 **可写 VFS + 目录 + 多进程 + 最小 libc + 持久化 + CPU 软解**。  
约束：不碰 GPU；v1.0-core 内核继续纯汇编/裸机器码；宿主侧只保留必要构建工具。

## M4：可写 VFS + 目录

### 数据模型

- 固定 inode 表：64 项；
- inode 类型：file / dir；
- 文件数据：每文件最多 4 KiB（先一块）；
- 目录项：`name -> inode`，最多 32 项/目录；
- 根目录 `/`，预置 `/dev`、`/tmp`、`/home`；
- 路径：绝对路径 + 简单 `.`/`..`；
- fd 表：每进程 16 项，保存 inode、offset、flags。

### syscall

| eax | 调用 | 参数 |
|---:|---|---|
| 1 | write | fd, buf, len |
| 2 | exit | code |
| 3 | open | path, flags |
| 4 | read | fd, buf, len |
| 5 | close | fd |
| 6 | mkdir | path, mode |
| 7 | unlink | path |
| 8 | readdir | fd, index, buf, len |
| 9 | seek | fd, offset, whence |
| 10 | stat | path, buf |

### 验收

用户态裸机器码程序：

```text
mkdir("/tmp/d")
open("/tmp/d/a.txt", O_CREAT|O_RDWR)
write(fd, "VFS2 OK\n", 8)
seek(fd, 0)
read(fd, buf, 8)
write(1, buf, 8)
readdir("/", ...) -> dev tmp home
exit(0)
```

串口必须出现 `VFS2 OK` 和目录项。

## M5：多进程 + fork/exec

- 进程结构：pid、state、PML4、kernel stack、trap frame、fd table；
- 每进程独立 PML4，低半区用户，高半区内核；
- 定时器抢占；
- `fork`：复制页 + fd 表（先 COW 简化成复制）；
- `exec`：从 VFS 读取 flat/ELF 用户镜像，重建地址空间；
- `wait`、`exit`、`getpid`；
- 先两个用户进程交替打印，再跑 fork/exec。

验收：

```text
A0 B0 A1 B1 ...
child exec /bin/hello
wait -> 0
```

## M6：用户态最小 libc

纯汇编实现：

- `_start` / `exit`；
- `syscall` 包装；
- `strlen`、`memcpy`、`memset`、`strcmp`；
- `open/read/write/close/mkdir/unlink/readdir`；
- 最小 `printf`（%s %d %x %c）；
- `malloc`：brk/自管 arena。

验收：用 libc 写一个 `ls` 用户程序。

## M7：ATA/MeowFS 持久化

- 64 位 ATA PIO（primary slave，LBA28）；
- 块缓存；
- MeowFS2：superblock、inode 表、目录项、数据块；
- VFS 挂载 `/disk`；
- `sync`；
- 重启后文件仍在。

验收：

```text
write /disk/persist.txt
reboot
cat /disk/persist.txt -> ...
```

## M8：CPU 软解

不碰 GPU，只 framebuffer 输出。

- 先做 **MJPEG/JPEG baseline** 软解，验证 YUV→RGB332；
- 再做 **H.264 baseline**：
  - NAL 解析、SPS/PPS、I/P 帧、CAVLC、4:2:0、去块滤波；
  - 目标 160×90 / 320×180，单线程；
- AAC 先跳过或做最小 LC；
- 音频/视频同步用 PIT 时间戳；
- 性能目标：低分辨率 30fps，CPU 占用可测。

验收：guest 内从 VFS 读取 H.264 文件，CPU 软解并显示，不依赖宿主机 BiliBridge。

## 顺序与原则

1. M4 先做，VFS 是后续一切的基础；
2. M5 再做进程，先共享地址空间跑双任务，再上独立 PML4；
3. M6 只做够用的 libc，不追求 POSIX 完整；
4. M7 复用 0.8 的 ATA/MeowFS 设计，但重写为 64 位汇编；
5. M8 最后，先 JPEG 后 H.264，别一上来啃 CABAC/4K。

## 风险

- 纯汇编 VFS/调度器代码量大，必须小步提交；
- 4 KiB 页表 far jump 还有 bug，进程地址空间前要修；
- 用户/内核当前共用 2 MiB 映射，M5 必须拆；
- H.264 是最大不确定性，先做 baseline，不做 4K/DRM；
- 不引入 GPU 驱动，软解性能有限。
