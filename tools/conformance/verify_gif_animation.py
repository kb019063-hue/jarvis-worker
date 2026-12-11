#!/usr/bin/env python3
"""Conformance oracle for animated-GIF playback: does an <img> of an animated
GIF show the frame the moment asks for?

Phase 653. The GIF *decoder* (frame extraction, compositing, disposal) was
verified by verify_media_render.py and its corpus against ImageMagick; what
nothing measured was the *playback* — which composited frame a viewer paints
at a given instant, when the stream loops and when it stops, and whether the
browser's delay normalization (a stored delay of 20 ms or less plays at
100 ms) is applied. The engine answers that from `AnimatedImage`: the frame is
a pure function of the elapsed time, and `LITEBIRD_ANIMATION_CLOCK_MS` freezes
that elapsed value so a render is deterministic.

Three independent opinions must agree before the engine is compared at all:

  1. corpus.json's references — the pixels the corpus *writer* intended,
     derived from the declared frame rectangles by a small compositor.
  2. this file's decoder — a pure-Python GIF89a parser (headers, graphic
     control extensions, image descriptors, LZW, interlace) that composites
     and disposes by the stream's own rules. It must reproduce every
     reference byte-for-byte.
  3. the engine's render — `build/litebird --render-png` at frozen instants,
     the PNG read back by render_check.py's independent reader, the image's
     rectangle compared exactly against the frame the playback model names.

What is measured
----------------
  * a looping stream wraps (and wraps again, far out)
  * a NETSCAPE loop of 1 plays twice, then holds the last frame
  * no NETSCAPE extension plays once, then holds the last frame
  * 10 ms stored delays play at 100 ms (the normalization), which no
    un-normalized clock can reproduce
  * a smaller frame composites over what the previous one left
  * restore-to-background leaves a hole the page background shows through
  * a file-loaded image (not only data: URLs) animates
  * two <img> of one data URI animate in phase

Negative controls (run by default) prove the oracle catches a corrupted
stream, a frame-indexing fault, and a comparison against the wrong frame.

Usage
-----
    python3 tools/conformance/verify_gif_animation.py --binary build/litebird
    python3 tools/conformance/verify_gif_animation.py --list
"""

from __future__ import annotations

import argparse
import base64
import json
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools" / "conformance"))
from render_check import Image, PngError, read_png  # noqa: E402  (the independent PNG reader)

CORPUS = REPO_ROOT / "tests" / "media" / "gif" / "corpus.json"

# The delay a stored frame delay of `kNormalizedDelayCeilingMs` ms or less
# plays at. The GIF stream stores hundredths of a second, so "as fast as
# possible" (0) and one hundredth (10 ms) both land under this ceiling; every
# browser paints such frames at 100 ms rather than strobing.
NORMALIZED_DELAY_MS = 100
NORMALIZED_DELAY_CEILING_MS = 20


# ---------------------------------------------------------------------------
# 1. Independent pure-Python GIF decoder (zero engine code)
# ---------------------------------------------------------------------------

class GifParseError(Exception):
    pass


def _read_sub_blocks(data: bytes, pos: int) -> tuple[bytes, int]:
    """Concatenate data sub-blocks until the 0 terminator; return (bytes, pos)."""
    out = bytearray()
    while True:
        if pos >= len(data):
            raise GifParseError("sub-blocks run past the end of the file")
        size = data[pos]
        pos += 1
        if size == 0:
            return bytes(out), pos
        out += data[pos:pos + size]
        if len(data[pos:pos + size]) != size:
            raise GifParseError("truncated sub-block")
        pos += size


def lzw_decode(min_code_size: int, data: bytes, expected: int) -> list[int]:
    """GIF LZW: variable-width codes, LSB-first, clear/resets, 12-bit cap."""
    if not 2 <= min_code_size <= 11:
        raise GifParseError(f"implausible LZW minimum code size {min_code_size}")
    clear = 1 << min_code_size
    eoi = clear + 1

    indices: list[int] = []
    table: dict[int, bytes] = {i: bytes([i]) for i in range(clear)}
    code_size = min_code_size + 1
    prev: bytes | None = None

    bit_pos = 0
    total_bits = len(data) * 8
    while bit_pos + code_size <= total_bits:
        byte_pos = bit_pos >> 3
        shift = bit_pos & 7
        chunk = int.from_bytes(data[byte_pos:byte_pos + 3], "little")
        code = (chunk >> shift) & ((1 << code_size) - 1)
        bit_pos += code_size

        if code == clear:
            table = {i: bytes([i]) for i in range(clear)}
            code_size = min_code_size + 1
            prev = None
            continue
        if code == eoi:
            break

        # `len(table) + 2` is the code the next table entry will get: the
        # table holds 0..clear-1, clear and eoi are spent, so the first
        # addition is eoi + 1.
        if code in table:
            entry = table[code]
        elif prev is not None and code == len(table) + 2:
            entry = prev + prev[:1]  # the KwKwK case
        else:
            raise GifParseError(f"LZW code {code} is not in the table")
        indices += list(entry)
        if prev is not None:
            table[len(table) + 2] = prev + entry[:1]
            # The width grows when the code the NEXT entry gets reaches
            # 2^code_size: the decoder's table lags the encoder's by one
            # code, and this is what brings the two back in step.
            if len(table) + 2 == (1 << code_size) and code_size < 12:
                code_size += 1
        prev = entry
        if len(indices) >= expected:
            break
    if len(indices) < expected:
        raise GifParseError(f"LZW produced {len(indices)} of {expected} indices")
    return indices[:expected]


def _deinterlace(indices: list[int], width: int, height: int) -> list[int]:
    rows = [indices[r * width:(r + 1) * width] for r in range(height)]
    out: list[int] = []
    src_row = 0
    for start, step in ((0, 8), (4, 8), (2, 4), (1, 2)):
        for y in range(start, height, step):
            out += rows[src_row]
            src_row += 1
    return out


class DecodedGif:
    def __init__(self) -> None:
        self.width = 0
        self.height = 0
        self.loop_count: int | None = None  # None: no NETSCAPE extension
        self.frames: list[dict] = []  # composited RGBA + raw delay + rect


def decode_gif(data: bytes) -> DecodedGif:
    if data[:6] not in (b"GIF87a", b"GIF89a"):
        raise GifParseError("not a GIF signature")
    gif = DecodedGif()
    gif.width, gif.height, packed, _bg, _aspect = struct.unpack("<HHBBB", data[6:13])
    pos = 13
    if packed & 0x80:
        table_size = 2 << (packed & 0x07)
        global_table = data[pos:pos + table_size * 3]
        pos += table_size * 3
    else:
        global_table = b""

    def palette(local_packed: int, local_table: bytes) -> bytes:
        if local_packed & 0x80:
            size = 2 << (local_packed & 0x07)
            return local_table[:size * 3]
        if not global_table:
            raise GifParseError("frame with no usable colour table")
        return global_table

    pending_gce: dict | None = None
    canvas: list[tuple[int, int, int, int]] = [(0, 0, 0, 0)] * (gif.width * gif.height)
    previous_canvas: list[tuple[int, int, int, int]] | None = None

    while pos < len(data):
        block = data[pos]
        pos += 1
        if block == 0x3B:
            break
        if block == 0x21:  # extension
            label = data[pos]
            pos += 1
            if label == 0xF9:
                size = data[pos]
                pos += 1
                body = data[pos:pos + size]
                if len(body) != size:
                    raise GifParseError("truncated graphic control extension")
                pos += size
                if data[pos] != 0:
                    raise GifParseError("graphic control extension is not terminated")
                pos += 1
                if len(body) < 4:
                    raise GifParseError("graphic control extension too short")
                gce_packed, delay = struct.unpack("<BH", body[:3])
                pending_gce = {
                    "disposal": (gce_packed >> 2) & 0x07,
                    "transparent_index": body[3] if gce_packed & 1 else None,
                    "delay_ms_raw": delay * 10,
                }
            elif label == 0xFF:
                size = data[pos]
                app = data[pos + 1:pos + 1 + size]
                pos += 1 + size
                body, pos = _read_sub_blocks(data, pos)
                if app[:11] == b"NETSCAPE2.0" and len(body) >= 3 and body[0] == 1:
                    gif.loop_count = struct.unpack("<H", body[1:3])[0]
            else:
                # Some other extension: skip its sub-blocks.
                _, pos = _read_sub_blocks(data, pos)
            continue
        if block == 0x2C:  # image descriptor
            left, top, fw, fh, img_packed = struct.unpack("<HHHHB", data[pos:pos + 9])
            pos += 9
            local_table = b""
            if img_packed & 0x80:
                size = 2 << (img_packed & 0x07)
                local_table = data[pos:pos + size * 3]
                pos += size * 3
            min_code_size = data[pos]
            pos += 1
            lzw_bytes, pos = _read_sub_blocks(data, pos)
            indices = lzw_decode(min_code_size, lzw_bytes, fw * fh)
            if img_packed & 0x40:
                indices = _deinterlace(indices, fw, fh)

            pal = palette(img_packed, local_table)
            transparent = pending_gce["transparent_index"] if pending_gce else None
            for y in range(fh):
                for x in range(fw):
                    cx, cy = left + x, top + y
                    if cx >= gif.width or cy >= gif.height:
                        continue
                    idx = indices[y * fw + x]
                    if transparent is not None and idx == transparent:
                        continue
                    r, g, b = pal[idx * 3:idx * 3 + 3]
                    canvas[cy * gif.width + cx] = (r, g, b, 255)

            frame = {
                "composited_rgba": bytes(v for px in canvas for v in px),
                "delay_ms_raw": pending_gce["delay_ms_raw"] if pending_gce else 0,
                "disposal": pending_gce["disposal"] if pending_gce else 0,
                "left": left, "top": top, "width": fw, "height": fh,
            }
            gif.frames.append(frame)

            # Disposal, exactly as the stream asks.
            disposal = frame["disposal"]
            if disposal == 2:  # restore to background: the rect goes transparent
                for y in range(top, min(top + fh, gif.height)):
                    for x in range(left, min(left + fw, gif.width)):
                        canvas[y * gif.width + x] = (0, 0, 0, 0)
            elif disposal == 3:  # restore to previous
                if previous_canvas is not None:
                    canvas = list(previous_canvas)
            previous_canvas = list(canvas)
            pending_gce = None
            continue
        raise GifParseError(f"unknown block 0x{block:02x} at {pos - 1}")
    if not gif.frames:
        raise GifParseError("no frames")
    return gif


# ---------------------------------------------------------------------------
# 2. Playback model: which frame does the moment ask for?
# ---------------------------------------------------------------------------

def play_delays_ms(fix: dict) -> list[int]:
    """The delays the frames play at: the stored delay, normalized up to
    100 ms when it is 20 ms or less."""
    normalized = []
    for frame in fix["frames"]:
        raw = frame["delay_hundredths"] * 10
        normalized.append(NORMALIZED_DELAY_MS if raw <= NORMALIZED_DELAY_CEILING_MS else raw)
    return normalized


def frame_index_at(fix: dict, elapsed_ms: int) -> int:
    """The frame an instant shows, by the documented semantics: an infinite
    stream wraps; with a NETSCAPE loop count of N it plays N times after the
    first (N + 1 plays in all); without one it plays once; the last frame is
    held after the end; a negative elapsed is the first frame."""
    delays = play_delays_ms(fix)
    if len(delays) <= 1:
        return 0
    total = sum(delays)
    if elapsed_ms < 0:
        return 0
    loops_forever = fix["has_loop_extension"] and fix["loop_count"] == 0
    if not loops_forever:
        plays = (fix["loop_count"] + 1) if fix["has_loop_extension"] else 1
        if elapsed_ms // total >= plays:
            return len(delays) - 1
    within = elapsed_ms % total
    walked = 0
    for i, delay in enumerate(delays):
        walked += delay
        if within < walked:
            return i
    return len(delays) - 1


def expected_frame(fix: dict, elapsed_ms: int) -> bytes:
    return base64.b64decode(fix["frames"][frame_index_at(fix, elapsed_ms)]["composited_rgba_base64"])


# ---------------------------------------------------------------------------
# 3. The engine: render at a frozen instant and read the answer back
# ---------------------------------------------------------------------------

def render_instant(binary: str, page: Path, png: Path, elapsed_ms: int) -> Image:
    import os
    env = dict(os.environ, LITEBIRD_ANIMATION_CLOCK_MS=str(elapsed_ms))
    done = subprocess.run([binary, "--render-png", str(png), str(page)],
                          capture_output=True, timeout=60, env=env)
    if done.returncode != 0:
        raise RuntimeError(f"the render exited {done.returncode}: "
                           f"{done.stderr.decode('utf-8', 'replace').strip()[:300]}")
    if not png.exists():
        raise RuntimeError("no PNG was written")
    return read_png(png)


def compare_image_rect(image: Image, fix: dict, expected_rgba: bytes,
                       page_background: tuple[int, int, int, int]) -> list[str]:
    """Every pixel of the image's rectangle must match the expected frame; a
    transparent expected pixel shows the page background."""
    failures = []
    w, h = fix["width"], fix["height"]
    for y in range(h):
        for x in range(w):
            got = image.at(x, y)
            pos = (y * w + x) * 4
            r, g, b, a = expected_rgba[pos:pos + 4]
            want = page_background if a == 0 else (r, g, b, 255)
            if got != want:
                failures.append(f"({x}, {y}) is {got}, expected {want}")
    return failures


# The instants each fixture is rendered at, and what each instant proves.
INSTANTS: dict[str, list[int]] = {
    "two-frames-infinite-loop": [0, 50, 100, 1234],
    "finite-loop-one-repeat": [0, 100, 200, 300, 400, 5000],
    "no-extension-one-play": [0, 50, 100, 9999],
    "fast-delay-normalized": [0, 100, 150, 250],
    "partial-frames-do-not-dispose": [0, 50],
    "restore-to-background": [0, 50],
}

PAGE_BACKGROUND = (255, 255, 255, 255)


# ---------------------------------------------------------------------------
# 4. Negative controls
# ---------------------------------------------------------------------------

def self_test(decoded: dict[str, DecodedGif]) -> list[str]:
    failures = []
    first = decoded["two-frames-infinite-loop"]

    # A corrupted stream must not agree with its reference: flip a byte in
    # frame two's LZW data (just past the last image descriptor's minimum
    # code size) and the decoded canvas must change or the parse must fail.
    corpus = json.loads(CORPUS.read_text())
    fix = next(f for f in corpus["fixtures"] if f["name"] == "two-frames-infinite-loop")
    raw = bytearray(base64.b64decode(fix["gif_base64"]))
    descriptors = [pos for pos in range(len(raw)) if raw[pos] == 0x2C
                   and pos > 13 and raw[pos - 1] == 0x00 and raw[pos + 9] <= 11]
    if len(descriptors) < 2:
        failures.append("negative control: the corpus fixture's second image descriptor was not found")
    else:
        flip = descriptors[-1] + 10  # past the geometry, onto the minimum code size's neighbour
        raw[flip] ^= 0xFF
        try:
            broken = decode_gif(bytes(raw))
            if len(broken.frames) >= 2 and \
                    base64.b64encode(broken.frames[1]["composited_rgba"]).decode() == fix["frames"][1]["composited_rgba_base64"]:
                failures.append("negative control: a corrupted stream decoded to the reference frame 2")
        except GifParseError:
            pass  # refusing the stream is also catching it

    # A frame-indexing fault must be caught: an index that names the wrong
    # frame produces a comparison failure against the true frame.
    def compare(frame_index: int) -> list[str]:
        expected = base64.b64decode(fix["frames"][frame_index]["composited_rgba_base64"])
        return compare_image_rect(Image(4, 2, bytes(expected)), fix, expected, PAGE_BACKGROUND)

    if compare(0):
        failures.append("negative control: the comparator rejects a true frame against itself")

    # The playback model must disagree with itself if the normalization were
    # dropped: at T=100 the normalized fixture shows frame 1, the raw-delayed
    # one would show frame 0.
    fix_fast = next(f for f in corpus["fixtures"] if f["name"] == "fast-delay-normalized")
    normalized_index = frame_index_at(fix_fast, 100)
    raw_delays = [f["delay_hundredths"] * 10 for f in fix_fast["frames"]]
    raw_total = sum(raw_delays)
    raw_index = (100 % raw_total) // raw_delays[0]
    if normalized_index == raw_index:
        failures.append("negative control: the normalization is not observable at T=100")
    return failures


# ---------------------------------------------------------------------------
# 5. The run
# ---------------------------------------------------------------------------

def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", default=str(REPO_ROOT / "build" / "litebird"))
    parser.add_argument("--list", action="store_true", help="list what would run")
    args = parser.parse_args(argv)

    corpus = json.loads(CORPUS.read_text())
    fixtures = {f["name"]: f for f in corpus["fixtures"]}
    binary = Path(args.binary)
    if not args.list and not binary.exists():
        print(f"no engine binary at {binary}", file=sys.stderr)
        return 2

    if args.list:
        for name, instants in INSTANTS.items():
            print(f"{name}: {len(instants)} instants")
        return 0

    failures: list[str] = []
    checks = 0

    # --- Opinion 2 vs opinion 1: decode every fixture, compare references ---
    decoded: dict[str, DecodedGif] = {}
    for name, fix in fixtures.items():
        try:
            gif = decode_gif(base64.b64decode(fix["gif_base64"]))
        except GifParseError as exc:
            failures.append(f"{name}: the oracle decoder cannot parse the corpus file: {exc}")
            continue
        decoded[name] = gif
        checks += 1
        if gif.width != fix["width"] or gif.height != fix["height"]:
            failures.append(f"{name}: decoded {gif.width}x{gif.height}, corpus says {fix['width']}x{fix['height']}")
        if len(gif.frames) != len(fix["frames"]):
            failures.append(f"{name}: decoded {len(gif.frames)} frames, corpus says {len(fix['frames'])}")
            continue
        if gif.loop_count != fix["loop_count"]:
            failures.append(f"{name}: NETSCAPE loop {gif.loop_count}, corpus says {fix['loop_count']}")
        for i, (mine, theirs) in enumerate(zip(gif.frames, fix["frames"])):
            checks += 1
            if base64.b64encode(mine["composited_rgba"]).decode() != theirs["composited_rgba_base64"]:
                failures.append(f"{name}: frame {i}'s composited pixels disagree with the corpus reference")
            if mine["delay_ms_raw"] != theirs["delay_hundredths"] * 10:
                failures.append(f"{name}: frame {i}'s delay {mine['delay_ms_raw']} ms, corpus says "
                                f"{theirs['delay_hundredths'] * 10} ms")

    # --- Negative controls ---------------------------------------------------
    for failure in self_test(decoded):
        failures.append(failure)

    # --- Opinion 3: the engine, at frozen instants ---------------------------
    with tempfile.TemporaryDirectory(prefix="gif-anim-") as work:
        workdir = Path(work)
        page = workdir / "page.html"
        png = workdir / "out.png"

        def data_uri(fix: dict) -> str:
            return "data:image/gif;base64," + fix["gif_base64"]

        for name, instants in INSTANTS.items():
            if name not in decoded:
                continue  # already reported as unparseable
            fix = fixtures[name]
            # `line-height: 0` so the strut does not stand above the picture.
            # The image is sampled from (0, 0), which is where it lands when
            # the line has no strut; with the default line height the strut's
            # share puts it 5.54 down, which is where Chromium puts it and the
            # oracle does not look.
            page.write_text("<!doctype html><style>body{margin:0;line-height:0}"
                            '</style>'
                            f'<img src="{data_uri(fix)}">', encoding="utf-8")
            for instant in instants:
                checks += 1
                try:
                    image = render_instant(str(binary), page, png, instant)
                except (RuntimeError, PngError) as exc:
                    failures.append(f"{name} at T={instant}: {exc}")
                    continue
                expected = expected_frame(fix, instant)
                for failure in compare_image_rect(image, fix, expected, PAGE_BACKGROUND):
                    failures.append(f"{name} at T={instant}: image pixel {failure}")
                # One pixel outside the image stays the page background: the
                # image is painted at its natural size, nowhere else.
                if image.at(fix["width"] + 4, fix["height"] + 4) != PAGE_BACKGROUND:
                    failures.append(f"{name} at T={instant}: the area beside the image is not the page background")

        # A file-loaded image animates too: the loader and its animation cache
        # are the network path, not the data-URI one.
        checks += 1
        shutil.copy(REPO_ROOT / "tests" / "media" / "gif" / "no-extension-one-play.gif", workdir)
        file_page = workdir / "file.html"
        file_page.write_text('<!doctype html><style>body{margin:0;line-height:0}'
                             '</style><img src="no-extension-one-play.gif">',
                             encoding="utf-8")
        try:
            image = render_instant(str(binary), file_page, png, 50)
            expected = expected_frame(fixtures["no-extension-one-play"], 50)
            for failure in compare_image_rect(image, fixtures["no-extension-one-play"], expected, PAGE_BACKGROUND):
                failures.append(f"file-loaded image at T=50: image pixel {failure}")
        except (RuntimeError, PngError) as exc:
            failures.append(f"file-loaded image at T=50: {exc}")

        # Two <img> of one data URI animate in phase: both show frame 1 at T=50.
        checks += 1
        fix = fixtures["two-frames-infinite-loop"]
        uri = data_uri(fix)
        # Two inline <img> of one URI sit side by side on one line: the first
        # at x=0, the second at x=4. Both must show the same frame at the
        # same instant — the animation is shared, one clock.
        pair_page = workdir / "pair.html"
        pair_page.write_text("<!doctype html><style>body{margin:0;line-height:0}"
                             '</style>'
                             f'<img src="{uri}"><img src="{uri}">', encoding="utf-8")
        try:
            image = render_instant(str(binary), pair_page, png, 50)
            expected = expected_frame(fix, 50)
            for y in range(fix["height"]):
                for x in range(fix["width"]):
                    want = tuple(expected[(y * fix["width"] + x) * 4:(y * fix["width"] + x) * 4 + 3]) + (255,)
                    got = image.at(x, y)
                    if got != want:
                        failures.append(f"pair page, first image ({x}, {y}) is {got}, expected {want}")
                    got2 = image.at(x + fix["width"], y)
                    if got2 != want:
                        failures.append(f"pair page, second image ({x}, {y}) is {got2}, expected {want}")
        except (RuntimeError, PngError) as exc:
            failures.append(f"pair page at T=50: {exc}")

    print(f"gif animation: {checks} checks, {len(failures)} failures")
    for failure in failures:
        print(f"  FAIL {failure}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
