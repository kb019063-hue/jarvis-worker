#!/usr/bin/env python3
"""Phase 1042 fixtures: the 995 CFF faces rebuilt CID-keyed -- ROS, FDArray,
FDSelect, one Private DICT per Font DICT -- plus a FontMatrix override, a
recursion bomb and a refusal corpus, and the fontTools oracle the suite is
graded against.

python3 tests/font/1042-make-cid-fixtures.py

The charstrings are the same per-quad-exact Type 2 elevations the 995
generator writes, so a CID face's outlines are the TrueType twin's outlines
and the suite can require exact rasterization parity. The CFF table itself
is assembled here byte by byte and then read back by fontTools as the
independent check that the CID container (FDArray, FDSelect, per-FD Private
DICTs and Local Subrs) is well-formed.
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

SID_ADOBE = 391  # custom SIDs start here: "Adobe", "Identity", "FD0", "FD1"
ZERO = 139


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
    """A DICT operand in the fixed-width 32-bit form, so sizes never move."""
    return b"\x1d" + struct.pack(">i", value)


def dict_op(op, operands=b""):
    if op >= 1200:
        return operands + bytes([12, op - 1200])
    return operands + bytes([op])


def dict_reals(values):
    """DICT real operands, form 30: digit nibbles, 0xA for the point, 0xE for
    a leading minus, 0xF to end, padded to a whole byte with 0xF."""
    out = b""
    for v in values:
        s = f"{v:.8f}".rstrip("0").rstrip(".") or "0"
        nibbles = []
        if s.startswith("-"):
            nibbles.append(0xE)
            s = s[1:]
        for ch in s:
            nibbles.append(0xA if ch == "." else int(ch))
        nibbles.append(0xF)
        if len(nibbles) % 2:
            nibbles.append(0xF)
        out += bytes([30]) + bytes(
            (nibbles[i] << 4) | nibbles[i + 1] for i in range(0, len(nibbles), 2)
        )
    return out


def t2_charstring(glyph, glyph_set):
    """A glyph's TrueType outline as compiled Type 2 charstring bytes: the
    per-quad, unrounded, exact quad-as-cubic elevation the 995 fixtures use."""
    t2pen = T2CharStringPen(width=None, glyphSet=glyph_set, roundTolerance=0)
    glyph_set[glyph].draw(Qu2CuPen(t2pen, 1e-6, all_cubic=True))
    cs = t2pen.getCharString()
    cs.compile()
    return cs.bytecode


def private_dict(subr_bodies):
    """A Private DICT: the two width operators and, when the FD has local
    subroutines, the Subrs operator. The Subrs offset is relative to the
    Private DICT's own start; with the widths written first the operator
    begins at 12 and the INDEX sits exactly at the DICT's end."""
    priv = dict_op(20, dict_int(0)) + dict_op(21, dict_int(0))
    if subr_bodies is not None:
        priv += dict_op(19, dict_int(len(priv) + 6))  # operand (5) + operator (1)
    return priv


def build_cff_cid(glyph_names, charstrings, fd_subrs, fd_matrices, fdselect,
                  ros=(SID_ADOBE, SID_ADOBE + 1, 0)):
    """Assemble a CID-keyed 'CFF ' table. Layout: header, Name INDEX, Top
    DICT INDEX (ROS, CIDCount, charset, CharStrings, FDArray, FDSelect),
    String INDEX, Global Subr INDEX, charset (format 0, identity CIDs),
    FDSelect, CharStrings INDEX, FDArray (INDEX of Font DICTs), then each
    FD's Private DICT and local Subr INDEX. All offsets are the fixed-width
    29 form, so one pass places them exactly.

    fd_subrs: one entry per FD, None for no local subroutines.
    fd_matrices: None, or one entry per FD -- None for the default matrix,
    six floats for a Font DICT FontMatrix override.
    fdselect: an int (format 0, that FD for every glyph) or a list of
    (first, fd) ranges (format 3, sentinel numGlyphs).
    Returns (bytes, layout)."""
    header = bytes([1, 0, 4, 4])
    name_index = index_bytes([b"Litebird1042"])
    n_fds = len(fd_subrs)
    string_index = index_bytes(
        [b"Adobe", b"Identity"] + [f"FD{i}".encode() for i in range(n_fds)]
    )
    gsubrs = index_bytes([])
    charstrings_index = index_bytes(charstrings)

    # charset, format 0: in a CID-keyed font the entries are CIDs, not SIDs;
    # identity CIDs, so glyph i carries CID i-1.
    charset = b"\x00" + b"".join(
        struct.pack(">H", i) for i in range(len(glyph_names) - 1)
    )

    # format 0 (an int, or a list of per-glyph FD bytes) or format 3 (a list
    # of (first, fd) ranges) + sentinel numGlyphs.
    is_ranges = (isinstance(fdselect, list)
                 and fdselect and isinstance(fdselect[0], tuple))
    if not is_ranges:  # format 0: every glyph names its FD
        fdselect_bytes = bytes([0]) + bytes(fdselect)
    else:
        fdselect_bytes = bytes([3]) + struct.pack(">H", len(fdselect))
        for first, fd in fdselect:
            fdselect_bytes += struct.pack(">H", first) + bytes([fd])
        fdselect_bytes += struct.pack(">H", len(glyph_names))

    privs = [private_dict(bodies) for bodies in fd_subrs]
    local_subrs = [index_bytes(b) if b is not None else b"" for b in fd_subrs]

    def font_dict_bytes(i, priv_off):
        d = dict_op(18, dict_int(len(privs[i])) + dict_int(priv_off))  # Private
        d += dict_op(1238, dict_int(SID_ADOBE + 2 + i))  # FontName
        if fd_matrices is not None and fd_matrices[i] is not None:
            d += dict_op(1207, dict_reals(fd_matrices[i]))  # FontMatrix
        return d

    def top_dict(charstrings_off, charset_off, fdarray_off, fdselect_off):
        d = dict_op(1230, dict_int(ros[0]) + dict_int(ros[1]) + dict_int(ros[2]))
        d += dict_op(1234, dict_int(len(glyph_names)))  # CIDCount
        d += dict_op(15, dict_int(charset_off))  # charset
        d += dict_op(17, dict_int(charstrings_off))  # CharStrings
        d += dict_op(1236, dict_int(fdarray_off))  # FDArray
        d += dict_op(1237, dict_int(fdselect_off))  # FDSelect
        return d

    top_len = len(top_dict(0, 0, 0, 0))
    top_index_size = len(index_bytes([b"x" * top_len]))
    pos = len(header) + len(name_index) + top_index_size
    pos += len(string_index)
    pos += len(gsubrs)
    charset_pos = pos
    pos += len(charset)
    fdselect_pos = pos
    pos += len(fdselect_bytes)
    charstrings_pos = pos
    pos += len(charstrings_index)
    fdarray_pos = pos

    # Font DICT lengths are fixed-width, so the FDArray INDEX's size does not
    # depend on where the Private blocks land: size it with placeholders,
    # lay the privates out after it, then write the real offsets.
    probe = [font_dict_bytes(i, 0) for i in range(n_fds)]
    fdarray_size = len(index_bytes(probe))
    priv_offsets = []
    run = fdarray_pos + fdarray_size
    for i in range(n_fds):
        priv_offsets.append(run)
        run += len(privs[i]) + len(local_subrs[i])
    fd_dicts = [font_dict_bytes(i, priv_offsets[i]) for i in range(n_fds)]
    assert len(index_bytes(fd_dicts)) == fdarray_size

    top = top_dict(charstrings_pos, charset_pos, fdarray_pos, fdselect_pos)
    assert len(index_bytes([top])) == top_index_size
    layout = {
        "charset": charset_pos, "fdselect": fdselect_pos,
        "charstrings": charstrings_pos, "fdarray": fdarray_pos,
        # INDEX data start: count(2) + offSize(1) + (n_fds + 1) one-byte
        # offsets -- these Font DICTs are ~24 bytes, so offSize is always 1.
        "fdarray_data": fdarray_pos + 3 + n_fds + 1,
        "privates": priv_offsets,
    }
    return (
        header
        + name_index
        + index_bytes([top])
        + string_index
        + gsubrs
        + charset
        + fdselect_bytes
        + charstrings_index
        + index_bytes(fd_dicts)
        + b"".join(privs[i] + local_subrs[i] for i in range(n_fds)),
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
    """fontTools reads the file back: the independent check that the CID
    container is well-formed (ROS, FDArray, FDSelect, per-FD Private DICTs),
    plus the oracle values the suite grades. For a CID-keyed font fontTools
    names glyphs from the charset -- .notdef, then cid00000 for CID 0, the
    identity CID this generator writes per glyph -- so the oracle is keyed
    by glyph id, which is what both fontTools and the engine index by."""
    font = TTFont(path)
    cff = font["CFF "].cff
    td = cff[cff.fontNames[0]]
    glyph_set = font.getGlyphSet()
    order = font.getGlyphOrder()
    out = {}
    for gid, name in enumerate(order):
        advance, _lsb = font["hmtx"][name]
        pen = BoundsPen(glyph_set)
        td.CharStrings[name].draw(pen)
        x0, y0, x1, y1 = pen.bounds if pen.bounds else (None, None, None, None)
        out[gid] = {
            "advance": advance,
            "xMin": x0, "yMin": y0, "xMax": x1, "yMax": y1,
        }
    return {"upem": font["head"].unitsPerEm, "glyphs": out}


def build_curve_ttf(path):
    """The curve face, drawn here, as TrueType (the 995 twin)."""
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
    fb.setupHorizontalMetrics({
        ".notdef": (600, 0), "space": (600, 0), "I": (400, 150),
        "O": (800, 100), "S": (700, 150),
    })
    fb.setupHorizontalHeader(ascent=800, descent=-200)
    fb.setupNameTable({"familyName": "Curve1042", "styleName": "Regular"})
    fb.setupOS2()
    fb.setupPost()
    # FontBuilder stamps the build time into head; the corpus is regenerated
    # byte for byte, so the dates are pinned to 0 (1904-01-01, the format's
    # own epoch) and every run writes the same bytes.
    fb.font["head"].created = 0
    fb.font["head"].modified = 0
    fb.save(path)

    check = TTFont(path)
    for name in ("I", "O", "S"):
        lsb = check["hmtx"][name][1]
        if check["glyf"][name].xMin != lsb:
            raise SystemExit(f"{name}: hmtx lsb {lsb} != glyf xMin")


def main():
    # --- The 995 curve face, rebuilt CID-keyed: one FD, FDSelect format 0.
    build_curve_ttf(OUT / "995-curve.ttf")
    curve = TTFont(OUT / "995-curve.ttf")
    curve_order = curve.getGlyphOrder()
    curve_set = curve.getGlyphSet()
    curve_cs = [t2_charstring(name, curve_set) for name in curve_order]
    curve_by_name = dict(zip(curve_order, curve_cs))

    cff, layout = build_cff_cid(curve_order, curve_cs, [None], None,
                                len(curve_order))
    write_otf(OUT / "1042-cid-curve.otf", otf_tables(curve, cff))
    print(f"1042-cid-curve.otf: {len(cff)} CFF bytes, layout {layout}")

    for flavor, name in [("woff", "1042-cid-curve.woff"),
                         ("woff2", "1042-cid-curve.woff2")]:
        wrapped = TTFont(OUT / "1042-cid-curve.otf")
        wrapped.flavor = flavor
        wrapped.save(OUT / name)
        print(f"{name}: {Path(OUT / name).stat().st_size} bytes")

    # --- Two FDs: .notdef/space/I in FD 0, O/S in FD 1, whose Private DICT
    # carries Local Subrs 0 and 1 (O's and S's whole outlines; the callsubr
    # numbers are bias-relative: -107 and -106 for a two-entry INDEX).
    # FDSelect format 3: ranges [(0, 0), (3, 1)], sentinel 5.
    oi = curve_order.index("O")
    si = curve_order.index("S")
    fd1_subrs = [curve_cs[oi], curve_cs[si]]
    cs2 = []
    for name in curve_order:
        if name == "O":
            cs2.append(bytes([32, 10]))         # push -107; callsubr -> FD1 subr 0
        elif name == "S":
            cs2.append(bytes([33, 10]))         # push -106; callsubr -> FD1 subr 1
        else:
            cs2.append(curve_by_name[name])
    cff, layout = build_cff_cid(curve_order, cs2, [None, fd1_subrs], None,
                                [(0, 0), (3, 1)])
    write_otf(OUT / "1042-cid-two-fd.otf", otf_tables(curve, cff))
    print(f"1042-cid-two-fd.otf: {len(cff)} CFF bytes, layout {layout}")

    # --- The same two-FD shape with FDSelect format 0 (explicit bytes):
    # the rasters must not depend on how a glyph's FD was named.
    cff, _ = build_cff_cid(curve_order, cs2, [None, fd1_subrs], None,
                           [0, 0, 0, 1, 1])
    write_otf(OUT / "1042-cid-two-fd-fd0.otf", otf_tables(curve, cff))
    print(f"1042-cid-two-fd-fd0.otf: {len(cff)} CFF bytes")

    # --- A Font DICT FontMatrix override: FD 0 doubles every coordinate, so
    # the whole face draws at twice its TrueType twin's size. The suite
    # grades the ink box against twice the oracle bounds.
    cff, layout = build_cff_cid(curve_order, curve_cs, [None],
                                [[0.002, 0.0, 0.0, 0.002, 0.0, 0.0]],
                                len(curve_order))
    write_otf(OUT / "1042-cid-matrix.otf", otf_tables(curve, cff))
    print(f"1042-cid-matrix.otf: {len(cff)} CFF bytes, layout {layout}")

    # --- Ahem, CID-keyed: 278 glyphs, one FD, FDSelect format 0. All straight
    # lines, so the CID charstrings carry the TrueType geometry exactly.
    ahem = TTFont(OUT / "652-ahem-decoded.ttf")
    ahem_order = ahem.getGlyphOrder()
    ahem_set = ahem.getGlyphSet()
    ahem_cs = [t2_charstring(name, ahem_set) for name in ahem_order]
    cff, layout = build_cff_cid(ahem_order, ahem_cs, [None], None,
                                len(ahem_order))
    write_otf(OUT / "1042-cid-ahem.otf", otf_tables(ahem, cff))
    print(f"1042-cid-ahem.otf: {len(cff)} CFF bytes, {len(ahem_order)} glyphs")

    # --- A local subroutine that calls itself, in FD 1's subrs, called by
    # glyph O: push -107 resolves through the bias to subr 0, whose own body
    # does the same. A charstring that cannot be run to its end refuses the
    # face whole -- the browser's sanitizer runs every glyph's charstring
    # and refuses the font when one cannot -- so the face loads nowhere,
    # whatever the honest outlines of I and S could still draw.
    bomb_subrs = [bytes([32, 10])]  # push -107; callsubr -> itself
    bomb_cs = []
    for name in curve_order:
        bomb_cs.append(bytes([32, 10]) if name == "O" else curve_by_name[name])
    cff, _ = build_cff_cid(curve_order, bomb_cs, [None, bomb_subrs], None,
                           [(0, 0), (3, 1)])
    write_otf(OUT / "1042-cid-subr-bomb.otf", otf_tables(curve, cff))
    print(f"1042-cid-subr-bomb.otf: {len(cff)} CFF bytes")

    # --- The refusal corpus: well-formed except for one CID structure each.
    cff_ref, lay1 = build_cff_cid(curve_order, curve_cs, [None], None,
                                  len(curve_order))
    cff_two, lay2 = build_cff_cid(curve_order, cs2, [None, fd1_subrs], None,
                                  [(0, 0), (3, 1)])

    # 1. FDSelect format byte nobody knows.
    b = bytearray(cff_ref)
    b[lay1["fdselect"]] = 9
    write_otf(OUT / "1042-refuse-fdselect-format.otf", otf_tables(curve, bytes(b)))

    # 2. FDSelect format 3 sentinel disagreeing with numGlyphs: the sentinel
    # is the last two bytes of the block (1 + 2 + 2*2 = 7 bytes in).
    b = bytearray(cff_two)
    struct.pack_into(">H", b, lay2["fdselect"] + 7, 7)
    write_otf(OUT / "1042-refuse-fdselect-sentinel.otf", otf_tables(curve, bytes(b)))

    # 3. FDSelect format 0 with an FD index past the FDArray's count: glyph
    # I (gid 2) claims FD 5 of a one-FD face.
    b = bytearray(cff_ref)
    b[lay1["fdselect"] + 1 + 2] = 5
    write_otf(OUT / "1042-refuse-fd-index.otf", otf_tables(curve, bytes(b)))

    # 4. FDArray INDEX emptied.
    b = bytearray(cff_ref)
    struct.pack_into(">H", b, lay1["fdarray"], 0)
    write_otf(OUT / "1042-refuse-fdarray.otf", otf_tables(curve, bytes(b)))

    # 5. FD 0's Private DICT offset pushed past the table's end. The Font
    # DICT is 1d ssss 1d oooo ...: the 1d markers sit at +0 and +5, so the
    # offset operand occupies +6..+9 of the INDEX's data.
    b = bytearray(cff_ref)
    struct.pack_into(">i", b, lay1["fdarray_data"] + 6, 100000)
    write_otf(OUT / "1042-refuse-fd-private.otf", otf_tables(curve, bytes(b)))

    # 6. FD 1's Subrs offset pushed past its Private DICT: widths are 12
    # bytes, the 1d marker sits at +12, the int32 operand at +13.
    b = bytearray(cff_two)
    struct.pack_into(">i", b, lay2["privates"][1] + 13, 100000)
    write_otf(OUT / "1042-refuse-fd-subrs.otf", otf_tables(curve, bytes(b)))

    # --- The oracle: fontTools reads the CID faces back and grades advance
    # and outline bounds per glyph. The curve CID face's bounds must equal
    # the TrueType twin's, Ahem's CID bounds the TrueType Ahem's.
    oracle = {}
    for name, path in [("curve", "1042-cid-curve.otf"),
                       ("twofd", "1042-cid-two-fd.otf"),
                       ("matrix", "1042-cid-matrix.otf"),
                       ("ahem", "1042-cid-ahem.otf")]:
        oracle[name] = read_back_cff(OUT / path)

    def check_bounds(cff_glyphs, ttf_path, scale=1.0):
        ttf = TTFont(OUT / ttf_path)
        order = ttf.getGlyphOrder()
        gs = ttf.getGlyphSet()
        for gid, name in enumerate(order):
            pen = BoundsPen(gs)
            gs[name].draw(pen)
            want = [v * scale for v in pen.bounds] if pen.bounds else None
            got = cff_glyphs[gid]  # int keys in memory; string keys in the JSON file
            got_tuple = None if got["xMin"] is None else (
                got["xMin"], got["yMin"], got["xMax"], got["yMax"])
            close = want is None and got_tuple is None or (
                want is not None and got_tuple is not None
                and all(abs(a - bb) <= 1e-3 for a, bb in zip(want, got_tuple))
            )
            if not close:
                raise SystemExit(f"{ttf_path} gid {gid} ({name}): ttf={want} cid={got_tuple}")

    check_bounds(oracle["curve"]["glyphs"], "995-curve.ttf")
    check_bounds(oracle["twofd"]["glyphs"], "995-curve.ttf")
    check_bounds(oracle["matrix"]["glyphs"], "995-curve.ttf")
    check_bounds(oracle["ahem"]["glyphs"], "652-ahem-decoded.ttf")

    # fontTools 4.69.1 reads a Font DICT's FontMatrix but applies only the
    # Top DICT's when drawing, so the matrix face's bounds above are the
    # unscaled twin's; the operand itself is asserted here, and the suite
    # grades the engine's doubled ink against the TrueType twin's bounds.
    matrix_font = TTFont(OUT / "1042-cid-matrix.otf")
    fd0 = matrix_font["CFF "].cff[matrix_font["CFF "].cff.fontNames[0]].FDArray[0]
    if [float(v) for v in fd0.FontMatrix] != [0.002, 0.0, 0.0, 0.002, 0.0, 0.0]:
        raise SystemExit(f"FD0 FontMatrix read back as {fd0.FontMatrix}")
    (OUT / "1042-cid-oracle.json").write_text(
        json.dumps(oracle, indent=1, sort_keys=True) + "\n")
    print("1042-cid-oracle.json written; CID bounds == TrueType bounds "
          "(curve, two-fd, matrix geometry, ahem); FD0 matrix operand == 0.002")


if __name__ == "__main__":
    main()
