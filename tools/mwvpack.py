#!/usr/bin/env python3
"""Pack raw RGB332 frames (and optional u8 PCM) into MeowOS MWV1/MWV2."""
import struct, sys, os
raw, out = sys.argv[1], sys.argv[2]
w, h, fps = int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
audio = sys.argv[6] if len(sys.argv) > 6 else None
rate = int(sys.argv[7]) if len(sys.argv) > 7 else 11025
size = os.path.getsize(raw)
frame = w * h
if size % frame: raise SystemExit("raw size is not a multiple of frame size")
frames = size // frame
audio_size = os.path.getsize(audio) if audio else 0
if audio_size > 65535: raise SystemExit("audio too large for single SB16 DMA")
with open(raw, "rb") as f, open(out, "wb") as g:
    if audio:
        g.write(struct.pack("<4sHHBB2xIIIIBB2x", b"MWV2", w, h, fps, 0,
                            frame, frames, rate, audio_size, 1, 8))
        with open(audio, "rb") as a:
            g.write(a.read())
    else:
        g.write(struct.pack("<4sHHBB2xII", b"MWV1", w, h, fps, 0, frame, frames))
    while True:
        chunk = f.read(1 << 20)
        if not chunk: break
        g.write(chunk)
print(f"{out}: {frames} frames, {w}x{h}@{fps}, audio={audio_size}")
