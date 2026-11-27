# Bad Apple!! for the Wii U GamePad

![Eight decoded frames of the animation](docs/preview.png)

Play the full **Bad Apple!!** shadow-art animation directly on the Wii U
GamePad's own screen, with [libwup](https://github.com/ravensclawx/wup-homebrew).
No Wii U console is required — only a GamePad with the Homebrew Menu installed.

Status: **tested on real hardware**. The 6568-frame, 30 fps video plays from a
56 KB app and about 4 MiB of frame data.

## Features

- Uses the firmware's 854×480, 8 bpp layer directly; no RGB565 framebuffer is
  allocated and RAM use stays small.
- 1-bit frames are XOR-delta + run-length encoded, then decoded on the pad.
  Only changed rows are repainted, so quiet frames are cheap.
- The video is split into three FTP-safe parts and stitched seamlessly at
  keyframe boundaries.
- Controls: **A** pause/resume, **+** restart, **HOME**/**B** quit. Auto-loops.

## Requirements

- LLVM 19 toolchain: `clang`, `ld.lld`, `llvm-ar`, `llvm-nm`, `llvm-objcopy`.
  On Windows, the default install at `C:\Program Files\LLVM\bin` is detected
  automatically.
- Python 3 with pinned build tools:

  ```sh
  python -m pip install meson==1.5.2 ninja pillow
  ```

  Meson is pinned to 1.5.2 because newer versions reject libwup's Windows
  cross-build prefix. Pillow is needed to generate fonts and the frame data.
- `git` on `PATH`. The first build fetches picolibc, compiler-rt, littlefs and
  tinf into the SDK's `third_party/` directory.
- A GamePad with the Homebrew Menu installed and connected to your network.

## SDK layout

Clone `wup-homebrew` **next to this repository** — libwup's build script uses a
relative path:

```
<parent>/
├── wupapple/        <- this repository
└── wup-homebrew/    <- git clone https://github.com/ravensclawx/wup-homebrew.git
```

## Building

Windows:

```bat
build.cmd
```

On Linux/macOS, make sure the LLVM tools are on `PATH` and run:

```sh
python ../wup-homebrew/libwup/tools/wupbuild.py .
```

Output: `build/apps/bad_apple.wup` (about 56 KB). The first build spends a
minute or so compiling the C library; later builds are quick.

## Installing

The app and its data files must live together in **`/apps/bad_apple/`** on the
GamePad. That folder name matters: libwup resolves relative paths such as
`fopen("frames0.bin", "rb")` against the app's own directory.

Everything can be installed over FTP while the Homebrew Menu is running
(`ftp://<pad-ip>`, passive mode):

1. Create `/apps/bad_apple/` if needed. When replacing an existing app, delete
   the old `bad_apple.wup` first (`DELE`), then `STOR` the newly built one from
   `build/apps/bad_apple.wup`.
2. `STOR` `frames0.bin`, `frames1.bin` and `frames2.bin` into that folder.

   The pad transfers at roughly 12 KB/s (about 2 minutes per part). Keep each
   upload below ~2.5 MB — its FTP server resets longer transfers and supports
   neither `REST` nor `APPE`.

Alternative: press **Y** in the Homebrew Menu and send the `.wup` with the
Netloader, then use FTP only for the three video parts. FTP is unavailable
while an app is open.

For an App Store package, place the `.wup` and the three parts in
`apps/bad_apple/` inside the zip.

## Controls

| Action | Button |
| --- | --- |
| Pause / resume | A (silhouettes dim while paused) |
| Restart from frame 1 | + |
| Quit to Homebrew Menu | HOME or B |

The video loops automatically at the end.

## How it works

`main.c` drives playback from `wup_us()` at 30 fps and polls buttons each loop.
`badapple.c` decodes one record into a persistent 160×120, 1-bit frame, expands
it 4× into a 640×480 image centred on screen (107 px bars on each side), and
calls `wup_present8()` only for the dirty row range. A `lut[256][32]` table
turns one source byte into one scaled row with a single `memcpy`. Palette
entry 0 is black and entry 1 is white. Two colours and a single paletted layer
mean no extra framebuffer is needed.

When a part runs out, the player transparently opens the next one. Each part
begins with a keyframe, so the decoded image and timeline stay continuous.

### Stream format

All integers are little-endian.

- 24-byte header: magic `"BADA"`, width `160`, height `120`, fps `30`,
  reserved, frame count, keyframe interval `150`, frame size `2400`.
- One flags byte per frame. Bit 0 set means a full keyframe: 2400 raw bytes.
  Otherwise it is an RLE delta:
  - `0x80 | run-1` followed by `run` raw bytes — literal run;
  - `run-1` followed by one byte — repeat run.

  Decoding XORs those values into the previous frame, producing exactly 2400
  bytes. Keyframes every 150 frames bound drift and allow restarts.

The parts are cut at frame 2100 and frame 4350, both keyframe boundaries.

## Regenerating the video data

The frame files are committed, so this is only needed if you want to rebuild
them. `tools/make_frames.py` downloads the public 1-bit frame dump from
[`(bad)uefiapple`](https://github.com/gcammisa/-bad-uefiapple), downscales each
frame from 800×600 to 160×120 with a box filter, delta-RLE encodes it and
writes `frames.bin`:

```sh
python tools/make_frames.py --verify
python tools/split_frames.py
```

`--verify` round-trip checks every frame. You can pass `--zip PATH` or
`--bin PATH` to reuse a local copy of `APPLE.zip` / `APPLE.BIN`.
`tools/split_frames.py` writes `frames0.bin`, `frames1.bin` and `frames2.bin`
(1.27 / 1.37 / 1.43 MiB).

## Troubleshooting

- **"frames0/1/2.bin are missing or invalid"** — all three parts must be in
  `/apps/bad_apple/`, next to `bad_apple.wup`.
- **FTP upload resets** — keep each file under ~2.5 MB and use the split parts.
  Raise your FTP client's timeout to 120–300 s.
- **Netloader "not enough space"** — delete partial uploads first; the pad
  needs the app's size free even when replacing an existing file.
- **`picolibc needs ninja`** — install `ninja` with pip and make sure your
  Python scripts directory is on `PATH`; `build.ps1` attempts this on Windows.
- **`no WUP_APP(...) header in the sources`** — `WUP_APP("Bad Apple")` must
  remain in `main.c`.

## Audio

No soundtrack is included. The source frame dump has no audio; libwup exposes
`wup_audio_queue()` if you want to add music.

## Credits and licensing

- Source code is licensed under the [MIT License](LICENSE).
- The animation is the 2009 shadow-art PV by あにら, using music by Masayoshi
  Minoshima / Alstroemeria Records. The derived 1-bit frames come from
  [`(bad)uefiapple`](https://github.com/gcammisa/-bad-uefiapple). These assets
  are **not** covered by the MIT license; see [NOTICE.md](NOTICE.md).
- [libwup and the Homebrew Menu](https://github.com/ravensclawx/wup-homebrew)
  are by the wup-homebrew project and remain under their own licenses.
- This is an unofficial fan project, not affiliated with or endorsed by
  Nintendo or the original artists. No Nintendo firmware or code is included.
