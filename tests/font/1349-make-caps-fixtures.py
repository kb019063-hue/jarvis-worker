#!/usr/bin/env python3
"""Independent fontTools 4.69.1 `smcp`/`c2sc`/`pcap`/`c2pc`/`unic`/`titl` fixtures.

PYTHONPATH=build/1349-python-deps python3 tests/font/1349-make-caps-fixtures.py

Ahem's glyphs are all one square of one em, so a substitution into a glyph that
copies one of them is invisible in a width: the run measures the same however it
was shaped. The fixture therefore *adds* a glyph per substituted character, a
copy of the character's own outline with an advance of its own, and asks
`feaLib` for the six CSS Fonts 4 §6.2 features:

    smcp  a b f i -> 600/1000 em      small-caps
    c2sc  A B     -> 620/1000 em      all-small-caps also turns capitals over
    pcap  c d     -> 520/1000 em      petite-caps
    c2pc  C D     -> 540/1000 em      all-petite-caps also turns capitals over
    unic  e E     -> 560/1000 em      unicase
    titl  F       -> 580/1000 em      titling-caps

So `abc` at 20px measures 60 px shaped normally, 44 px under `small-caps`
(600 + 600 + 1000) and 56 px when the `c2sc` half is off: which half answered is
a number, not an inspection. HarfBuzz reads the same bytes with the same
feature asked, independently of this engine, and the shaping differential in
`tools/shaping/` compares the two glyph arrays.

Ahem's public-domain/CC0 notice is recorded in tests/font/README.md.
"""
import hashlib
import json
from pathlib import Path

from fontTools import version
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
import copy

from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
source = ROOT / "tests/wpt/fonts/Ahem.ttf"
assert source.exists(), source

# (feature tag, character, glyph it is substituted into, advance in font units)
FEATURES = [
    ("smcp", "a", "a.smcp", 600),
    ("smcp", "b", "b.smcp", 600),
    ("smcp", "f", "f.smcp", 600),
    ("smcp", "i", "i.smcp", 600),
    ("c2sc", "A", "A.c2sc", 620),
    ("c2sc", "B", "B.c2sc", 620),
    ("pcap", "c", "c.pcap", 520),
    ("pcap", "d", "d.pcap", 520),
    ("c2pc", "C", "C.c2pc", 540),
    ("c2pc", "D", "D.c2pc", 540),
    ("unic", "e", "e.unic", 560),
    ("unic", "E", "E.unic", 560),
    ("titl", "F", "F.titl", 580),
]


def build(path, manifest):
    font = TTFont(source, recalcTimestamp=False)
    upem = font["head"].unitsPerEm
    assert upem == 1000, upem
    cmap = font.getBestCmap()
    glyf = font["glyf"]
    for tag, char, name, advance in FEATURES:
        base = cmap[ord(char)]
        if name not in glyf:
            # Ahem's square, under a name of its own: the substituted glyph keeps
            # the ink of the character it stands for, so a page painted under
            # `small-caps` still paints a rectangle per glyph -- with this
            # glyph's advance, which is what a width can see.
            # `glyf.__setitem__` appends the name to the table's own glyph order.
            glyf[name] = copy.deepcopy(glyf[base])
        font["hmtx"].metrics[name] = (advance, 0)
    font.setGlyphOrder(list(glyf.glyphOrder))

    fea = ["languagesystem DFLT dflt;", "languagesystem latn dflt;"]
    for tag in ("smcp", "c2sc", "pcap", "c2pc", "unic", "titl"):
        pairs = [(char, name) for t, char, name, _ in FEATURES if t == tag]
        fea.append("feature %s {" % tag)
        for char, name in pairs:
            fea.append("    sub %s by %s;" % (char, name))
        fea.append("} %s;" % tag)
    addOpenTypeFeaturesFromString(font, "\n".join(fea) + "\n")

    for record in font["name"].names:
        if record.nameID in (1, 4, 6, 16):
            record.string = "Caps1349".encode(record.getEncoding())
        elif record.nameID in (2, 17):
            record.string = "Regular".encode(record.getEncoding())
    font.save(path, reorderTables=False)

    check = TTFont(path, recalcTimestamp=False, checkChecksums=2)
    assert check["name"].getDebugName(16) == "Caps1349"
    assert "GSUB" in check, "no GSUB written"
    feature_tags = set()
    for record in check["GSUB"].table.FeatureList.FeatureRecord:
        feature_tags.add(record.FeatureTag)
    for tag, _, _, _ in FEATURES:
        assert tag in feature_tags, (tag, sorted(feature_tags))
    for tag, char, name, advance in FEATURES:
        assert check["hmtx"].metrics[name][0] == advance, (name, check["hmtx"].metrics[name])
    manifest["fonts"][path.name] = {
        "family": check["name"].getDebugName(16),
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "bytes": path.stat().st_size,
        "units_per_em": upem,
        "features": sorted(feature_tags),
        "substitutions": {char: {"glyph": name, "advance": advance} for _, char, name, advance in FEATURES},
        "glyphs": len(check.getGlyphOrder()),
    }


def main():
    manifest = {
        "fonttools": version,
        "source": "tests/wpt/fonts/Ahem.ttf",
        "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
        "fonts": {},
    }
    build(Path(__file__).with_name("1349-caps.ttf"), manifest)
    out = Path(__file__).with_name("1349-caps-manifest.json")
    out.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
    print(json.dumps(manifest, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
