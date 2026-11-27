# Notices and third-party components

## Licensing summary

| Component | License |
| --- | --- |
| Source code in this repository (`*.c`, `*.h`, build scripts, tools, `icon.png`) | MIT — see [LICENSE](LICENSE) |
| `frames.bin`, `frames0.bin`, `frames1.bin`, `frames2.bin`, `docs/preview.png` | Third-party derived assets — **not** MIT, see below |
| [libwup / wup-homebrew](https://github.com/ravensclawx/wup-homebrew) | GPL-3.0-or-later — see its own `LICENSE` |

The source files here are MIT-licensed. Building them produces a `bad_apple.wup`
that links against libwup, which is GPL-3.0-or-later; the resulting binary is
therefore subject to the GPL when distributed. This repository does not copy or
redistribute libwup itself — clone it separately as described in the README.

## Bad Apple!! frame data

The animation is the 2009 shadow-art PV "[Touhou] Bad Apple!! PV [Shadow]" by
あにら (Anira), with music by Masayoshi Minoshima / Alstroemeria Records. The
1-bit binary frame dump (`APPLE.BIN`) was published by the
[`(bad)uefiapple`](https://github.com/gcammisa/-bad-uefiapple) project.

The frame files in this repository are mechanically derived from that dump:
box-downscaled from 800×600 to 160×120, thresholded to 1 bit per pixel, and
delta-RLE encoded by `tools/make_frames.py`. All rights in the original
animation, artwork and music remain with their respective owners. No video or
audio master is included here, and no soundtrack is distributed.

`docs/preview.png` is a contact sheet rendered from those derived frames.

## Other components

- `icon.png` was created for this project and is MIT-licensed with the source.
- The build fetches picolibc, compiler-rt, littlefs and tinf on first use; each
  keeps its own license in the SDK's `third_party/` directory.
- This is an unofficial fan project. It is not affiliated with or endorsed by
  Nintendo, Touhou Project, Alstroemeria Records, or the original artists. No
  Nintendo code or firmware is included.
