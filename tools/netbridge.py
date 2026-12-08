#!/usr/bin/env python3
"""Push MWV1 to MeowOS via QEMU user-net hostfwd (udp 1234 -> guest 12345)."""
import socket, struct, sys, time

path = sys.argv[1] if len(sys.argv) > 1 else "/tmp/bili.mwv"
dest = ("127.0.0.1", 1234)
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
with open(path, "rb") as f:
    hdr = f.read(20)
    w, h = struct.unpack_from("<HH", hdr, 4)
    fps = hdr[8]
    frame_size, frames = struct.unpack_from("<II", hdr, 12)
    ow, oh = 160, 90
    meta = struct.pack("<4sHHBB2xII", b"MBM1", ow, oh, fps, 0, ow * oh, frames)
    time.sleep(1.0)
    print("netbridge: pushing", frames, "frames", flush=True)
    for _ in range(3):
        s.sendto(meta, dest); time.sleep(0.05)
    for fid in range(frames):
        frame = f.read(frame_size)
        if len(frame) < frame_size: break
        small = bytearray(ow * oh)
        for yy in range(oh):
            row = frame[yy * 2 * w:(yy * 2 + 1) * w]
            for xx in range(ow):
                small[yy * ow + xx] = row[xx * 2]
        fs = ow * oh
        total = (fs + 1187) // 1188
        for idx in range(total):
            chunk = small[idx*1188:(idx+1)*1188]
            pkt = struct.pack("<4sHHHH", b"MBP1", fid, idx, total, len(chunk)) + chunk
            s.sendto(pkt, dest)
            time.sleep(0.001)
        time.sleep(1.0 / max(fps, 1))
print("netbridge: done", flush=True)
