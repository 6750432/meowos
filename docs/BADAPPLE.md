# Bad Apple on MeowOS — CPU-only plan

> 结论：**非常适合**。Bad Apple 是黑白剪影，天然适合 1bpp + RLE，不需要 GPU，也不需要先啃 H.264。

## 为什么适合

- 画面基本黑白，阈值化后 1bpp；
- 大面积黑白，RLE 压缩率高；
- CPU 解码只是 RLE + 写 VGA framebuffer；
- 不需要 GPU 驱动 / KMS / 硬件解码；
- 可以作为 MeowOS 的 CPU 软解 demo，先绕过 JPEG/H.264。

## 目标规格

```text
分辨率：160×120 1bpp，2× 放大到 320×240，居中裁到 320×200
帧率：12–15 fps
音频：8-bit mono 11025 Hz PCM（第二阶段）
存储：32 MiB ATA 数据盘（primary slave）
播放：VGA mode 13h + PIT 定时 + ATA PIO 流式读
```

全曲 3:39 估算：

```text
160×120 1bpp 原始 = 2,400 B/帧
12fps ≈ 28.8 KiB/s
219s ≈ 6.3 MiB 原始
RLE 后通常更小
音频 8-bit 11025 mono ≈ 2.4 MiB
32 MiB 盘足够
```

## 容器 BAR1

```text
magic "BAR1"
u16 width, height
u8  fps
u8  flags
u32 frame_count
u32 audio_offset
u32 audio_size
u32 frame_offsets[frame_count]
frame data: 1bpp RLE runs (u16 run_length, alternate black/white)
```

RLE 从黑色开始，按 run 交替；每帧末尾用 0 结束或按 frame_offsets 定长。

## 工具链

```text
tools/badapple2barle.py
  ffmpeg -> gray -> threshold/dither -> 1bpp -> RLE -> BAR1
  --start / --duration 支持短片段
  --audio 生成 11025 mono u8 PCM
```

第一版先做 10 秒无声片段，验证 QEMU 画面；再上全曲和音频。

## Guest 播放器

- 读 ATA LBA（复用 M7a PIO）；
- 解析 BAR1；
- 每帧 RLE 解到 160×120 位图；
- 2× 放大写 VGA `0xA0000`；
- PIT 12/15fps 控制帧间隔；
- ESC/任意键退出（后续）。

## 音频

- 移植 0.9 的 SB16 8-bit mono 11025；
- 音频先启动，视频按 PIT 追帧；
- 先静音跑通画面，再开音频。

## 当前状态（WIP）

- `tools/badapple2barle.py --synthetic`：120 帧 320×192 1bpp，约 42 KB；
- BAR1 + 16×16 dirty tile；
- 内核 ATA LBA0 读取 64 KiB；
- `bar_play` 脏 tile 解码到 VGA；
- QEMU 串口已进入 `BAR1 dirty player`；
- 合成方块已在 QEMU 中显示（仍有少量旧帧竖条，未跑全曲、未上音频）。

## 验收

1. 合成剪影 10 秒：QEMU 画面连续；
2. 真实 Bad Apple 10 秒：可辨认；
3. 全曲 3:39：音画基本同步；
4. CPU 占用、ATA 吞吐、RLE 解码时间记录到 `docs/v1.0-性能.md`。

## 法律

Bad Apple 视频/音频版权不属于本项目。仓库只放转换脚本和合成测试数据；真实片源由用户本地提供，不提交到公开仓库。
