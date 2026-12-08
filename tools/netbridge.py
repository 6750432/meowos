#!/usr/bin/env python3
"""Push MWV1 files to MeowOS over UDP, with playlist and looping."""
import os, socket, struct, sys, time

args = sys.argv[1:]
loop = "--loop" in args
files = [a for a in args if a != "--loop"]
if not files: raise SystemExit("usage: netbridge.py [--loop] file.mwv ...")
dest = ("127.0.0.1", 1234)
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
OW, OH = 160, 90

def meta_pkt(title, fps, frames):
    # MBM1 for maximum compatibility with 0.5 netplay
    return struct.pack("<4sHHBB2xII", b"MBM1", OW, OH, fps, 0, OW * OH, frames)

def send_meta(title, fps, frames):
    for _ in range(3):
        s.sendto(meta_pkt(title, fps, frames), dest)
        time.sleep(0.03)

print("netbridge: pushing", len(files), "clip(s), loop=", loop, flush=True)
while True:
    for path in files:
        with open(path, "rb") as f:
            hdr = f.read(20)
            if hdr[:4] != b"MWV1": raise SystemExit("bad MWV1: " + path)
            w, h = struct.unpack_from("<HH", hdr, 4)
            fps = hdr[8]
            frame_size, frames = struct.unpack_from("<II", hdr, 12)
            title = os.path.basename(path)[:40]
            print("netbridge:", title, frames, "frames", flush=True)
            send_meta(title, fps, frames)
            for fid in range(frames):
                frame = f.read(frame_size)
                if len(frame) < frame_size: break
                small = bytearray(OW * OH)
                for yy in range(OH):
                    row = frame[yy * 2 * w:(yy * 2 + 1) * w]
                    for xx in range(OW):
                        small[yy * OW + xx] = row[xx * 2]
                total = (len(small) + 1187) // 1188
                for idx in range(total):
                    chunk = small[idx*1188:(idx+1)*1188]
                    pkt = struct.pack("<4sHHHH", b"MBP1", fid, idx, total, len(chunk)) + chunk
                    s.sendto(pkt, dest)
                    time.sleep(0.001)
                if fid and fid % 30 == 0:
                    send_meta(title, fps, frames)
                time.sleep(1.0 / max(fps, 1))
    if not loop:
        break
print("netbridge: done", flush=True)
