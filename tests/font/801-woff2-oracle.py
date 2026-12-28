#!/usr/bin/env python3
"""The specification-defined WOFF 2.0 container decoder, readable.

    python3 tests/font/801-woff2-oracle.py FILE.woff2 [OUT.sfnt]
    python3 tests/font/801-woff2-oracle.py --self-test

Decodes a WOFF2 file to the canonical SFNT bytes, or refuses with the
conformance rule it broke. Written from the WOFF 2.0 format as its own test
suite states it (w3c/woff2-tests generators, the `#conform-*` requirements)
and as the reference decoder of the specification's editors and fontTools
4.69.1 both read it; those two implementations grade this one and never
supply its output. The reconstruction is canonical: glyph records are padded
to four-byte boundaries, table checksums and `head.checkSumAdjustment` are
recomputed, and the table data blocks follow the file's directory order
while the output directory is sorted by tag.

Out of scope, refused with a reason: TrueType collections (flavor `ttcf`)
and CFF/OTTO outlines (the container decodes them; the outline parser does
not take them). Metadata and private blocks are checked for placement and
size only; they are never inflated or interpreted.
"""

import struct
import sys

WOFF2_SIGNATURE = b"wOF2"
TTC_FLAVOR = b"ttcf"

KNOWN_TAGS = (
    b"cmap", b"head", b"hhea", b"hmtx", b"maxp", b"name", b"OS/2", b"post",
    b"cvt ", b"fpgm", b"glyf", b"loca", b"prep", b"CFF ", b"VORG", b"EBDT",
    b"EBLC", b"gasp", b"hdmx", b"kern", b"LTSH", b"PCLT", b"VDMX", b"vhea",
    b"vmtx", b"BASE", b"GDEF", b"GPOS", b"GSUB", b"EBSC", b"JSTF", b"MATH",
    b"CBDT", b"CBLC", b"COLR", b"CPAL", b"SVG ", b"sbix", b"acnt", b"avar",
    b"bdat", b"bloc", b"bsln", b"cvar", b"fdsc", b"feat", b"fmtx", b"fvar",
    b"gvar", b"hsty", b"just", b"lcar", b"mort", b"morx", b"opbd", b"prop",
    b"trak", b"Zapf", b"Silf", b"Glat", b"Gloc", b"Feat", b"Sill",
)
UNKNOWN_TAG_INDEX = 63

MAX_PLAUSIBLE_RATIO = 100.0
HEADER_SIZE = 48


class Woff2Error(Exception):
    """A refusal, carrying the conformance rule that was broken."""


def refuse(rule, detail=""):
    raise Woff2Error(f"{rule}{': ' + detail if detail else ''}")


class Cursor:
    """A bounds-checked big-endian byte reader."""

    def __init__(self, data, base=0, end=None):
        self.data = data
        self.pos = base
        self.end = len(data) if end is None else end

    def take(self, n):
        if n < 0 or self.pos + n > self.end:
            refuse("#conform-mustMatchUncompressedSize", "truncated data")
        out = self.data[self.pos:self.pos + n]
        self.pos += n
        return out

    def u8(self):
        return self.take(1)[0]

    def u16(self):
        return struct.unpack(">H", self.take(2))[0]

    def s16(self):
        return struct.unpack(">h", self.take(2))[0]

    def u32(self):
        return struct.unpack(">I", self.take(4))[0]

    def remaining(self):
        return self.end - self.pos


def read_255uint16(cur):
    """255UInt16: one to three bytes. All three encodings of a value are valid."""
    code = cur.u8()
    if code == 253:
        return cur.u16()
    if code == 254:
        return cur.u8() + 506
    if code == 255:
        return cur.u8() + 253
    return code


def read_base128(cur):
    """UIntBase128: at most five bytes, no leading 0x80, no value above 2^32-1."""
    result = 0
    for i in range(5):
        code = cur.u8()
        if i == 0 and code == 0x80:
            refuse("#conform-mustMatchUncompressedSize",
                   "UIntBase128 value must not start with leading zeros")
        if result & 0xFE000000:
            refuse("#conform-mustMatchUncompressedSize",
                   "UIntBase128 value exceeds 2^32-1")
        result = (result << 7) | (code & 0x7F)
        if (code & 0x80) == 0:
            return result
    refuse("#conform-mustMatchUncompressedSize",
           "UIntBase128-encoded sequence is longer than 5 bytes")


def round4(n):
    return (n + 3) & ~3


def with_sign(flag, baseval):
    return baseval if (flag & 1) else -baseval


class Table:
    def __init__(self, tag, flags, orig_length, transform_length, src_offset):
        self.tag = tag
        self.xform_version = (flags >> 6) & 3
        self.transformed = (
            self.xform_version != 3 if tag in (b"glyf", b"loca")
            else self.xform_version != 0
        )
        self.orig_length = orig_length
        self.transform_length = transform_length
        self.src_offset = src_offset


def parse_header(data):
    """WOFF2 header and the file-shape conformance rules."""
    if len(data) < HEADER_SIZE:
        refuse("#conform-magicNumber", "not enough data for a WOFF2 header")
    cur = Cursor(data)
    if cur.take(4) != WOFF2_SIGNATURE:
        refuse("#conform-magicNumber", "bad signature")
    flavor = cur.take(4)
    length = cur.u32()
    if length != len(data):
        refuse("#conform-mustMatchUncompressedSize",
               "reported 'length' doesn't match the actual file size")
    num_tables = cur.u16()
    if num_tables == 0:
        refuse("#conform-mustMatchUncompressedSize", "numTables is zero")
    reserved = cur.u16()
    if reserved != 0:
        refuse("#conform-mustMatchUncompressedSize",
               "the reserved field must be zero")
    total_sfnt_size = cur.u32()
    total_compressed_size = cur.u32()
    cur.take(4)  # major/minor version: informational
    meta_offset, meta_length, meta_orig_length = cur.u32(), cur.u32(), cur.u32()
    priv_offset, priv_length = cur.u32(), cur.u32()
    return (flavor, num_tables, total_sfnt_size, total_compressed_size,
            meta_offset, meta_length, meta_orig_length, priv_offset,
            priv_length, cur.pos)


def parse_directory(data, cur, num_tables):
    """Table directory: tag codes, transform versions, Base128 lengths."""
    tables = []
    src_offset = 0
    for _ in range(num_tables):
        flag_byte = cur.u8()
        code = flag_byte & 0x3F
        if code == UNKNOWN_TAG_INDEX:
            tag = cur.take(4)
        else:
            tag = KNOWN_TAGS[code]
        orig_length = read_base128(cur)
        table = Table(tag, flag_byte, orig_length, orig_length, src_offset)
        if table.transformed:
            table.transform_length = read_base128(cur)
        if table.tag == b"loca" and table.transformed and table.transform_length != 0:
            refuse("#conform-transformedLocaMustBeZero",
                   "the transformLength of the 'loca' table must be 0")
        src_offset += table.transform_length
        if src_offset > 0xFFFFFFFF:
            refuse("#conform-mustMatchUncompressedSize", "table data overflows")
        tables.append(table)
    if any(t.tag == b"loca" for t in tables) != any(t.tag == b"glyf" for t in tables):
        refuse("#conform-transformedLocaMustAccompanyGlyf",
               "cannot have just one of glyf/loca")
    glyf = next((t for t in tables if t.tag == b"glyf"), None)
    loca = next((t for t in tables if t.tag == b"loca"), None)
    if glyf and loca and glyf.transformed != loca.transformed:
        refuse("#conform-transformedLocaMustAccompanyGlyf",
               "cannot transform just one of glyf/loca")
    return tables, src_offset


def check_zero_padding(data, start, end, what):
    """Padding after a data block must be null bytes."""
    if any(data[start:end]):
        refuse("#conform-mustMatchUncompressedSize",
               f"the {what} block is not padded with null bytes")


def check_file_shape(data, compressed_end, meta, priv):
    """The data blocks must sit immediately after one another, 4-byte padded,
    and every block's padding must be null bytes."""
    file_length = len(data)
    meta_offset, meta_length, meta_orig_length = meta
    priv_offset, priv_length = priv
    src = round4(compressed_end)
    if src > file_length:
        refuse("#conform-mustMatchUncompressedSize", "compressed data runs past the file")
    check_zero_padding(data, compressed_end, min(src, file_length), "compressed data")
    if meta_offset:
        if meta_offset != src or meta_offset >= file_length or \
                file_length - meta_offset < meta_length:
            refuse("#conform-mustMatchUncompressedSize",
                   "metadata block is misplaced or truncated")
        if meta_length and not meta_orig_length:
            refuse("#conform-mustMatchUncompressedSize",
                   "metaLength without metaOrigLength")
        # The metadata stream is never inflated or interpreted: its content
        # rules (compression well-formedness, metaOrigLength exactness, XML
        # well-formedness, encoding and schema) are the display layer's and
        # are out of scope here, as for WOFF 1 in Phase 652.
        end = meta_offset + meta_length
        if priv_offset:
            # metadata is padded to four bytes when private data follows
            check_zero_padding(data, end, min(round4(end), file_length), "metadata")
            src = round4(end)
        else:
            # #conform-metadata-noprivatepad: with nothing after it the
            # metadata block is not padded, and ends the file
            if end != file_length:
                refuse("#conform-mustMatchUncompressedSize",
                       "the metadata block is padded without private data")
            return
    elif meta_length or meta_orig_length:
        refuse("#conform-mustMatchUncompressedSize",
               "metadata lengths without metaOffset")
    if priv_offset:
        if priv_offset != src or priv_offset >= file_length or \
                file_length - priv_offset < priv_length:
            refuse("#conform-mustMatchUncompressedSize",
                   "private block is misplaced or truncated")
        end = priv_offset + priv_length
        check_zero_padding(data, end, min(round4(end), file_length), "private data")
        src = round4(end)
    elif priv_length:
        refuse("#conform-mustMatchUncompressedSize",
               "privLength without privOffset")
    if src != round4(file_length):
        refuse("#conform-mustMatchUncompressedSize",
               "extraneous data between or after the data blocks")


def brotli_decompress(data, expected_size):
    import brotli
    try:
        out = brotli.decompress(data)
    except Exception:
        refuse("#conform-mustMatchUncompressedSize", "Brotli stream does not decompress")
    if len(out) != expected_size:
        refuse("#conform-mustMatchUncompressedSize",
               f"decompressed size {len(out)} != expected {expected_size}")
    return out


# --- transformed 'glyf' reconstruction -------------------------------------

def triplet_decode(flags_bytes, glyph_cur, n_points):
    """The triplet encoding of point deltas (WOFF2 5.1.1)."""
    points = []
    x = y = 0
    for i in range(n_points):
        flag = flags_bytes[i]
        on_curve = not (flag >> 7)
        flag &= 0x7F
        if flag < 84:
            n_bytes = 1
        elif flag < 120:
            n_bytes = 2
        elif flag < 124:
            n_bytes = 3
        else:
            n_bytes = 4
        raw = glyph_cur.take(n_bytes)
        if flag < 10:
            dx = 0
            dy = with_sign(flag, ((flag & 14) << 7) + raw[0])
        elif flag < 20:
            dx = with_sign(flag, (((flag - 10) & 14) << 7) + raw[0])
            dy = 0
        elif flag < 84:
            b0 = flag - 20
            dx = with_sign(flag, 1 + (b0 & 0x30) + (raw[0] >> 4))
            dy = with_sign(flag >> 1, 1 + ((b0 & 0x0C) << 2) + (raw[0] & 0x0F))
        elif flag < 120:
            b0 = flag - 84
            dx = with_sign(flag, 1 + ((b0 // 12) << 8) + raw[0])
            dy = with_sign(flag >> 1, 1 + (((b0 % 12) >> 2) << 8) + raw[1])
        elif flag < 124:
            b2 = raw[1]
            dx = with_sign(flag, (raw[0] << 4) + (b2 >> 4))
            dy = with_sign(flag >> 1, ((b2 & 0x0F) << 8) + raw[2])
        else:
            dx = with_sign(flag, (raw[0] << 8) + raw[1])
            dy = with_sign(flag >> 1, (raw[2] << 8) + raw[3])
        x += dx
        y += dy
        if not (-0x80000000 <= x <= 0x7FFFFFFF and -0x80000000 <= y <= 0x7FFFFFFF):
            refuse("#conform-mustMatchUncompressedSize", "point coordinate overflows")
        points.append((x, y, on_curve))
    return points


def encode_simple_glyph(points, end_pts, instructions, has_overlap_bit):
    """points: [(x, y, on_curve)]; end_pts: last point index per contour."""
    n_contours = len(end_pts)
    out = bytearray()
    out += struct.pack(">h", n_contours)
    # bbox of the points (the caller replaces it with the explicit bbox when
    # the transformed stream carried one)
    xs = [p[0] for p in points] or [0]
    ys = [p[1] for p in points] or [0]
    out += struct.pack(">hhhh", min(xs), min(ys), max(xs), max(ys))
    for ep in end_pts:
        out += struct.pack(">H", ep)
    out += struct.pack(">H", len(instructions))
    out += instructions
    # flags with repeat encoding, then x deltas, then y deltas
    flags = bytearray()
    x_bytes = bytearray()
    y_bytes = bytearray()
    last_flag = -1
    repeat = 0
    last_x = last_y = 0
    for i, (x, y, on_curve) in enumerate(points):
        flag = 1 if on_curve else 0
        if has_overlap_bit and i == 0:
            flag |= 0x40  # overlapSimple
        dx = x - last_x
        dy = y - last_y
        if dx == 0:
            flag |= 0x10
        elif -256 <= dx <= 255:
            flag |= 0x02 | (0x10 if dx > 0 else 0)
            x_bytes += struct.pack(">B", abs(dx))
        else:
            x_bytes += struct.pack(">h", dx)
        if dy == 0:
            flag |= 0x20
        elif -256 <= dy <= 255:
            flag |= 0x04 | (0x20 if dy > 0 else 0)
            y_bytes += struct.pack(">B", abs(dy))
        else:
            y_bytes += struct.pack(">h", dy)
        if flag == last_flag and repeat != 255:
            flags[-1] |= 0x08
            repeat += 1
        else:
            if repeat != 0:
                flags.append(repeat)
                repeat = 0
            flags.append(flag)
        last_x, last_y, last_flag = x, y, flag
    if repeat != 0:
        flags.append(repeat)
    out += flags + x_bytes + y_bytes
    return bytes(out)


def reconstruct_glyf(block, num_glyphs_hint):
    """Transformed glyf -> (glyf_bytes, loca_values, x_mins, num_glyphs)."""
    cur = Cursor(block)
    version = cur.u16()
    option_flags = cur.u16()
    num_glyphs = cur.u16()
    index_format = cur.u16()
    if num_glyphs_hint is not None and num_glyphs != num_glyphs_hint:
        refuse("#conform-mustRejectLoca",
               "numGlyphs disagrees with maxp")
    if index_format not in (0, 1):
        refuse("#conform-mustRejectLoca", "indexFormat must be 0 or 1")
    # loca origLength is checked by the caller against (2 or 4) * (n + 1)
    sizes = [cur.u32() for _ in range(7)]
    header_end = cur.pos
    total = header_end + sum(sizes)
    has_overlap_bitmap = bool(option_flags & 1)
    overlap_size = (num_glyphs + 7) >> 3 if has_overlap_bitmap else 0
    if total + overlap_size != len(block):
        refuse("#conform-mustMatchUncompressedSize",
               "transformed glyf stream sizes do not fill the block")
    streams = []
    pos = header_end
    for s in sizes:
        streams.append(Cursor(block, pos, pos + s))
        pos += s
    n_contour_cur, n_points_cur, flag_cur, glyph_cur, composite_cur, bbox_cur, instr_cur = streams
    overlap_bitmap = block[pos:pos + overlap_size]

    bbox_bitmap_size = ((num_glyphs + 31) >> 5) << 2
    bbox_bitmap = bbox_cur.take(bbox_bitmap_size)

    glyph_records = []
    x_mins = []
    for i in range(num_glyphs):
        have_bbox = bool(bbox_bitmap[i >> 3] & (0x80 >> (i & 7)))
        n_contours = struct.unpack(">h", n_contour_cur.take(2))[0]
        if n_contours == -1:  # composite
            if not have_bbox:
                refuse("#conform-mustHaveCompositeBBox",
                       "composite glyph without an explicit bbox")
            bbox = bbox_cur.take(8)
            rec = bytearray(struct.pack(">h", -1))
            rec += bbox
            # composite records: walk the component chain
            more = True
            have_instructions = False
            while more:
                flags = composite_cur.u16()
                glyph_index = composite_cur.u16()
                rec += struct.pack(">HH", flags, glyph_index)
                more = bool(flags & 0x20)
                if not more:
                    have_instructions = bool(flags & 0x100)
                arg_size = 4 if (flags & 0x01) else 2
                rec += composite_cur.take(arg_size)
                if flags & 0x08:
                    rec += composite_cur.take(2)
                elif flags & 0x40:
                    rec += composite_cur.take(4)
                elif flags & 0x80:
                    rec += composite_cur.take(8)
            if have_instructions:
                instr_len = read_255uint16(glyph_cur)
                rec += struct.pack(">H", instr_len)
                rec += instr_cur.take(instr_len)
            glyph_records.append(bytes(rec))
            x_mins.append(struct.unpack(">h", bbox[:2])[0])
        elif n_contours > 0:  # simple
            end_pts = []
            total_points = 0
            for _ in range(n_contours):
                n = read_255uint16(n_points_cur)
                total_points += n
                end_pts.append(total_points - 1)
            if total_points >= (1 << 27):
                refuse("#conform-mustMatchUncompressedSize", "too many points")
            flag_bytes = flag_cur.take(total_points)
            points = triplet_decode(flag_bytes, glyph_cur, total_points)
            instr_len = read_255uint16(glyph_cur)
            if instr_len >= (1 << 30):
                refuse("#conform-mustMatchUncompressedSize", "instructions too long")
            instructions = instr_cur.take(instr_len)
            has_overlap = has_overlap_bitmap and bool(overlap_bitmap[i >> 3] & (0x80 >> (i & 7)))
            rec = bytearray(encode_simple_glyph(points, end_pts, instructions, has_overlap))
            if have_bbox:
                rec[2:10] = bbox_cur.take(8)
            glyph_records.append(bytes(rec))
            x_mins.append(struct.unpack(">h", rec[2:4])[0])
        else:  # empty
            if have_bbox:
                refuse("#conform-mustMatchUncompressedSize",
                       "empty glyph has a bbox")
            glyph_records.append(b"")
            x_mins.append(0)

    # assemble glyf with four-byte glyph padding and loca offsets
    glyf = bytearray()
    loca = []
    for rec in glyph_records:
        loca.append(len(glyf))
        glyf += rec
        pad = (-len(glyf)) & 3
        glyf += b"\0" * pad
    loca.append(len(glyf))
    return bytes(glyf), loca, x_mins, num_glyphs, index_format


def reconstruct_hmtx(block, num_glyphs, num_hmetrics, x_mins):
    cur = Cursor(block)
    flags = cur.u8()
    if flags & 0xFC:
        refuse("#conform-reservedFlagsMustBeZero",
               "bits 2-7 of the transformed hmtx flags must be zero")
    has_lsb = (flags & 1) == 0
    has_trailing_lsb = (flags & 2) == 0
    if has_lsb and has_trailing_lsb:
        refuse("#conform-transformFlagsMustBeSet",
               "transformed hmtx omits nothing")
    if num_hmetrics > num_glyphs or num_hmetrics < 1:
        refuse("#conform-mustMatchUncompressedSize",
               "numberOfHMetrics out of range")
    advances = [cur.u16() for _ in range(num_hmetrics)]
    lsbs = []
    for i in range(num_hmetrics):
        lsbs.append(cur.s16() if has_lsb else x_mins[i])
    for i in range(num_hmetrics, num_glyphs):
        lsbs.append(cur.s16() if has_trailing_lsb else x_mins[i])
    if cur.remaining():
        refuse("#conform-mustMatchUncompressedSize",
               "trailing bytes in the transformed hmtx data")
    out = bytearray()
    for i in range(num_glyphs):
        if i < num_hmetrics:
            out += struct.pack(">H", advances[i])
        out += struct.pack(">h", lsbs[i])
    return bytes(out)


def ulong_sum(data):
    data = data + b"\0" * ((-len(data)) & 3)
    total = 0
    for i in range(0, len(data), 4):
        total = (total + struct.unpack(">I", data[i:i + 4])[0]) & 0xFFFFFFFF
    return total


def assemble_sfnt(flavor, ordered_tables, head_index_format=None):
    """The canonical SFNT: directory sorted by tag, data blocks in the given
    order, four-byte padding, checksums and head.checkSumAdjustment."""
    num_tables = len(ordered_tables)
    max_pow2 = 0
    while (1 << (max_pow2 + 1)) <= num_tables:
        max_pow2 += 1
    search_range = (1 << max_pow2) << 4
    entry_selector = max_pow2
    range_shift = (num_tables << 4) - search_range

    header = struct.pack(">IHHHH", struct.unpack(">I", flavor)[0], num_tables,
                         search_range, entry_selector, range_shift)
    sorted_entries = sorted(ordered_tables, key=lambda t: t[0])
    dir_size = 12 + 16 * num_tables
    # data blocks follow in the given order
    blocks = []
    offset = dir_size
    placed = {}
    for tag, data in ordered_tables:
        placed[tag] = (offset, len(data))
        blocks.append(data)
        offset += round4(len(data))
    out = bytearray(header)
    for tag, _ in sorted_entries:
        off, length = placed[tag]
        out += struct.pack(">4sIII", tag, ulong_sum(data_of(ordered_tables, tag)),
                           off, length)
    for data in blocks:
        out += data
        out += b"\0" * ((-len(data)) & 3)
    # head.checkSumAdjustment = 0xB1B0AFBA - sum of the whole file
    head = placed.get(b"head")
    if head and head[1] >= 12:
        adj_off = head[0] + 8
        struct.pack_into(">I", out, adj_off, 0)
        total = ulong_sum(bytes(out))
        struct.pack_into(">I", out, adj_off, (0xB1B0AFBA - total) & 0xFFFFFFFF)
    return bytes(out)


def data_of(ordered_tables, tag):
    for t, d in ordered_tables:
        if t == tag:
            return d
    raise KeyError(tag)


def x_mins_from_glyf_block(glyf_block, loca_block, num_glyphs, index_format):
    """Read each glyph record's xMin from untransformed glyf/loca bytes."""
    if index_format == 0:
        if len(loca_block) < 2 * (num_glyphs + 1):
            refuse("#conform-mustRejectLoca", "loca too short")
        offs = [2 * struct.unpack(">H", loca_block[2 * i:2 * i + 2])[0]
                for i in range(num_glyphs + 1)]
    else:
        if len(loca_block) < 4 * (num_glyphs + 1):
            refuse("#conform-mustRejectLoca", "loca too short")
        offs = [struct.unpack(">I", loca_block[4 * i:4 * i + 4])[0]
                for i in range(num_glyphs + 1)]
    x_mins = []
    for i in range(num_glyphs):
        if offs[i] == offs[i + 1]:
            x_mins.append(0)  # empty glyph record
            continue
        if offs[i] + 4 > len(glyf_block) or offs[i + 1] < offs[i]:
            refuse("#conform-mustRejectLoca", "loca offsets out of range")
        x_mins.append(struct.unpack(">h", glyf_block[offs[i] + 2:offs[i] + 4])[0])
    return x_mins


def decode_woff2(data):
    """Decode to canonical SFNT bytes, or raise Woff2Error with the rule."""
    (flavor, num_tables, total_sfnt_size, total_compressed_size,
     meta_offset, meta_length, meta_orig_length, priv_offset,
     priv_length, dir_end) = parse_header(data)
    if flavor == TTC_FLAVOR:
        refuse("#conform-mustMatchUncompressedSize",
               "TrueType collections are out of scope for this decoder")
    cur = Cursor(data, dir_end)
    tables, uncompressed_size = parse_directory(data, cur, num_tables)
    compressed_end = cur.pos + total_compressed_size
    check_file_shape(data, compressed_end,
                     (meta_offset, meta_length, meta_orig_length),
                     (priv_offset, priv_length))
    if uncompressed_size < 1:
        refuse("#conform-mustMatchUncompressedSize", "no table data")
    ratio = uncompressed_size / max(len(data), 1)
    if ratio > MAX_PLAUSIBLE_RATIO:
        refuse("#conform-mustMatchUncompressedSize",
               f"implausible compression ratio {ratio:.1f}")
    stream = brotli_decompress(data[cur.pos:compressed_end], uncompressed_size)

    def block_of(t):
        return stream[t.src_offset:t.src_offset + t.transform_length]

    by_tag = {}
    for t in tables:
        if t.tag in by_tag:
            refuse("#conform-mustMatchUncompressedSize", "duplicate table tag")
        by_tag[t.tag] = t

    # the flavor must describe the outlines the file actually carries
    if flavor == b"OTTO":
        if b"CFF " not in by_tag or b"glyf" in by_tag:
            refuse("#conform-mustMatchUncompressedSize",
                   "OTTO flavor without CFF outlines")
    elif flavor in (b"\x00\x01\x00\x00", b"true"):
        if b"glyf" not in by_tag or b"CFF " in by_tag:
            refuse("#conform-mustMatchUncompressedSize",
                   "TrueType flavor without glyf outlines")

    # whatever the directory order, gather what the transforms depend on first
    num_hmetrics = None
    if b"hhea" in by_tag:
        block = block_of(by_tag[b"hhea"])
        if len(block) < 36:
            refuse("#conform-mustMatchUncompressedSize", "hhea too short")
        num_hmetrics = struct.unpack(">H", block[34:36])[0]
    num_glyphs = None
    if b"maxp" in by_tag:
        block = block_of(by_tag[b"maxp"])
        if len(block) < 6:
            refuse("#conform-mustMatchUncompressedSize", "maxp too short")
        num_glyphs = struct.unpack(">H", block[4:6])[0]

    reconstructed = {}
    glyf_result = None
    if b"glyf" in by_tag and by_tag[b"glyf"].transformed:
        glyf_result = reconstruct_glyf(block_of(by_tag[b"glyf"]), num_glyphs)
        glyf_bytes, loca_values, x_mins, ng, index_format = glyf_result
        if b"loca" in by_tag:
            expected = (4 if index_format else 2) * (ng + 1)
            if by_tag[b"loca"].orig_length != expected:
                refuse("#conform-mustRejectLoca",
                       "loca origLength does not match indexFormat and numGlyphs")
            if index_format:
                loca_bytes = b"".join(struct.pack(">I", v) for v in loca_values)
            else:
                loca_bytes = b"".join(struct.pack(">H", v >> 1) for v in loca_values)
            reconstructed[b"loca"] = loca_bytes
        reconstructed[b"glyf"] = glyf_bytes

    x_mins = glyf_result[2] if glyf_result else None
    for t in tables:
        if t.tag in reconstructed:
            continue
        block = block_of(t)
        if t.transformed:
            if t.tag == b"hmtx":
                ng = glyf_result[3] if glyf_result else num_glyphs
                if ng is None or num_hmetrics is None:
                    refuse("#conform-mustMatchUncompressedSize",
                           "transformed hmtx without maxp/hhea")
                if b"glyf" not in by_tag:
                    refuse("#conform-mustMatchUncompressedSize",
                           "transformed hmtx without glyf")
                if x_mins is None:
                    head_block = block_of(by_tag[b"head"]) if b"head" in by_tag else b""
                    index_format = (struct.unpack(">h", head_block[50:52])[0]
                                    if len(head_block) >= 52 else 0)
                    x_mins = x_mins_from_glyf_block(
                        block_of(by_tag[b"glyf"]), block_of(by_tag[b"loca"]),
                        ng, index_format)
                reconstructed[t.tag] = reconstruct_hmtx(
                    block, ng, num_hmetrics, x_mins)
            else:
                refuse("#conform-mustMatchUncompressedSize",
                       f"transform for table {t.tag!r} is unknown")
        else:
            if t.tag == b"head":
                if t.transform_length < 12:
                    refuse("#conform-mustMatchUncompressedSize", "head too short")
                block = block[:8] + b"\0\0\0\0" + block[12:]
            reconstructed[t.tag] = block

    # canonical layout: the blocks follow the file's directory order, except
    # that a transformed glyf emits its loca right after it (the reference
    # decoder writes loca inside the glyf reconstruction)
    move_loca = (b"glyf" in by_tag and by_tag[b"glyf"].transformed)
    ordered = []
    for t in tables:
        if t.tag == b"loca" and move_loca:
            continue
        ordered.append((t.tag, reconstructed[t.tag]))
        if t.tag == b"glyf" and move_loca and b"loca" in reconstructed:
            ordered.append((b"loca", reconstructed[b"loca"]))
    return assemble_sfnt(flavor, ordered)


def main():
    args = sys.argv[1:]
    if args and args[0] == "--self-test":
        from self_check import run_self_test
        sys.exit(run_self_test())
    if not args:
        print(__doc__)
        return 2
    with open(args[0], "rb") as f:
        data = f.read()
    try:
        sfnt = decode_woff2(data)
    except Woff2Error as e:
        print(f"refused: {e}")
        return 1
    if len(args) > 1:
        with open(args[1], "wb") as f:
            f.write(sfnt)
    print(f"{len(data)} -> {len(sfnt)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
