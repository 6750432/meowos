#!/usr/bin/env python3
"""Bad Apple / synthetic 1bpp BAR1 encoder for MeowOS.

Format (little endian):
  header 16B: "BAR1", u16 w, u16 h, u8 fps, u8 mode, u16 frames,
              u32 total_size (patched at offset 12)
  frame: u16 repeat, u8 mode, u8 rsvd
         mode 0: w*h/8 bytes 1bpp
         mode 1: 30B tile bitset + N*32B 16x16 1bpp tiles
"""
import argparse, struct, math, subprocess, sys

W, H = 320, 192
TW, TH = 16, 16
COLS, ROWS = W // TW, H // TH
TILE_BYTES = TW * TH // 8
BITSET = (COLS * ROWS + 7) // 8


def blank():
    return bytearray(W * H // 8)


def put_px(bits, x, y, white):
    if 0 <= x < W and 0 <= y < H:
        i = y * W + x
        if white:
            bits[i >> 3] |= 1 << (7 - (i & 7))
        else:
            bits[i >> 3] &= ~(1 << (7 - (i & 7)))


def draw_box(bits, x, y, w, h):
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            put_px(bits, xx, yy, True)


def tile(bits, tx, ty):
    out = bytearray(TILE_BYTES)
    for y in range(TH):
        for x in range(TW):
            i = (ty * TH + y) * W + tx * TW + x
            if bits[i >> 3] & (1 << (7 - (i & 7))):
                j = y * (TW // 8) + x // 8
                out[j] |= 1 << (7 - (x & 7))
    return out


def frame_delta(prev, cur):
    bitset = bytearray(BITSET)
    tiles = []
    for ty in range(ROWS):
        for tx in range(COLS):
            a = tile(prev, tx, ty)
            b = tile(cur, tx, ty)
            if a != b:
                idx = ty * COLS + tx
                bitset[idx >> 3] |= 1 << (7 - (idx & 7))
                tiles.append(b)
    return bitset, tiles


def make_synthetic(frames=120):
    out = bytearray(struct.pack('<4sHHBBH', b'BAR1', W, H, 12, 0, frames) + b'\0\0\0\0')
    prev = blank()
    for n in range(frames):
        cur = blank()
        x = (n * 2) % (W - 40)
        y = 8 + (n % 120)
        draw_box(cur, x, y, 40, 24)
        if n == 0:
            # encode first frame as dirty-all, so the guest needs no full decoder
            bitset = bytearray([0xFF] * BITSET)
            tiles = []
            for ty in range(ROWS):
                for tx in range(COLS):
                    tiles.append(tile(cur, tx, ty))
            out += struct.pack('<HBB', 1, 1, 0) + bitset
            for t in tiles:
                out += t
        else:
            bitset, tiles = frame_delta(prev, cur)
            out += struct.pack('<HBB', 1, 1, 0) + bitset
            for t in tiles:
                out += t
        prev = cur
    # patch total size
    struct.pack_into('<I', out, 12, len(out))
    return bytes(out)


def make_video(path, fps=12):
    cmd = ['ffmpeg','-v','error','-i',path,'-vf',f'scale={W}:{H},format=gray',
           '-r',str(fps),'-f','rawvideo','-']
    data = subprocess.check_output(cmd)
    n = len(data) // (W*H)
    out = bytearray(struct.pack('<4sHHBBH', b'BAR1', W, H, fps, 0, n) + b'\0\0\0\0')
    prev = blank()
    for k in range(n):
        raw = data[k*W*H:(k+1)*W*H]
        cur = blank()
        for i, v in enumerate(raw):
            if v >= 128:
                cur[i >> 3] |= 1 << (7 - (i & 7))
        if k == 0:
            bitset = bytearray([0xFF] * BITSET)
            tiles = [tile(cur, tx, ty) for ty in range(ROWS) for tx in range(COLS)]
        else:
            bitset, tiles = frame_delta(prev, cur)
        out += struct.pack('<HBB', 1, 1, 0) + bitset
        for t in tiles:
            out += t
        prev = cur
    struct.pack_into('<I', out, 12, len(out))
    return bytes(out)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--synthetic', action='store_true')
    ap.add_argument('--input')
    ap.add_argument('--fps', type=int, default=12)
    ap.add_argument('-o', '--out', default='/tmp/badapple.bar')
    ap.add_argument('--frames', type=int, default=120)
    a = ap.parse_args()
    if a.input:
        data = make_video(a.input, a.fps)
    elif a.synthetic:
        data = make_synthetic(a.frames)
    else:
        raise SystemExit('use --synthetic or --input video')
    with open(a.out, 'wb') as f:
        f.write(data)
    print(f'{a.out}: {len(data)} bytes, {a.frames} frames, {W}x{H} 1bpp')


if __name__ == '__main__':
    main()
