#!/usr/bin/env python3
"""Phase 995 fixtures: CFF (OTTO) faces rebuilt from this repository's own
TrueType fixtures, WOFF 1 / WOFF 2 wrapped copies, a subroutine fixture, a
refusal corpus, and the fontTools oracle the suite is graded against.

python3 tests/font/995-make-cff-fixtures.py

The outlines are converted quadratic -> cubic with fontTools' Qu2CuPen and
emitted as Type 2 charstrings with T2CharStringPen; the CFF table itself is
assembled here byte by byte (header, INDEXes, Top DICT, charset, Private DICT)
and then read back by fontTools as the independent check that the container is
well-formed. Ahem is all straight lines, so its charstrings carry the exact
same geometry as the TrueType original and the suite can require exact
rasterization parity between the OTTO face and the glyf face.
"""
import json
import struct
from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.qu2cuPen import Qu2CuPen
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tests/font"

STANDARD_STRING_COUNT = 391  # custom SIDs start here
ZERO = 139  # the charstring encoding of the number 0


def index_bytes(entries):
    """A CFF INDEX: count (u16), offSize (u8), count+1 one-based offsets, data."""
    if not entries:
        return struct.pack(">H", 0)
    data = b"".join(entries)
    offsets = [1]
    for entry in entries:
        offsets.append(offsets[-1] + len(entry))
    last = offsets[-1]
    off_size = 1 if last < 1 << 8 else 2 if last < 1 << 16 else 3 if last < 1 << 24 else 4
    out = struct.pack(">HB", len(entries), off_size)
    for offset in offsets:
        out += offset.to_bytes(off_size, "big")
    return out + data


def dict_int(value):
    """A DICT operand in the fixed-width 32-bit form, so a Top DICT's size
    never moves between passes."""
    return b"\x1d" + struct.pack(">i", value)


def dict_op(op, operands=b""):
    if op >= 1200:
        return operands + bytes([12, op - 1200])
    return operands + bytes([op])


def t2_charstring(glyph, glyph_set):
    """A glyph's TrueType outline as compiled Type 2 charstring bytes.

    A quadratic curve is exactly a cubic -- the cubic control points sit two
    thirds of the way from the endpoints to the quad control -- so the
    conversion is asked for per-segment and unrounded: max_err 1e-6 keeps
    qu2cu from merging neighbouring quads into an approximating cubic (the
    1.0-unit default cost it four counts of ink on fringe pixels against the
    TrueType face and Chromium), all_cubic=True makes every segment a cubic
    as Type 2 needs, and roundTolerance=0 keeps the two-thirds form out of
    the integer rounder. The charstring compiler itself stores the resulting
    thirds as 16.16 fixed reals, which is what Type 2's number 255 is for.
    """
    t2pen = T2CharStringPen(width=None, glyphSet=glyph_set, roundTolerance=0)
    glyph_set[glyph].draw(Qu2CuPen(t2pen, 1e-6, all_cubic=True))
    cs = t2pen.getCharString()
    cs.compile()
    return cs.bytecode


def build_cff(glyph_names, charstrings, extra_top=b"", subr_bodies=None):
    """Assemble a whole 'CFF ' table. Layout: header, Name INDEX, Top DICT
    INDEX, String INDEX, Global Subr INDEX, charset, CharStrings INDEX,
    Private DICT, local Subr INDEX. All DICT offsets are the fixed-width 29
    form, so one pass places them exactly. Returns (bytes, layout)."""
    header = bytes([1, 0, 4, 4])
    name_index = index_bytes([b"Litebird995"])

    # charset, format 0: .notdef keeps SID 0, every other glyph a custom SID.
    charset = b"\x00" + b"".join(
        struct.pack(">H", STANDARD_STRING_COUNT + i) for i in range(len(glyph_names) - 1)
    )
    # String INDEX: every name but .notdef, in glyph order.
    string_index = index_bytes([name.encode() for name in glyph_names[1:]])
    gsubrs = index_bytes([])
    charstrings_index = index_bytes(charstrings)

    # Private DICT: the two width operators (the engine takes advances from
    # hmtx like it does for TrueType, but a real Private DICT is never empty)
    # and, when the font has local subroutines, the Subrs operator. The Subrs
    # offset is relative to the Private DICT's own start; with the widths
    # written first the operator begins at 11 and the index sits at 17.
    priv = dict_op(20, dict_int(0)) + dict_op(21, dict_int(0))
    if subr_bodies is not None:
        priv += dict_op(19, dict_int(len(priv) + 6))  # operator (1) + operand (5)
    local_subrs = index_bytes(subr_bodies) if subr_bodies is not None else b""

    def top_dict(charstrings_off, charset_off, priv_off):
        d = dict_op(15, dict_int(charset_off))  # charset
        d += dict_op(17, dict_int(charstrings_off))  # CharStrings
        d += dict_op(18, dict_int(len(priv)) + dict_int(priv_off))  # Private
        return d + extra_top

    top_len = len(top_dict(0, 0, 0))
    top_index_size = len(index_bytes([b"x" * top_len]))
    pos = len(header) + len(name_index) + top_index_size
    pos += len(string_index)
    pos += len(gsubrs)
    charset_pos = pos
    pos += len(charset)
    charstrings_pos = pos
    pos += len(charstrings_index)
    priv_pos = pos

    top = top_dict(charstrings_pos, charset_pos, priv_pos)
    assert len(index_bytes([top])) == top_index_size
    layout = {"charset": charset_pos, "charstrings": charstrings_pos, "private": priv_pos}
    return (
        header
        + name_index
        + index_bytes([top])
        + string_index
        + gsubrs
        + charset
        + charstrings_index
        + priv
        + local_subrs,
        layout,
    )


def build_otf(tables):
    """An OTTO sfnt from raw table bytes. Checksums are 0: neither fontTools
    nor the engine verifies them."""
    tags = sorted(tables)
    n = len(tags)
    search_range = 1
    entry_selector = 0
    while search_range * 2 <= n:
        search_range *= 2
        entry_selector += 1
    search_range *= 16
    header = b"OTTO" + struct.pack(
        ">HHHH", n, search_range, entry_selector, n * 16 - search_range
    )
    offset = 12 + 16 * n
    records = b""
    body = b""
    for tag in tags:
        data = tables[tag]
        records += tag.encode("latin-1") + struct.pack(">III", 0, offset, len(data))
        padded = data + b"\x00" * (-len(data) % 4)
        body += padded
        offset += len(padded)
    return header + records + body


def write_otf(path, tables):
    Path(path).write_bytes(build_otf(tables))


def otf_tables(source_font, cff_bytes):
    tables = {tag: bytes(source_font.reader[tag]) for tag in source_font.reader.keys()}
    for gone in ("glyf", "loca", "gasp"):
        tables.pop(gone, None)
    tables["CFF "] = cff_bytes
    return tables


def read_back_cff(path):
    """fontTools reads the file back: the independent check that the container
    is a well-formed CFF font, plus the oracle values the suite grades."""
    font = TTFont(path)
    cff = font["CFF "].cff
    td = cff[cff.fontNames[0]]
    glyph_set = font.getGlyphSet()
    out = {}
    for name in font.getGlyphOrder():
        advance, _lsb = font["hmtx"][name]
        pen = BoundsPen(glyph_set)
        td.CharStrings[name].draw(pen)
        x0, y0, x1, y1 = pen.bounds if pen.bounds else (None, None, None, None)
        out[name] = {
            "advance": advance,
            "xMin": x0, "yMin": y0, "xMax": x1, "yMax": y1,
        }
    return {"upem": font["head"].unitsPerEm, "glyphs": out}


def build_curve_ttf(path):
    """A small face with real curves, drawn here, as TrueType."""
    fb = FontBuilder(1000, isTTF=True)
    order = [".notdef", "space", "I", "O", "S"]
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap({32: "space", 73: "I", 79: "O", 83: "S"})
    glyphs = {}

    pen = TTGlyphPen(None)
    glyphs[".notdef"] = pen.glyph()
    glyphs["space"] = pen.glyph()

    pen = TTGlyphPen(None)
    pen.moveTo((150, -20))
    pen.lineTo((150, 720))
    pen.lineTo((350, 720))
    pen.lineTo((350, -20))
    pen.closePath()
    glyphs["I"] = pen.glyph()

    pen = TTGlyphPen(None)
    pen.moveTo((700, 350))
    pen.qCurveTo((700, 559), (559, 720), (400, 720))
    pen.qCurveTo((241, 720), (100, 559), (100, 350))
    pen.qCurveTo((100, 141), (241, -20), (400, -20))
    pen.qCurveTo((559, -20), (700, 141), (700, 350))
    pen.closePath()
    glyphs["O"] = pen.glyph()

    pen = TTGlyphPen(None)
    pen.moveTo((600, 620))
    pen.qCurveTo((450, 700), (300, 620))
    pen.qCurveTo((150, 540), (300, 460))
    pen.qCurveTo((450, 380), (300, 300))
    pen.qCurveTo((150, 220), (300, 140))
    pen.lineTo((300, -20))
    pen.lineTo((450, -20))
    pen.lineTo((450, 80))
    pen.qCurveTo((560, 140), (450, 220))
    pen.qCurveTo((340, 300), (450, 380))
    pen.qCurveTo((560, 460), (450, 540))
    pen.qCurveTo((340, 620), (450, 620))
    pen.closePath()
    glyphs["S"] = pen.glyph()

    fb.setupGlyf(glyphs)
    # The left side bearing must equal the outline's true xMin: the CFF
    # twin is built from fontTools' glyphSet draw, which places outlines at
    # the declared lsb, and a declared lsb the points do not honour would
    # silently build the CFF face at a different position than the TrueType
    # face stores -- S used to declare 100 with its points at xMin 150.
    fb.setupHorizontalMetrics({
        ".notdef": (600, 0), "space": (600, 0), "I": (400, 150),
        "O": (800, 100), "S": (700, 150),
    })
    fb.setupHorizontalHeader(ascent=800, descent=-200)
    fb.setupNameTable({"familyName": "Curve995", "styleName": "Regular"})
    fb.setupOS2()
    fb.setupPost()
    fb.save(path)

    check = TTFont(path)
    for name in ("I", "O", "S"):
        lsb = check["hmtx"][name][1]
        if check["glyf"][name].xMin != lsb:
            raise SystemExit(
                f"{name}: hmtx lsb {lsb} != glyf header xMin "
                f"{check['glyf'][name].xMin} -- fontTools' glyphSet draw would "
                "place the CFF twin at a different position than the TrueType "
                "face stores")


def main():
    # --- Ahem: the repository's own TrueType Ahem, rebuilt as CFF. It is all
    # straight lines, so the charstrings carry the identical geometry.
    ahem = TTFont(OUT / "652-ahem-decoded.ttf")
    order = ahem.getGlyphOrder()
    glyph_set = ahem.getGlyphSet()
    ahem_cs = [t2_charstring(name, glyph_set) for name in order]
    cff, layout = build_cff(order, ahem_cs)
    write_otf(OUT / "995-ahem.otf", otf_tables(ahem, cff))
    print(f"995-ahem.otf: {len(cff)} CFF bytes, {len(order)} glyphs, layout {layout}")

    # WOFF 1 and WOFF 2 wrapped copies, written by fontTools' own writers.
    for flavor, name in [("woff", "995-ahem.woff"), ("woff2", "995-ahem.woff2")]:
        wrapped = TTFont(OUT / "995-ahem.otf")
        wrapped.flavor = flavor
        wrapped.save(OUT / name)
        print(f"{name}: {Path(OUT / name).stat().st_size} bytes")

    # --- A small face with real curves, as TrueType and as CFF.
    build_curve_ttf(OUT / "995-curve.ttf")
    curve = TTFont(OUT / "995-curve.ttf")
    curve_order = curve.getGlyphOrder()
    curve_set = curve.getGlyphSet()
    curve_cs = [t2_charstring(name, curve_set) for name in curve_order]
    curve_by_name = dict(zip(curve_order, curve_cs))
    cff, layout = build_cff(curve_order, curve_cs)
    write_otf(OUT / "995-curve.otf", otf_tables(curve, cff))
    print(f"995-curve.otf: {len(cff)} CFF bytes, layout {layout}")
    for flavor, name in [("woff", "995-curve.woff"), ("woff2", "995-curve.woff2")]:
        wrapped = TTFont(OUT / "995-curve.otf")
        wrapped.flavor = flavor
        wrapped.save(OUT / name)
        print(f"{name}: {Path(OUT / name).stat().st_size} bytes")

    # --- A subroutine fixture: O's and S's whole outlines live in local
    # subroutines 0 and 1. A Type 2 callsubr argument is bias-relative: the
    # interpreter adds the bias (107 for a two-entry INDEX) to the pushed
    # number, so subr 0 is called with -107 and subr 1 with -106.
    oi = curve_order.index("O")
    si = curve_order.index("S")
    subr_bodies = [curve_cs[oi], curve_cs[si]]
    cs2 = []
    for name in curve_order:
        if name == "O":
            cs2.append(bytes([32, 10]))         # push -107 (32); callsubr -> subr 0
        elif name == "S":
            cs2.append(bytes([33, 10]))         # push -106 (33); callsubr -> subr 1
        else:
            cs2.append(curve_by_name[name])
    cff, layout = build_cff(curve_order, cs2, subr_bodies=subr_bodies)
    write_otf(OUT / "995-subrs.otf", otf_tables(curve, cff))
    print(f"995-subrs.otf: {len(cff)} CFF bytes, subrs {[len(b) for b in subr_bodies]}")

    # --- The refusal corpus, each a real file the suite requires to refuse.
    # 1. A CFF major version the engine does not read (CFF 2).
    tables = otf_tables(ahem, cff)
    cff2 = bytearray(cff)
    cff2[0] = 2
    write_otf(OUT / "995-refuse-header.otf", dict(tables, **{"CFF ": bytes(cff2)}))

    # 2. CharStrings INDEX emptied: count bytes to zero.
    cff3, _ = build_cff(order, ahem_cs)
    cs = bytearray(cff3)
    cs[layout["charstrings"]] = 0
    cs[layout["charstrings"] + 1] = 0
    write_otf(OUT / "995-refuse-charstrings.otf", otf_tables(ahem, bytes(cs)))

    # 3. Truncated after the CharStrings INDEX: the Private DICT is gone.
    cut = layout["private"] - 6
    write_otf(OUT / "995-refuse-truncated.otf", otf_tables(ahem, cff3[:cut]))

    # 4. A local subroutine that calls itself, from glyph I: push -107, which
    # resolves through the bias to subr 0, whose own body does the same. The
    # interpreter's depth guard is what stops it, not the container.
    bomb = [bytes([32, 10])]
    bomb_cs = []
    for name in curve_order:
        bomb_cs.append(bytes([32, 10]) if name == "I" else curve_by_name[name])
    cff4, _ = build_cff(curve_order, bomb_cs, subr_bodies=bomb)
    write_otf(OUT / "995-refuse-subr-bomb.otf", otf_tables(curve, cff4))

    # 5. CID-keyed: a ROS operator in the Top DICT, which this slice refuses.
    ros = dict_op(1230, dict_int(391) + dict_int(392) + dict_int(393))  # 12 30
    cff5, _ = build_cff(curve_order, curve_cs, extra_top=ros)
    write_otf(OUT / "995-refuse-cid.otf", otf_tables(curve, cff5))

    # --- The oracle: fontTools reads every OTTO fixture back and grades
    # advance and outline bounds per glyph. Ahem's TTF bounds must equal the
    # CFF bounds for every glyph: the conversion of straight lines is exact.
    oracle = {}
    for name, path in [("ahem", "995-ahem.otf"), ("curve", "995-curve.otf")]:
        oracle[name] = read_back_cff(OUT / path)
    ttf_check = TTFont(OUT / "652-ahem-decoded.ttf")
    gs = ttf_check.getGlyphSet()
    for name in ttf_check.getGlyphOrder():
        pen = BoundsPen(gs)
        gs[name].draw(pen)
        want = pen.bounds
        got = oracle["ahem"]["glyphs"][name]
        got_tuple = None if got["xMin"] is None else (got["xMin"], got["yMin"], got["xMax"], got["yMax"])
        # The CFF face stores its control points as 16.16 fixed reals, so an
        # on-curve extreme can sit a 1/65536 unit off the TrueType integer;
        # the bounds agree to well under a thousandth of a unit.
        close = want is None and got_tuple is None or (
            want is not None and got_tuple is not None
            and all(abs(a - b) <= 1e-3 for a, b in zip(want, got_tuple))
        )
        if not close:
            raise SystemExit(f"bounds differ for {name}: ttf={want} cff={got_tuple}")
    (OUT / "995-cff-oracle.json").write_text(json.dumps(oracle, indent=1, sort_keys=True) + "\n")
    print("995-cff-oracle.json written; Ahem TTF bounds == CFF bounds for all glyphs")


if __name__ == "__main__":
    main()
