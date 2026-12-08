#!/usr/bin/env python3
"""Pack raw RGB332 frames into MeowOS MWV1."""
import struct, sys, os
raw, out = sys.argv[1], sys.argv[2]
w, h, fps = int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
size = os.path.getsize(raw)
frame = w * h
if size % frame: raise SystemExit("raw size is not a multiple of frame size")
frames = size // frame
with open(raw, "rb") as f, open(out, "wb") as g:
    g.write(struct.pack("<4sHHBB2xII", b"MWV1", w, h, fps, 0, frame, frames))
    while True:
        chunk = f.read(1 << 20)
        if not chunk: break
        g.write(chunk)
print(f"{out}: {frames} frames, {w}x{h}@{fps}")
