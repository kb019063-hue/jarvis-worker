#!/usr/bin/env python3
"""Phase 1097 fixtures: CFF2-variable OTTO faces assembled byte by byte, plus
the fontTools oracle the suite is graded against.

python3 tests/font/1097-make-cff2-fixtures.py

The outlines are the same per-quad-exact Type 2 elevations the 995/1042
generators write, so a CFF2 face's default master is the TrueType twin's
outline and the suite can require exact rasterization parity. The CFF2 table
is assembled here byte by byte (TN 5177: 5-byte header, one Top DICT, FDSelect
with 16-bit FDs in format 4, a 32-bit-count INDEX, per-FD Private DICTs with
no width operators, an ItemVariationStore whose regions the charstrings'
blend operators name) and then read back by fontTools as the independent
check, exactly as the CID fixtures were. The two world faces come from the
webfont sanitizer project's harvested corpus (accepted by Chromium 158);
everything else is built here.
"""
import json
import struct
from pathlib import Path

from fontTools.misc.psCharStrings import T2CharString
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.qu2cuPen import Qu2CuPen
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tests/font"


def index2_bytes(entries):
    """A CFF2 INDEX: count (u32), offSize (u8), count+1 one-based offsets,
    data. Empty: the four zero bytes of count 0."""
    if not entries:
        return struct.pack(">I", 0)
    data = b"".join(entries)
    offsets = [1]
    for entry in entries:
        offsets.append(offsets[-1] + len(entry))
    last = offsets[-1]
    off_size = 1 if last < 1 << 8 else 2 if last < 1 << 16 else 3 if last < 1 << 24 else 4
    out = struct.pack(">IB", len(entries), off_size)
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


def cs_int(value):
    """A charstring integer operand, 28 (i16) / 29 (i32) fixed-width."""
    if -32768 <= value < 32768:
        return struct.pack(">bh", 28, value)
    return struct.pack(">bi", 29, value)


def cs_fixed(value):
    """A charstring fixed-point operand: byte 255, then a 16.16 value -- the
    form CFF2 charstrings use for fractional deltas and coordinates."""
    return b"\xff" + struct.pack(">i", int(round(value * 65536.0)))


def t2_charstring(glyph, glyph_set):
    """A glyph's TrueType outline as compiled Type 2 charstring bytes: the
    per-quad, unrounded, exact quad-as-cubic elevation the earlier fixtures
    use. CFF2 charstrings carry no width, and T2CharStringPen with width=None
    writes none -- but it writes an endchar, which CFF2 refuses: the program
    ends by running out of bytes, so the terminator is stripped."""
    t2pen = T2CharStringPen(width=None, glyphSet=glyph_set, roundTolerance=0)
    glyph_set[glyph].draw(Qu2CuPen(t2pen, 1e-6, all_cubic=True))
    cs = t2pen.getCharString()
    cs.decompile()
    program = list(cs.program)
    while program and program[-1] == "endchar":
        program.pop()
    stripped = T2CharString(program=program)
    stripped.compile()
    return stripped.bytecode


def cs_without_first_rmoveto(bytecode):
    """A compiled charstring minus its leading rmoveto (and any trailing
    endchar), via fontTools' own decompiler: the blend faces re-issue that
    move as a blended one and then continue with the original outline."""
    cs = T2CharString(bytecode=bytecode)
    cs.decompile()
    program = list(cs.program)
    i = program.index("rmoveto")
    program = program[i + 1:]
    while program and program[-1] == "endchar":
        program.pop()
    rest = T2CharString(program=program)
    rest.compile()
    return rest.bytecode


def private2_dict(subr_bodies, vsindex=None):
    """A CFF2 Private DICT: no width operators (they are refused in CFF2),
    and, when the FD has local subroutines, the Subrs operator -- the offset
    relative to the Private DICT's own start, the INDEX at the DICT's end."""
    priv = b""
    if vsindex is not None:
        priv += dict_op(22, dict_int(vsindex))
    if subr_bodies is not None:
        priv += dict_op(19, dict_int(len(priv) + 6))
    return priv


def variation_store(region_count, item_regions, long_words=False):
    """An ItemVariationStore, format 1: the region list (axisCount 1, regions
    of plausible F2Dot14 triples) and one ItemVariationData per entry of
    item_regions (its regionIndexCount). Delta sets are zero: at the default
    coordinates every delta is zero, which is what the default master means.
    Returns (bytes, region_counts) -- the region index count of each item."""
    regions = b""
    for _i in range(region_count):
        # one axis: start -1.0, peak 0.0, end 0.0 in F2Dot14 -- the region
        # runs up to the default without crossing it, which is the shape the
        # sanitizer's coordinate rules allow (a peak past zero may not have
        # a start below it)
        regions += struct.pack(">hhh", -16384, 0, 0)
    region_list = struct.pack(">HH", 1, region_count) + regions

    items = b""
    bodies = []
    for k in item_regions:
        flags = 0x8000 if long_words else 0
        body = struct.pack(">HHH", 1, flags, k)
        body += b"".join(struct.pack(">H", j) for j in range(k))
        delta_size = (2 if long_words else 1) * k
        body += b"\x00" * delta_size  # the one item's deltas: all zero
        items += body
        bodies.append(body)

    header_len = 2 + 4 + 2 + 4 * len(item_regions)
    region_list_offset = header_len
    item_offsets = []
    at = region_list_offset + len(region_list)
    for body in bodies:
        item_offsets.append(at)
        at += len(body)
    # the CFF2 store carries a u16 length of everything after it (0 = an
    # empty store, which the sanitizer allows)
    body = struct.pack(">HIH", 1, region_list_offset, len(item_regions))
    for off in item_offsets:
        body += struct.pack(">I", off)
    body += region_list + items
    return struct.pack(">H", len(body)) + body, [k for k in item_regions]


def build_cff2(glyph_names, charstrings, fd_subrs, fd_priv_vsindex, fdselect,
               vstore=None, matrix=None, fdselect_format=None):
    """Assemble a CFF2 table. Layout: 5-byte header, Top DICT (CharStrings,
    FDSelect, FDArray, optional vstore and FontMatrix), the Global Subr INDEX
    (the sanitizer walks it straight after the Top DICT), optional FDSelect,
    CharStrings INDEX, FDArray INDEX, then each FD's Private DICT and local
    Subr INDEX. All INDEXes are CFF2 (32-bit count); all offsets are the
    fixed-width 29 form.

    fdselect: an int (format 0, that FD for every glyph) or a list of
    (first, fd) ranges -- format 3 (8-bit FDs) unless fdselect_format is 4
    (32-bit firsts, 16-bit FDs). Every named FD must index the FDArray, as
    the sanitizer requires; the sentinel is numGlyphs.
    Returns (bytes, layout)."""
    is_ranges = (isinstance(fdselect, list) and fdselect
                 and isinstance(fdselect[0], tuple))
    fmt4 = is_ranges and fdselect_format == 4
    n_fds = len(fd_subrs)

    if not is_ranges:
        fdselect_bytes = bytes([0]) + bytes([fdselect] * len(glyph_names))
    elif not fmt4:
        fdselect_bytes = bytes([3]) + struct.pack(">H", len(fdselect))
        for first, fd in fdselect:
            fdselect_bytes += struct.pack(">H", first) + bytes([fd])
        fdselect_bytes += struct.pack(">H", len(glyph_names))
    else:
        fdselect_bytes = bytes([4]) + struct.pack(">I", len(fdselect))
        for first, fd in fdselect:
            fdselect_bytes += struct.pack(">I", first) + struct.pack(">H", fd)
        fdselect_bytes += struct.pack(">I", len(glyph_names))

    vstore_bytes = b""
    if vstore is not None:
        region_count, item_regions = vstore[0], vstore[1]
        long_words = vstore[2] if len(vstore) > 2 else False
        vstore_bytes, _counts = variation_store(region_count, item_regions, long_words)

    privs = [private2_dict(bodies, vsindex)
             for bodies, vsindex in zip(fd_subrs, fd_priv_vsindex)]
    local_subrs = [index2_bytes(b) if b is not None else b"" for b in fd_subrs]
    charstrings_index = index2_bytes(charstrings)
    gsubrs = index2_bytes([])

    def font_dict_bytes(i, priv_off):
        return dict_op(18, dict_int(len(privs[i])) + dict_int(priv_off))

    def top_dict(charstrings_off, fdarray_off, fdselect_off, vstore_off):
        d = dict_op(17, dict_int(charstrings_off))
        d += dict_op(1236, dict_int(fdarray_off))
        d += dict_op(1237, dict_int(fdselect_off))
        if vstore is not None:
            d += dict_op(24, dict_int(vstore_off))
        if matrix is not None:
            d += dict_op(1207, dict_reals(matrix))
        return d

    top_len = len(top_dict(0, 0, 0, 0))
    header = struct.pack(">BBBH", 2, 0, 5, top_len)
    pos = 5 + top_len
    pos += len(gsubrs)
    fdselect_pos = pos
    pos += len(fdselect_bytes)
    vstore_pos = pos
    pos += len(vstore_bytes)
    charstrings_pos = pos
    pos += len(charstrings_index)
    fdarray_pos = pos

    probe = [font_dict_bytes(i, 0) for i in range(n_fds)]
    fdarray_size = len(index2_bytes(probe))
    priv_offsets = []
    run = fdarray_pos + fdarray_size
    for i in range(n_fds):
        priv_offsets.append(run)
        run += len(privs[i]) + len(local_subrs[i])
    fd_dicts = [font_dict_bytes(i, priv_offsets[i]) for i in range(n_fds)]
    fdarray_index = index2_bytes(fd_dicts)
    assert len(fdarray_index) == fdarray_size

    top = top_dict(charstrings_pos, fdarray_pos, fdselect_pos, vstore_pos)
    assert len(top) == top_len
    # the Top DICT's fixed-width entries, in write order: CharStrings
    # (i32 operand + 1-byte op), FDArray (operand + 2-byte op), FDSelect
    # (operand + 2-byte op), and -- when present -- vstore (operand +
    # 1-byte op); the vstore operator therefore sits at 5+6+7+7+5.
    layout = {
        "fdselect": fdselect_pos,
        "vstore": vstore_pos if vstore is not None else None,
        "vstore_op": 5 + 6 + 7 + 7 + 5 if vstore is not None else None,
        "charstrings": charstrings_pos, "fdarray": fdarray_pos,
        # the FDArray INDEX's data start: count(4) + offSize(1) + n+1 offsets
        "fdarray_data": fdarray_pos + 5 + (n_fds + 1) * fdarray_index[4],
        "privates": priv_offsets,
    }
    return (
        header
        + top
        + gsubrs
        + fdselect_bytes
        + vstore_bytes
        + charstrings_index
        + fdarray_index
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


def otf2_tables(source_font, cff2_bytes):
    tables = {tag: bytes(source_font.reader[tag]) for tag in source_font.reader.keys()}
    for gone in ("glyf", "loca", "gasp"):
        tables.pop(gone, None)
    tables["CFF2"] = cff2_bytes
    return tables


def read_back_cff2(path):
    """fontTools reads the file back: the independent check that the CFF2
    container is well-formed (FDSelect with 16-bit FDs, FDArray, per-FD
    Private DICTs, the ItemVariationStore), plus the oracle values the suite
    grades -- drawn at the default coordinates, where every blend delta is
    zero and the default master is the outline."""
    font = TTFont(path)
    cff = font["CFF2"].cff
    td = cff.topDictIndex[0]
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
    sel = getattr(td, "FDSelect", None)
    return {
        "upem": font["head"].unitsPerEm,
        "fdselect_format": sel.format if sel else None,
        "vstore_items": len(td.vstore.variationData) if getattr(td, "vstore", None) else 0,
        "glyphs": out,
    }


def main():
    import shutil

    # --- The curve face as CFF2: one FD, FDSelect format 0. -----------------
    # The TrueType twin is the face the 995/1042 generators landed; it is
    # used as it stands, never rebuilt here, and its shape is asserted so a
    # drifted twin fails the generator loudly instead of silently moving the
    # CFF2 fixtures.
    curve = TTFont(OUT / "995-curve.ttf")
    curve_order = curve.getGlyphOrder()  # .notdef, space, I, O, S
    if curve_order != [".notdef", "space", "I", "O", "S"]:
        raise SystemExit(f"unexpected twin glyph order {curve_order}")
    if [curve["hmtx"][g][0] for g in curve_order] != [600, 600, 400, 800, 700]:
        raise SystemExit("unexpected twin advances")
    curve_set = curve.getGlyphSet()
    curve_cs = [t2_charstring(name, curve_set) for name in curve_order]
    cs_by_name = dict(zip(curve_order, curve_cs))

    cff2, layout = build_cff2(curve_order, curve_cs, [None], [None], 0)
    write_otf(OUT / "1097-cff2-curve.otf", otf2_tables(curve, cff2))
    print(f"1097-cff2-curve.otf: {len(cff2)} CFF2 bytes, layout {layout}")

    # --- Two FDs with their own Private DICTs and Local Subrs, FDSelect
    # format 3: O's and S's whole outlines live in FD 1's subroutines. The
    # callsubr numbers are bias-relative, exactly as the CID face calls its
    # own: -107 resolves to FD1 subr 0, -106 to subr 1.
    fd1_subrs = [cs_by_name["O"], cs_by_name["S"]]
    two_fd_cs = []
    for name in curve_order:
        if name == "O":
            two_fd_cs.append(cs_int(-107) + bytes([10]))
        elif name == "S":
            two_fd_cs.append(cs_int(-106) + bytes([10]))
        else:
            two_fd_cs.append(cs_by_name[name])
    cff2, layout = build_cff2(curve_order, two_fd_cs, [None, fd1_subrs], [None, None],
                              [(0, 0), (3, 1)])
    write_otf(OUT / "1097-cff2-two-fd.otf", otf2_tables(curve, cff2))
    print(f"1097-cff2-two-fd.otf: {len(cff2)} CFF2 bytes, layout {layout}")

    # --- FDSelect format 4: the 32-bit firsts with 16-bit FDs, the ranges
    # the format exists for on big variable fonts (FD 0 through the one
    # FDArray entry, exactly as the harvested world faces name their FDs).
    cff2, fmt4_layout = build_cff2(curve_order, curve_cs, [None], [None],
                                   [(0, 0)], fdselect_format=4)
    write_otf(OUT / "1097-cff2-fmt4.otf", otf2_tables(curve, cff2))
    print(f"1097-cff2-fmt4.otf: {len(cff2)} CFF2 bytes, layout {fmt4_layout}")

    # --- Blend operators at the default coordinates. The store has two
    # items: item 0 over two regions, item 1 over one. I blends its opening
    # rmoveto through item 0 (n=2, k=2); S switches to item 1 with a
    # charstring vsindex and blends its own opening rmoveto (n=2, k=1); O
    # draws plain. Every delta operand is the fixed 16.16 zero, so at the
    # default coordinates each blend yields its first values -- the twin's
    # outline, to the unit.
    i_rest = cs_without_first_rmoveto(cs_by_name["I"])
    s_rest = cs_without_first_rmoveto(cs_by_name["S"])

    def blended_move(x, y, k):
        """A blended rmoveto: [x, y, 2k zero deltas, 2] blend, then rmoveto
        -- two blended values, k deltas each (k comes from the region index
        count of the vsindex's item), every delta the fixed 16.16 zero."""
        body = cs_int(x) + cs_int(y)
        for _ in range(2 * k):
            body += cs_fixed(0)
        body += cs_int(2) + bytes([16]) + bytes([21])
        return body

    blend_cs = []
    for name in curve_order:
        if name == "I":
            # item 0 (the default vsindex), k = 2: four delta slots.
            blend_cs.append(blended_move(150, -20, 2) + i_rest)
        elif name == "S":
            # vsindex 1, k = 1: two delta slots, after a charstring vsindex.
            blend_cs.append(cs_int(1) + bytes([15]) + blended_move(600, 620, 1) + s_rest)
        else:
            blend_cs.append(cs_by_name[name])
    cff2, layout = build_cff2(curve_order, blend_cs, [None], [None], 0,
                              vstore=(2, [2, 1]))
    write_otf(OUT / "1097-cff2-blend.otf", otf2_tables(curve, cff2))
    print(f"1097-cff2-blend.otf: {len(cff2)} CFF2 bytes, layout {layout}")

    # --- Ahem as CFF2: 278 glyphs, the TrueType Ahem's outlines, no blends.
    ahem_ttf = TTFont(OUT / "652-ahem-decoded.ttf")
    ahem_order = ahem_ttf.getGlyphOrder()
    ahem_set = ahem_ttf.getGlyphSet()
    ahem_cs = [t2_charstring(name, ahem_set) for name in ahem_order]
    cff2, layout = build_cff2(ahem_order, ahem_cs, [None], [None], 0)
    write_otf(OUT / "1097-cff2-ahem.otf", otf2_tables(ahem_ttf, cff2))
    print(f"1097-cff2-ahem.otf: {len(cff2)} CFF2 bytes, {len(ahem_order)} glyphs")

    # --- A FontMatrix override in the Top DICT: 0.002, twice the default.
    cff2, layout = build_cff2(curve_order, curve_cs, [None], [None], 0,
                              matrix=[0.002, 0.0, 0.0, 0.002, 0.0, 0.0])
    write_otf(OUT / "1097-cff2-matrix.otf", otf2_tables(curve, cff2))
    print(f"1097-cff2-matrix.otf: {len(cff2)} CFF2 bytes")

    # --- Faces from the world: two CFF2 subsets harvested in the wild from
    # the webfont sanitizer project's corpus (accepted by Chromium 158):
    # one 3-glyph face with FDSelect format 4, one 7-glyph face with blend
    # and vsindex operators and FDSelect format 3.
    world_src = Path("/tmp/ots2/tests/fonts/good")
    for src, dst in [
        ("89166e0ffdfdac0309d31012d1d5c1de8fe65a52.otf", "1097-world-cff2-a.otf"),
        ("84df123947f7f5f9a5456e755f91bef963b1dd7c.otf", "1097-world-cff2-b.otf"),
    ]:
        if not (world_src / src).exists():
            raise SystemExit(f"missing world face {world_src / src}")
        shutil.copy(world_src / src, OUT / dst)
        print(f"{dst}: copied from {src[:8]}")

    # --- The refusal corpus --------------------------------------------------
    # 1. An operator the CFF2 Top DICT does not allow (FontBBox here): the
    # sanitizer refuses unknown Top DICT operators in CFF2. The four zero
    # operands and the operator are spliced in front of the real Top DICT,
    # so the DICT walk hits op 5 before it follows any offset.
    cff2, _ = build_cff2(curve_order, curve_cs, [None], [None], 0)
    base = bytearray(cff2)
    base[5:5] = dict_int(0) * 4 + bytes([5])
    write_otf(OUT / "1097-refuse-top-op.otf", otf2_tables(curve, bytes(base)))
    print("1097-refuse-top-op.otf: FontBBox in a CFF2 Top DICT")

    # 2-4. FDSelect format 4 misshapen: a sentinel past numGlyphs, a first
    # range not starting at 0, an FD the FDArray does not have. The face's
    # layout comes straight from the builder; format 4 is 1+4 bytes of head,
    # one 6-byte range, a 4-byte sentinel.
    cff2, fmt4_layout = build_cff2(curve_order, curve_cs, [None], [None],
                                   [(0, 0)], fdselect_format=4)
    off = fmt4_layout["fdselect"]
    assert cff2[off] == 4, hex(cff2[off])
    b = bytearray(cff2)
    struct.pack_into(">I", b, off + 11, 6)  # sentinel 6 > 5 glyphs
    write_otf(OUT / "1097-refuse-fmt4-sentinel.otf", otf2_tables(curve, bytes(b)))
    b = bytearray(cff2)
    struct.pack_into(">I", b, off + 5, 1)  # first range starts at 1
    write_otf(OUT / "1097-refuse-fmt4-first.otf", otf2_tables(curve, bytes(b)))
    b = bytearray(cff2)
    struct.pack_into(">H", b, off + 9, 5)  # fd 5 >= 1 FD
    write_otf(OUT / "1097-refuse-fmt4-fd.otf", otf2_tables(curve, bytes(b)))
    print("1097-refuse-fmt4-{sentinel,first,fd}.otf: misshapen format 4")

    # 5-6. The ItemVariationStore out of the table, and a format nobody
    # knows. The blend face's layout gives the vstore operator's position in
    # the Top DICT.
    cff2, blend_layout = build_cff2(curve_order, blend_cs, [None], [None], 0,
                                    vstore=(2, [2, 1]))
    vs_op_at = blend_layout["vstore_op"]
    assert cff2[vs_op_at] == 24, hex(cff2[vs_op_at])
    b = bytearray(cff2)
    struct.pack_into(">i", b, vs_op_at - 5, len(b) + 100)
    write_otf(OUT / "1097-refuse-vstore-out.otf", otf2_tables(curve, bytes(b)))
    b = bytearray(cff2)
    vs_off = blend_layout["vstore"]
    struct.pack_into(">H", b, vs_off + 2, 2)  # unknown store format (after
    # the u16 length the store begins with)
    write_otf(OUT / "1097-refuse-vstore-format.otf", otf2_tables(curve, bytes(b)))
    print("1097-refuse-vstore-{out,format}.otf: bad ItemVariationStore")

    # 7. Blend operators with the vstore operator removed: the deltas name no
    # regions. The other three Top DICT offsets stay true, so the refusal is
    # the blend's, not a broken offset's.
    b = bytearray(cff2)
    b[vs_op_at:vs_op_at + 6] = b""
    write_otf(OUT / "1097-refuse-blend-no-vstore.otf", otf2_tables(curve, bytes(b)))
    print("1097-refuse-blend-no-vstore.otf: blend without a vstore")

    # 8. A charstring vsindex past the item count: S opens with 29 <1> 15;
    # the 1 becomes 5, past the store's two items.
    cff2, blend_layout = build_cff2(curve_order, blend_cs, [None], [None], 0,
                                    vstore=(2, [2, 1]))
    b = bytearray(cff2)
    charstrings_pos = blend_layout["charstrings"]
    count = struct.unpack(">I", b[charstrings_pos:charstrings_pos + 4])[0]
    osz = b[charstrings_pos + 4]
    data_start = charstrings_pos + 5 + osz * (count + 1)
    offs = [int.from_bytes(b[charstrings_pos + 5 + osz * i:
                               charstrings_pos + 5 + osz * (i + 1)], "big")
            for i in range(count + 1)]
    s_at = data_start + offs[4] - 1  # S is the fifth entry
    assert b[s_at:s_at + 4] == cs_int(1) + bytes([15]), b[s_at:s_at + 4].hex()
    b[s_at + 1:s_at + 3] = struct.pack(">h", 5)
    write_otf(OUT / "1097-refuse-vsindex-range.otf", otf2_tables(curve, bytes(b)))

    # 9. A blend whose stack cannot hold its operands: I's blend count 2
    # becomes 3 -- seven operands on the stack where ten are needed.
    b = bytearray(cff2)
    i_at = data_start + offs[2] - 1  # I is the third entry
    seq = cs_int(2) + bytes([16])
    at = b.find(seq, i_at)
    assert at > 0
    b[at] = 3
    write_otf(OUT / "1097-refuse-blend-underflow.otf", otf2_tables(curve, bytes(b)))
    print("1097-refuse-{vsindex-range,blend-underflow}.otf: blend arity")

    # 10-11. Operators CFF2 refuses: return (11) and abs (12 9), appended to
    # I's plain charstring (every other glyph intact).
    ret_cs = list(curve_cs)
    ret_cs[2] = curve_cs[2] + bytes([11])
    cff2, _ = build_cff2(curve_order, ret_cs, [None], [None], 0)
    write_otf(OUT / "1097-refuse-return.otf", otf2_tables(curve, cff2))
    abs_cs = list(curve_cs)
    abs_cs[2] = cs_int(2) + bytes([12, 9]) + curve_cs[2]
    cff2, _ = build_cff2(curve_order, abs_cs, [None], [None], 0)
    write_otf(OUT / "1097-refuse-esc-abs.otf", otf2_tables(curve, cff2))
    print("1097-refuse-{return,esc-abs}.otf: operators CFF2 refuses")

    # 12. The CharStrings INDEX not matching maxp: numGlyphs poked to 4.
    cff2, _ = build_cff2(curve_order, curve_cs, [None], [None], 0)
    poked = otf2_tables(curve, cff2)
    mp = bytearray(poked["maxp"])
    struct.pack_into(">H", mp, 4, 4)
    poked["maxp"] = bytes(mp)
    write_otf(OUT / "1097-refuse-count.otf", poked)
    print("1097-refuse-count.otf: maxp numGlyphs != CharStrings count")

    # 13. A Font DICT without a Private entry (refused in CFF2, even at
    # size 0): the one Font DICT -- Private only -- blanked inside the
    # FDArray INDEX's data.
    cff2, layout = build_cff2(curve_order, curve_cs, [None], [None], 0)
    b = bytearray(cff2)
    data_at = layout["fdarray_data"]
    b[data_at:data_at + 6] = b"\x00" * 6  # an empty dict (no Private)
    write_otf(OUT / "1097-refuse-fd-no-private.otf", otf2_tables(curve, bytes(b)))
    print("1097-refuse-fd-no-private.otf: Font DICT without Private")

    # 14. A minor version the format does not have.
    cff2, _ = build_cff2(curve_order, curve_cs, [None], [None], 0)
    b = bytearray(cff2)
    b[1] = 1
    write_otf(OUT / "1097-refuse-minor.otf", otf2_tables(curve, bytes(b)))
    print("1097-refuse-minor.otf: minor version 1")

    # --- The oracle: fontTools reads every face back, glyph by glyph, drawn
    # at the default coordinates. -------------------------------------------
    oracle = {}
    for name in ("1097-cff2-curve.otf", "1097-cff2-two-fd.otf", "1097-cff2-fmt4.otf",
                 "1097-cff2-blend.otf", "1097-cff2-ahem.otf", "1097-cff2-matrix.otf",
                 "1097-world-cff2-a.otf", "1097-world-cff2-b.otf"):
        oracle[name] = read_back_cff2(OUT / name)
    (OUT / "1097-cff2-oracle.json").write_text(json.dumps(oracle, indent=1))
    print(f"1097-cff2-oracle.json: {len(oracle)} faces")

    # --- The oracle grade, before the engine exists: the built faces'
    # bounds and advances equal the TrueType twin's, because the blend
    # deltas are zero at the default coordinates.
    twin_gs = curve.getGlyphSet()
    for name in ("1097-cff2-curve.otf", "1097-cff2-two-fd.otf", "1097-cff2-fmt4.otf",
                 "1097-cff2-blend.otf"):
        for gid, gname in enumerate(curve_order):
            pen = BoundsPen(twin_gs)
            twin_gs[gname].draw(pen)
            tb = pen.bounds if pen.bounds else (None, None, None, None)
            got = oracle[name]["glyphs"][gid]
            fb_ = (got["xMin"], got["yMin"], got["xMax"], got["yMax"])
            for a, b_ in zip(tb, fb_):
                if a is None or b_ is None:
                    assert a == b_, (name, gid, tb, fb_)
                else:
                    assert abs(a - b_) < 1e-3, (name, gid, tb, fb_)
            assert got["advance"] == curve["hmtx"][gname][0]
    print("oracle grade: curve/two-fd/fmt4/blend bounds and advances == the TrueType twin")


if __name__ == "__main__":
    main()
