#!/usr/bin/env python3
"""Phase 1640 fixtures for Type 2 endchar/seac composition.

Run with fontTools installed (the other font fixture generators use the same
oracle):

    python3 tests/font/1640-make-seac-fixtures.py

The fonts are written by fontTools, then read back by fontTools. The valid
fixtures therefore have an independent charstring oracle, rather than an
oracle based on Litebird's parser. The seac programs deliberately use
StandardEncoding codes 101 (e) and 194 (acute), or 65/66 (A/B); those are
character codes, not glyph IDs. The negative fixture is read but not drawn by
fontTools, because its purpose is to exercise malformed and recursive input.
"""
import json
from pathlib import Path

from fontTools.cffLib import (
    cffISOAdobeStrings,
    cffStandardStrings,
)
from fontTools.fontBuilder import FontBuilder
from fontTools.misc.psCharStrings import T2CharString
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tests/font"


def empty():
    return T2CharString(program=["endchar"])


def rectangle(box):
    """A straight-line rectangle as an independent Type 2 charstring."""
    x0, y0, x1, y1 = box
    pen = T2CharStringPen(width=None, glyphSet=None, roundTolerance=0)
    pen.moveTo((x0, y0))
    pen.lineTo((x1, y0))
    pen.lineTo((x1, y1))
    pen.lineTo((x0, y1))
    pen.closePath()
    return pen.getCharString()


def seac(adx, ady, base_code, accent_code, width=None):
    """The Type 2 endchar seac form, optionally with its leading width."""
    program = [] if width is None else [width]
    program += [adx, ady, base_code, accent_code, "endchar"]
    return T2CharString(program=program)


def write_font(filename, order, programs, cmap, expected_charset):
    """Write one OTTO face and assert the charset fontTools actually chose."""
    path = OUT / filename
    fb = FontBuilder(1000, isTTF=False)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    fb.setupHorizontalMetrics({name: (600, 0) for name in order})
    fb.setupHorizontalHeader(ascent=800, descent=-200)
    fb.setupNameTable({"familyName": "Seac1640", "styleName": "Regular"})
    fb.setupOS2()
    fb.setupPost()
    fb.setupCFF(
        "Seac1640",
        {"FontMatrix": [0.001, 0.0, 0.0, 0.001, 0.0, 0.0]},
        {name: programs.get(name, empty()) for name in order},
        {"defaultWidthX": 600, "nominalWidthX": 0},
    )
    # The negative fixture intentionally contains programs fontTools should
    # not be asked to draw. Valid fixtures are graded by BoundsPen below.
    fb.font.recalcBBoxes = False
    fb.font["head"].created = 0
    fb.font["head"].modified = 0
    fb.save(path)

    check = TTFont(path)
    assert check.getGlyphOrder() == order
    top = check["CFF "].cff[check["CFF "].cff.fontNames[0]]
    charset_offset = top.rawDict["charset"]
    if expected_charset == "predefined":
        assert charset_offset == 0, (filename, charset_offset)
    elif expected_charset is not None:
        actual = check.reader["CFF "][charset_offset]
        assert actual == expected_charset, (filename, actual, expected_charset)
    # Keep a direct witness that the operands are codes, not glyph IDs. In
    # the format-0 face e is gid 1, while its seac operand is code 101.
    if filename == "1640-seac-format0.otf":
        composed = top.CharStrings["eacute"]
        composed.decompile()
        assert composed.program[:-1] == [25, 50, 101, 194], composed.program
        assert order.index("e") == 1
    return check


def bounds_oracle(font, names):
    glyph_set = font.getGlyphSet()
    result = {}
    for name in names:
        pen = BoundsPen(glyph_set)
        glyph_set[name].draw(pen)
        if pen.bounds is None:
            result[name] = {"xMin": None, "yMin": None, "xMax": None, "yMax": None}
        else:
            x0, y0, x1, y1 = pen.bounds
            result[name] = {"xMin": x0, "yMin": y0, "xMax": x1, "yMax": y1}
    return result


def close_bounds(got, want):
    return all(abs(a - b) < 0.001 for a, b in zip(got, want))


def main():
    oracle = {}

    # Format 0: custom SIDs, including custom names for the two composed
    # glyphs. The four-operand and width-plus-seac forms must draw identically.
    order0 = [".notdef", "e", "acute", "eacute", "eacuteWidth"]
    programs0 = {
        "e": rectangle((50, 0, 450, 700)),
        "acute": rectangle((100, 750, 300, 850)),
        "eacute": seac(25, 50, 101, 194),
        "eacuteWidth": seac(25, 50, 101, 194, width=600),
    }
    font0 = write_font(
        "1640-seac-format0.otf",
        order0,
        programs0,
        {0x65: "e", 0xB4: "acute", 0xE9: "eacute", 0xEA: "eacuteWidth"},
        0,
    )
    oracle["format0"] = {
        "charset": 0,
        "glyphs": bounds_oracle(font0, ["e", "acute", "eacute", "eacuteWidth"]),
    }
    got = oracle["format0"]["glyphs"]
    assert close_bounds([got["eacute"][k] for k in ("xMin", "yMin", "xMax", "yMax")],
                        [50, 0, 450, 900])
    assert got["eacute"] == got["eacuteWidth"]

    # Format 1: A through D are consecutive SIDs, so fontTools chooses a
    # range charset. AB composes A (code 65) and B (code 66).
    order1 = [".notdef", "A", "B", "C", "D", "AB"]
    programs1 = {
        "A": rectangle((0, 0, 400, 600)),
        "B": rectangle((500, 700, 700, 900)),
        "AB": seac(25, 50, 65, 66),
    }
    font1 = write_font(
        "1640-seac-format1.otf", order1, programs1,
        {0x41: "A", 0x42: "B", 0xC0: "AB"}, 1,
    )
    oracle["format1"] = {
        "charset": 1,
        "glyphs": bounds_oracle(font1, ["A", "B", "AB"]),
    }
    got = oracle["format1"]["glyphs"]
    assert close_bounds([got["AB"][k] for k in ("xMin", "yMin", "xMax", "yMax")],
                        [0, 0, 725, 950])

    # Format 2: a 260-glyph consecutive SID range forces the 16-bit nLeft
    # form. A and B still provide the same independent A+B oracle geometry.
    order2 = [".notdef"] + cffStandardStrings[1:261] + ["AB"]
    programs2 = {
        "A": rectangle((0, 0, 400, 600)),
        "B": rectangle((500, 700, 700, 900)),
        "AB": seac(25, 50, 65, 66),
    }
    font2 = write_font(
        "1640-seac-format2.otf", order2, programs2,
        {0x41: "A", 0x42: "B", 0xC0: "AB"}, 2,
    )
    oracle["format2"] = {
        "charset": 2,
        "glyphs": bounds_oracle(font2, ["A", "B", "AB"]),
    }
    got = oracle["format2"]["glyphs"]
    assert close_bounds([got["AB"][k] for k in ("xMin", "yMin", "xMax", "yMax")],
                        [0, 0, 725, 950])

    # Predefined ISOAdobe charset (operator value 0): eacute is glyph 207,
    # while e and acute retain their standard positions. No custom charset
    # bytes are involved, so this exercises the default lookup path too.
    order_iso = cffISOAdobeStrings[:208]
    assert order_iso[-1] == "eacute"
    programs_iso = {
        "e": rectangle((50, 0, 450, 700)),
        "acute": rectangle((100, 750, 300, 850)),
        "eacute": seac(25, 50, 101, 194),
    }
    font_iso = write_font(
        "1640-seac-isoadobe.otf", order_iso, programs_iso,
        {0x65: "e", 0xB4: "acute", 0xE9: "eacute"}, "predefined",
    )
    oracle["isoadobe"] = {
        "charset": "predefined",
        "glyphs": bounds_oracle(font_iso, ["e", "acute", "eacute"]),
    }
    got = oracle["isoadobe"]["glyphs"]
    assert close_bounds([got["eacute"][k] for k in ("xMin", "yMin", "xMax", "yMax")],
                        [50, 0, 450, 900])

    # Negative controls. A is a valid B+C seac; AB refers to A, which is
    # itself a seac, and must not be expanded recursively. e refers to itself.
    # The remaining negative glyphs have a missing name, a fractional code,
    # or an out-of-range code. StandardEncoding's unassigned slots instead
    # name .notdef (SID 0), including code 255; a visible .notdef makes that
    # distinction observable in the independent oracle.
    order_neg = [".notdef", "A", "B", "C", "e", "acute", "AB", "missing",
                 "badcode", "rangecode", "notdef1", "notdef255"]
    programs_neg = {
        ".notdef": rectangle((10, 20, 30, 40)),
        "A": seac(10, 20, 66, 67),
        "B": rectangle((0, 0, 100, 100)),
        "C": rectangle((200, 200, 300, 300)),
        "e": seac(0, 0, 101, 194),
        "acute": rectangle((100, 750, 300, 850)),
        "AB": seac(10, 20, 65, 66),
        "missing": seac(0, 0, 90, 194),       # Z is not in this font
        "badcode": seac(0, 0, 65.5, 194),
        "rangecode": seac(0, 0, 300, 194),
        "notdef1": seac(5, 6, 1, 194),
        "notdef255": seac(5, 6, 255, 194),
    }
    font_neg = write_font(
        "1640-seac-negative.otf", order_neg, programs_neg,
        {0xE000 + i: name for i, name in enumerate(
            ["A", "AB", "e", "missing", "badcode", "rangecode",
             "notdef1", "notdef255"])},
        None,
    )
    oracle["negative"] = {
        "charset": "custom",
        "glyphs": bounds_oracle(
            font_neg, [".notdef", "acute", "notdef1", "notdef255"]),
    }
    got = oracle["negative"]["glyphs"]
    for name in ("notdef1", "notdef255"):
        assert close_bounds([got[name][k] for k in ("xMin", "yMin", "xMax", "yMax")],
                            [10, 20, 305, 856])
    assert got["notdef1"] == got["notdef255"]

    (OUT / "1640-seac-oracle.json").write_text(
        json.dumps(oracle, indent=1, sort_keys=True) + "\n"
    )
    for key, value in oracle.items():
        print(key, "charset", value["charset"],
              "seac bounds", value["glyphs"].get("eacute", value["glyphs"].get("AB")))
    print("1640-seac-oracle.json written; fontTools read all valid seac outlines")


if __name__ == "__main__":
    main()
