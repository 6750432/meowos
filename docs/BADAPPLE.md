# Bad Apple on MeowOS — CPU-only 1bpp

> 当前结果：真实 10 秒片段，320×192 1bpp，125 帧，12fps，**10.44s 播完**。
> 纯汇编、VGA mode 13h、无 GPU；dirty tile 与 full 渲染停帧**逐像素一致**。

## 当前实现

```text
片源：/tmp/ba.mp4（B 站 10 秒片段，宿主机本地）
转换：tools/badapple2barle.py -> /tmp/ba.bar
容器：BAR1，125 帧，320×192 1bpp，256,970 B
加载：QEMU fw_cfg，name=opt/meow/bar，上限 512 KiB
显示：VGA mode 13h（320×200×8），画面放在 y=4..195
更新：16×16 dirty tile，30 B bitset，逐 tile 32 B
节拍：PIT 校准 TSC，绝对 1/12s 截止时间
停止：最后一帧后打印 BAR1 done，cli/hlt 停在画面上
```

串口：

```text
MeowBoot 0.9
MeowOS v1.0 x86_64 M8c-b: JPEG SOF parse
PMM 00300000
BAR1 dirty player
BAR1 done
```

## BAR1 格式（v1，实际实现）

小端：

```text
header 16 B:
  0   char[4]  "BAR1"
  4   u16      width       (320)
  6   u16      height      (192)
  8   u8       fps         (12)
  9   u8       reserved
  10  u16      frame_count (125)
  12  u32      total_size  (整文件字节数)

每帧:
  0   u16 repeat
  2   u8  mode           0=full，1=dirty tile
  3   u8  reserved

mode 0:
  width*height/8 字节，逐行 1bpp，行内 MSB 在左

mode 1:
  30 B tile bitset：20×12 tiles，MSB 在左，idx = ty*20+tx
  然后每个置位 tile 32 B：
    16 行 × u16 大端；每行 16 像素，MSB 在左
```

## 白条根因

dirty 路径原来用 `movzwl` 读 tile 行，然后直接测 `0x8000`。x86 是小端，
`movzwl` 把 tile 的第 2 个字节放进了高 8 位，于是每个 16 像素行实际写成：

```text
x8..x15, x0..x7
```

也就是左右两个 8 像素半行互换。白像素总数、每行总数都不变，所以表现为
竖向白条而不是简单撕裂；full 路径按字节顺序写，因此正常。

修复：

```asm
movzwl 0(%r15), %eax
rolw   $8, %ax          /* BAR1 行是 big-endian */
```

同时把逐像素写改成查表：

```text
8-bit -> 8 个 palette 字节（0 或 15）
每行 2 次 8 字节写，16 行/tile
```

QEMU/KVM 实测 dirty 呈现平均约 **20,570 cycles/帧**（3.4GHz 下约 6µs），
远小于 83.3ms 帧预算；当前没有上 Mode X/双页的必要。

## 节拍

不能写死 `TSC cycles/frame`：同一份 `800,000,000` 在这台 3.4GHz 机器上是
235ms/帧，10 秒片段会播成 33 秒。

当前做法：

1. 启动时用 PIT channel 2 的 6 个 1/12s 参考段校准 TSC；
2. 每帧开始时记录绝对截止时间 `now + tsc_frame`；
3. 解码/写 VGA 后等到截止时间。

实测 125 帧播放区间 **10.437s**（目标 10.417s），解码时间被吸收进帧预算。

## 工具链

```text
tools/badapple2barle.py
  ffmpeg -> gray -> threshold -> 1bpp -> dirty tiles -> BAR1
  --synthetic 生成合成测试片段
  --input     从本地视频生成
```

真实片源不提交到仓库。

## 验收

```text
播放：125 帧 / 10.437s
停帧：最后一帧保持，不进入后续 JPEG/RLE demo
dirty vs full：0xA0000 的 64,000 B 完全一致
dirty vs 离线真值：0 个像素差异
白色像素：26,376（两条路径相同）
```

同帧 full/dirty 截图：

```text
/tmp/final-dirty.ppm
/tmp/final-full.ppm
```

两者缩放后 SHA-256 相同。

## 还没做

- 音频（SB16 8-bit mono 11025Hz）；
- 全曲 3:39 与 ATA 流式读取；
- ESC/按键退出；
- 自适应丢帧（当前解码超预算时会自然掉帧，但无统计）；
- Mode X 双页（当前不需要，保留为后续消除扫描撕裂的选项）。
