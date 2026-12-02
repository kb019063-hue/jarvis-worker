#!/usr/bin/env python3
"""Generates tests/media/gif/ — the animated-GIF corpus and its reference pixels.

Phase 653. Every fixture is a 4x2 canvas on a four-colour palette (red, green,
blue, white — indices 0..3) built by `gif_writer.py`, a pure-Python GIF89a
writer: no image library is available in this sandbox, and the corpus must not
depend on one anyway. The composited pixels a viewer must show for each frame
are derived here by a small compositor that follows the GIF stream's own rules
(paint the frame's rectangle, snapshot the canvas, then apply the frame's
disposal) — so the references are arithmetic on declared rectangles, not
hand-written pixel tables.

`verify_gif_animation.py` parses the .gif bytes back with its own independent
LZW decoder and must agree with these references before it compares the engine.

Run from the repository root:

    python3 tools/conformance/make_gif_corpus.py

The output is committed; this only needs to run again when a fixture is added
or changed.
"""

from __future__ import annotations

import base64
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gif_writer import GifBuilder

REPO_ROOT = Path(__file__).resolve().parents[2]
OUT_DIR = REPO_ROOT / "tests" / "media" / "gif"

RED, GREEN, BLUE, WHITE = 0, 1, 2, 3
PALETTE = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 255)]
TRANSPARENT = (0, 0, 0, 0)

# Disposal methods, as the stream stores them.
DISPOSAL_UNSPECIFIED = 0
DISPOSAL_DO_NOT_DISPOSE = 1
DISPOSAL_RESTORE_TO_BACKGROUND = 2


def composite(width: int, height: int, draws: list[dict]) -> list[dict]:
    """What a correct viewer shows after each frame of `draws`.

    Each draw paints its rectangle over the canvas, the composited canvas is
    snapshotted as the frame's answer, and then the frame's disposal applies
    (background clears the rectangle; do-not-dispose and unspecified leave the
    canvas; restore-to-previous is not exercised by this corpus).
    """
    canvas = [TRANSPARENT] * (width * height)
    out: list[dict] = []
    for draw in draws:
        left, top, fw, fh = draw["left"], draw["top"], draw["width"], draw["height"]
        for y in range(top, min(top + fh, height)):
            for x in range(left, min(left + fw, width)):
                r, g, b = PALETTE[draw["indices"][(y - top) * fw + (x - left)]]
                canvas[y * width + x] = (r, g, b, 255)
        snapshot = bytearray()
        for r, g, b, a in canvas:
            snapshot += bytes([r, g, b, a])
        out.append({
            "delay_hundredths": draw["delay_hundredths"],
            "disposal": draw["disposal"],
            "left": left,
            "top": top,
            "width": fw,
            "height": fh,
            "composited_rgba_base64": base64.b64encode(bytes(snapshot)).decode("ascii"),
        })
        if draw["disposal"] == DISPOSAL_RESTORE_TO_BACKGROUND:
            for y in range(top, min(top + fh, height)):
                for x in range(left, min(left + fw, width)):
                    canvas[y * width + x] = TRANSPARENT
    return out


def build_fixtures() -> list[dict]:
    full = {"left": 0, "top": 0, "width": 4, "height": 2}
    out: list[dict] = []

    def add(name: str, note: str, loop_count: int | None, draws: list[dict]) -> None:
        builder = GifBuilder(4, 2, PALETTE)
        if loop_count is not None:
            builder.netscape_loop(loop_count)
        for draw in draws:
            builder.frame(draw["indices"], draw["delay_hundredths"],
                          disposal=draw["disposal"], left=draw["left"],
                          top=draw["top"], width=draw["width"], height=draw["height"])
        out.append({
            "name": name,
            "note": note,
            "width": builder.width,
            "height": builder.height,
            "loop_count": loop_count,
            "has_loop_extension": loop_count is not None,
            "frames": composite(builder.width, builder.height, draws),
            "gif_base64": base64.b64encode(builder.finish()).decode("ascii"),
        })

    add("two-frames-infinite-loop", "NETSCAPE loop 0: the common looping banner, wraps forever", 0, [
        {**full, "indices": [RED] * 8, "delay_hundredths": 5, "disposal": DISPOSAL_DO_NOT_DISPOSE},
        {**full, "indices": [GREEN] * 8, "delay_hundredths": 5, "disposal": DISPOSAL_DO_NOT_DISPOSE},
    ])
    add("finite-loop-one-repeat", "NETSCAPE loop 1: plays twice, then holds the last frame", 1, [
        {**full, "indices": [RED] * 8, "delay_hundredths": 10, "disposal": DISPOSAL_DO_NOT_DISPOSE},
        {**full, "indices": [GREEN] * 8, "delay_hundredths": 10, "disposal": DISPOSAL_DO_NOT_DISPOSE},
    ])
    add("no-extension-one-play", "no NETSCAPE extension: plays once, holds the last frame", None, [
        {**full, "indices": [RED] * 8, "delay_hundredths": 5, "disposal": DISPOSAL_DO_NOT_DISPOSE},
        {**full, "indices": [BLUE] * 8, "delay_hundredths": 5, "disposal": DISPOSAL_DO_NOT_DISPOSE},
    ])
    add("fast-delay-normalized", "10 ms frames: every browser plays these at the normalized 100 ms", 0, [
        {**full, "indices": [RED] * 8, "delay_hundredths": 1, "disposal": DISPOSAL_DO_NOT_DISPOSE},
        {**full, "indices": [GREEN] * 8, "delay_hundredths": 1, "disposal": DISPOSAL_DO_NOT_DISPOSE},
    ])
    add("partial-frames-do-not-dispose", "a smaller frame composites over what frame one left", 0, [
        {**full, "indices": [RED] * 8, "delay_hundredths": 5, "disposal": DISPOSAL_DO_NOT_DISPOSE},
        {"indices": [GREEN] * 4, "delay_hundredths": 5, "disposal": DISPOSAL_DO_NOT_DISPOSE,
         "left": 1, "top": 0, "width": 2, "height": 2},
    ])
    add("restore-to-background", "disposal 2 clears frame one's rect: the page background shows through", 0, [
        {**full, "indices": [RED] * 8, "delay_hundredths": 5, "disposal": DISPOSAL_RESTORE_TO_BACKGROUND},
        {"indices": [GREEN] * 4, "delay_hundredths": 5, "disposal": DISPOSAL_UNSPECIFIED,
         "left": 0, "top": 0, "width": 2, "height": 2},
    ])
    return out


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    fixtures = build_fixtures()
    corpus = {
        "_note": (
            "Animated-GIF fixtures built by tools/conformance/make_gif_corpus.py "
            "(pure-Python GIF89a writer, phase 653). gif_base64 is the file bytes; "
            "each frame's composited_rgba_base64 is the full-canvas RGBA8 a viewer "
            "must show after compositing that frame (and before its disposal). "
            "loop_count null means no NETSCAPE extension (one play); 0 means loop "
            "forever; N means N more plays after the first. Delays are in "
            "hundredths of a second, as stored. verify_gif_animation.py re-decodes "
            "every file with its own LZW decoder and must agree with these "
            "references before it compares the engine."
        ),
        "fixtures": fixtures,
    }
    corpus_path = OUT_DIR / "corpus.json"
    corpus_path.write_text(json.dumps(corpus, indent=2) + "\n", encoding="utf-8")
    for fix in fixtures:
        (OUT_DIR / f"{fix['name']}.gif").write_bytes(base64.b64decode(fix["gif_base64"]))
    print(f"wrote {corpus_path} and {len(fixtures)} GIF files")


if __name__ == "__main__":
    main()
