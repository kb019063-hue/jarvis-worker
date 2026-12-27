#!/usr/bin/env python3
"""Build the Phase 1350 fixture fonts in `tests/font/`:

- `1350-locl.ttf` — the language-system selection fixture.
- `1350-nodflt.ttf` — the absent-`defaultLangSys` fixture: GSUB has only a
  `SRB ` record, so `sr` gets `locl` and every other language gets NO
  features (the standard's and HarfBuzz's answer; the builders used to
  promote the first named record to everyone's default).

`1350-locl.ttf` is minimal by design:

- `cmap`: U+0431..U+0435 (Russian бгдпе — the run every case shapes).
- GSUB `locl` under `cyrl`/`SRB ` only: `be -> belocl`.
- GSUB `ccmp` under `cyrl`/`dflt` only: `de -> delocl`, and GPOS `kern`
  under `cyrl`/`dflt` only: `pe te -100`. The `SRB ` record has neither.

That split asks the open question the fixture was built to settle: does a
matched language system REPLACE the default's features (`sr` shapes plain
`de`, unkerned) or MERGE with them (`sr` shapes `delocl`, kerned)?  The
HarfBuzz differential on this font is the answer; both engines are
required to agree.

Advances are distinct per glyph (500/600/600/600/700, `belocl` 900,
`delocl` 800) so a measured width says which form was shaped without
reading glyph ids — and the `sr` and `und` run totals differ (3300 vs
3100 at upem 1000).

Regenerate with:  build/shaping-venv/bin/python tools/shaping/make_locl_fixture.py
"""
import sys
from pathlib import Path

from fontTools.feaLib.builder import addOpenTypeFeatures
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

OUT = Path(__file__).resolve().parent.parent.parent / "tests" / "font" / "1350-locl.ttf"

GLYPHS = [".notdef", "be", "ge", "de", "pe", "te", "belocl", "delocl"]
ADVANCES = {".notdef": 500, "be": 500, "ge": 600, "de": 600, "pe": 600, "te": 700,
            "belocl": 900, "delocl": 800}
CMAP = {0x0431: "be", 0x0433: "ge", 0x0434: "de", 0x043F: "pe", 0x0442: "te"}

FEA = """
languagesystem cyrl dflt;
languagesystem cyrl SRB;

# The Serbian local form of `be`, under SRB only.
feature locl {
    script cyrl;
    language SRB;
    sub be by belocl;
} locl;

# A default-only GSUB substitution: SRB's record lacks it, so `sr` either
# keeps or loses it depending on replace-vs-merge semantics.
feature ccmp {
    script cyrl;
    language dflt;
    sub de by delocl;
} ccmp;

# Kerning under the default language system only, on a pair no substitution
# touches — `sr` either keeps or loses the kern the same way.
feature kern {
    script cyrl;
    language dflt;
    pos pe te -100;
} kern;
"""


FEA_NODFLT = """
languagesystem cyrl SRB;

# The only feature in the font, under the only language record: a script
# with no `defaultLangSys` means NO features for every other language.
feature locl {
    script cyrl;
    language SRB;
    sub be by belocl;
} locl;
"""


def build(path: Path, fea: str, family: str) -> None:
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(GLYPHS)
    fb.setupCharacterMap(CMAP)
    pen = TTGlyphPen(None)
    empty = {g: pen.glyph() for g in GLYPHS}
    fb.setupGlyf(empty)
    fb.setupHorizontalMetrics({g: (ADVANCES[g], 0) for g in GLYPHS})
    fb.setupHorizontalHeader(ascent=800, descent=-200)
    fb.setupNameTable({"familyName": family, "styleName": "Regular"})
    fb.setupOS2()
    fb.setupPost()
    # Fixed timestamps: regeneration is byte-for-byte reproducible.
    fb.font.recalcTimestamp = False
    fb.font["head"].created = 3800000000
    fb.font["head"].modified = 3800000000
    import tempfile
    with tempfile.NamedTemporaryFile("w", suffix=".fea", delete=False) as f:
        f.write(fea)
        fea_path = f.name
    try:
        addOpenTypeFeatures(fb.font, fea_path)
    finally:
        Path(fea_path).unlink(missing_ok=True)
    path.parent.mkdir(parents=True, exist_ok=True)
    fb.save(path)
    print(f"wrote {path} ({path.stat().st_size} bytes)")


def main() -> int:
    build(OUT, FEA, "LoclFixture1350")
    build(OUT.with_name("1350-nodflt.ttf"), FEA_NODFLT, "NoDfltFixture1350")
    return 0


if __name__ == "__main__":
    sys.exit(main())
