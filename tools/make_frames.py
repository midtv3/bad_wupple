#!/usr/bin/env python3
"""Build frames.bin: a compact 1-bit Bad Apple!! stream for the Wii U GamePad.

The source is the public-domain-ish 1-bit frame dump used by the (bad)uefiapple
project (6568 frames, 800x600, MSB-first). Each frame is box-downscaled to
160x120, then stored as either a full keyframe or an XOR delta run-length
encoded with this token format:

    token & 0x80 != 0 : literal run of (token & 0x7f) + 1 raw bytes
    token & 0x80 == 0 : repeat run of (token & 0x7f) + 1 copies of the next byte

A delta stream always expands to exactly FRAME_BYTES bytes. The player XORs
literal/repeat values into its persistent frame buffer and repaints only the
source rows whose bytes changed, scaled 4x onto the 640x480 centre of the
GamePad's 854x480 8bpp layer.

Usage:
    python tools/make_frames.py                    # auto-downloads APPLE.zip if needed
    python tools/make_frames.py --zip path/to/APPLE.zip
    python tools/make_frames.py --bin path/to/APPLE.BIN
"""

import argparse
import os
import struct
import sys
import urllib.request
import zipfile

import numpy as np
from PIL import Image

SRC_W, SRC_H = 800, 600
SRC_ROW = SRC_W // 8
NFRAMES = 6568
OUT_W, OUT_H = 160, 120
FRAME_BYTES = OUT_W * OUT_H // 8
FPS = 30
KEY_INTERVAL = 150
ZIP_URL = (
    "https://raw.githubusercontent.com/gcammisa/-bad-uefiapple/main/image/APPLE.zip"
)
MAGIC = b"BADA"


def ensure_source(args):
    if args.bin and os.path.isfile(args.bin):
        return ("bin", args.bin)
    for candidate in (args.zip, "APPLE.zip", os.path.join(os.path.dirname(__file__), "APPLE.zip")):
        if candidate and os.path.isfile(candidate):
            return ("zip", candidate)
    if args.bin or args.zip:
        raise SystemExit("source frame dump not found; pass --zip or --bin")
    print("Downloading APPLE.zip (13 MB) ...", file=sys.stderr)
    path = os.path.join(os.path.dirname(__file__), "APPLE.zip")
    urllib.request.urlretrieve(ZIP_URL, path)
    return ("zip", path)


def frames(kind, path):
    if kind == "bin":
        with open(path, "rb") as f:
            count = 0
            while True:
                raw = f.read(SRC_ROW * SRC_H)
                if len(raw) != SRC_ROW * SRC_H:
                    break
                yield raw
                count += 1
                if count >= NFRAMES:
                    break
    else:
        with zipfile.ZipFile(path) as z, z.open("APPLE.BIN") as f:
            for _ in range(NFRAMES):
                raw = f.read(SRC_ROW * SRC_H)
                if len(raw) != SRC_ROW * SRC_H:
                    break
                yield raw


def downsample(raw):
    bits = np.unpackbits(np.frombuffer(raw, dtype=np.uint8), bitorder="big")
    bits = bits.reshape(SRC_H, SRC_W)
    im = Image.fromarray((bits * 255).astype(np.uint8), "L")
    im = im.resize((OUT_W, OUT_H), Image.Resampling.BOX)
    small = (np.asarray(im) >= 128).astype(np.uint8)
    return np.packbits(small, bitorder="big").tobytes()


def xor(a, b):
    return np.bitwise_xor(np.frombuffer(a, np.uint8), np.frombuffer(b, np.uint8)).tobytes()


def rle(data):
    """Encode bytes into literal/repeat tokens (see module docstring)."""
    out = bytearray()
    n = len(data)
    i = 0
    while i < n:
        v = data[i]
        j = i + 1
        while j < n and data[j] == v and j - i < 128:
            j += 1
        if j - i >= 2:
            out.append(j - i - 1)
            out.append(v)
            i = j
            continue
        k = i
        while k < n and k - i < 128:
            v2 = data[k]
            if k > i and k + 2 < n and data[k + 1] == v2 and data[k + 2] == v2:
                break
            k += 1
        run = k - i
        out.append(0x80 | (run - 1))
        out.extend(data[i:k])
        i = k
    return bytes(out)


def verify(payload, is_key, expected, prev):
    """Decode a record back onto the previous frame and compare."""
    out = bytearray(prev if prev is not None else bytes(FRAME_BYTES))
    if is_key:
        out[:] = payload
        return bytes(out) == expected
    idx = 0
    p = 0
    while idx < FRAME_BYTES:
        tok = payload[p]
        p += 1
        run = (tok & 0x7F) + 1
        if tok & 0x80:
            vals = payload[p:p + run]
            p += run
            if len(vals) != run:
                return False
            for j, v in enumerate(vals):
                out[idx + j] ^= v
        else:
            v = payload[p]
            p += 1
            for j in range(run):
                out[idx + j] ^= v
        idx += run
    return idx == FRAME_BYTES and p == len(payload) and bytes(out) == expected


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--zip", default="APPLE.zip")
    ap.add_argument("--bin", default=None)
    ap.add_argument("--output", default=os.path.join(os.path.dirname(__file__), "..", "frames.bin"))
    ap.add_argument("--verify", action="store_true", help="round-trip check every frame")
    args = ap.parse_args()

    kind, path = ensure_source(args)
    out_path = os.path.abspath(args.output)
    prev = None
    count = 0
    with open(out_path, "wb") as out:
        header = MAGIC + struct.pack(
            "<HHHHIII", OUT_W, OUT_H, FPS, 0, NFRAMES, KEY_INTERVAL, FRAME_BYTES
        )
        assert len(header) == 24
        out.write(header)
        for idx, raw in enumerate(frames(kind, path)):
            cur = downsample(raw)
            is_key = idx == 0 or idx % KEY_INTERVAL == 0
            if is_key:
                payload = cur
            else:
                payload = rle(xor(prev, cur))
            if args.verify and not verify(payload, is_key, cur, prev):
                raise SystemExit(f"round-trip failed at frame {idx}")
            out.write(bytes([1 if is_key else 0]))
            out.write(payload)
            prev = cur
            count = idx + 1
    size = os.path.getsize(out_path)
    print(f"wrote {out_path}: {count} frames, {size / 1048576:.2f} MiB "
          f"({size / count:.0f} bytes/frame avg)")


if __name__ == "__main__":
    main()
