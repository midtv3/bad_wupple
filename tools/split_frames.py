#!/usr/bin/env python3
"""Split frames.bin into parts small enough for the GamePad's FTP timeout.

The pad's FTP server resets a STOR after roughly 2.5 MB / 3.5 minutes and has
no REST or APPE, so the 4 MB stream is split at keyframe boundaries (multiples
of 150 frames). Each part has its own 24-byte header and starts with a full
keyframe, so the player can switch parts seamlessly without losing continuity.

Usage: python tools/split_frames.py [frames.bin]
"""

import os
import struct
import sys

FB = 2400
HEADER_SIZE = 24
BOUNDARIES = (2100, 4350)  # both multiples of the 150-frame keyframe interval


def read_record(f):
    flags = f.read(1)
    if not flags:
        return None
    payload = bytearray()
    if flags[0] & 1:
        payload.extend(f.read(FB))
    else:
        idx = 0
        while idx < FB:
            tok = f.read(1)[0]
            payload.append(tok)
            run = (tok & 0x7f) + 1
            if tok & 0x80:
                data = f.read(run)
                if len(data) != run:
                    raise SystemExit('truncated literal run')
                payload.extend(data)
            else:
                payload.append(f.read(1)[0])
            idx += run
    return bytes(flags) + bytes(payload)


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(__file__), '..', 'frames.bin')
    outdir = os.path.dirname(os.path.abspath(src))
    with open(src, 'rb') as f:
        header = f.read(HEADER_SIZE)
        if header[:4] != b'BADA':
            raise SystemExit('not a frames.bin (bad magic)')
        frames = struct.unpack_from('<I', header, 12)[0]
        handles = []
        try:
            for i in range(len(BOUNDARIES) + 1):
                path = os.path.join(outdir, f'frames{i}.bin')
                h = open(path, 'wb')
                h.write(header)  # same header in every part
                handles.append(h)

            part = 0
            for idx in range(frames):
                rec = read_record(f)
                if rec is None:
                    raise SystemExit(f'expected {frames} frames, got {idx}')
                if idx in BOUNDARIES:
                    part += 1
                handles[part].write(rec)
        finally:
            for h in handles:
                h.close()

    for i in range(len(BOUNDARIES) + 1):
        path = os.path.join(outdir, f'frames{i}.bin')
        print(f'{path}: {os.path.getsize(path) / 1048576:.2f} MiB')


if __name__ == '__main__':
    main()
