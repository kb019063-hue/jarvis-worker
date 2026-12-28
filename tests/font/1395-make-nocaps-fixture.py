#!/usr/bin/env python3
"""A face with no caps features at all, and advances that tell the glyphs apart.

    build/fontenv/bin/python tests/font/1395-make-nocaps-fixture.py

Phase 1395 draws the small capitals a browser synthesises for a face that has
no `smcp`/`c2sc`/`pcap`/`c2pc`/`unic`/`titl`. Ahem's glyphs are all one square
of one em and every advance is 1000, so a synthesised capital is invisible in a
width: the run measures the same whether the lowercase glyph was drawn at 7/10
of the size or its uppercase twin was. The fixture therefore gives every glyph
an advance of its own, and keeps Ahem's ink (a square, so a painted glyph can be
seen at the size it was drawn at):

    a 400   A 1000     b 300   B 800      f 500   F 900
    c 350   C 850      d 320   D 820      space 500
    1 600   2 620      - 250

so at 20px `abf` is 24px and `ABF` is 54px; under `small-caps` Chromium draws
`A`/`B`/`F` at 14px -- `round(0.7 * 20)` -- and the run is 14 + 11.2 + 12.6 =
37.8px, while the same three letters without the declaration are 24px. Which
glyph a synthesised capital used is a number, not an inspection.

There is no `GSUB` in this face at all: that is the point of it.

Ahem's public-domain/CC0 notice is recorded in tests/font/README.md.
"""
import hashlib
import json
from pathlib import Path

from fontTools import version
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
source = ROOT / "tests/wpt/fonts/Ahem.ttf"
assert source.exists(), source

FAMILY = "NoCaps1395"

# Every advance the suite reads. 1000 em units is one em; at 20px a 400-unit
# glyph is 8px.
ADVANCES = {
    "a": 400, "b": 300, "f": 500, "c": 350, "d": 320,
    "A": 1000, "B": 800, "F": 900, "C": 850, "D": 820,
    "1": 600, "2": 620, "-": 250, " ": 500,
}


def build(path, manifest):
    font = TTFont(source, recalcTimestamp=False)
    upem = font["head"].unitsPerEm
    assert upem == 1000, upem
    assert "GSUB" not in font, "the source grew a GSUB table"
    cmap = font.getBestCmap()
    for char, advance in ADVANCES.items():
        glyph = cmap[ord(char)]
        font["hmtx"].metrics[glyph] = (advance, 0)
    for record in font["name"].names:
        if record.nameID in (1, 4, 6, 16):
            record.string = FAMILY.encode(record.getEncoding())
        elif record.nameID in (2, 17):
            record.string = "Regular".encode(record.getEncoding())
    font.save(path, reorderTables=False)

    check = TTFont(path, recalcTimestamp=False, checkChecksums=2)
    assert check["name"].getDebugName(16) == FAMILY
    assert "GSUB" not in check, "a GSUB would make the face able to draw them"
    for char, advance in ADVANCES.items():
        glyph = check.getBestCmap()[ord(char)]
        assert check["hmtx"].metrics[glyph][0] == advance, (char, glyph)
    manifest["fonts"][path.name] = {
        "family": FAMILY,
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "bytes": path.stat().st_size,
        "units_per_em": upem,
        "gsub": False,
        "advances": {char: {"glyph": check.getBestCmap()[ord(char)], "advance": adv}
                     for char, adv in ADVANCES.items()},
        "glyphs": len(check.getGlyphOrder()),
    }


def main():
    manifest = {
        "fonttools": version,
        "source": "tests/wpt/fonts/Ahem.ttf",
        "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
        "fonts": {},
    }
    build(Path(__file__).with_name("1395-nocaps.ttf"), manifest)
    out = Path(__file__).with_name("1395-nocaps-manifest.json")
    out.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
    print(json.dumps(manifest, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
