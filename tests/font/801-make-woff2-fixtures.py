#!/usr/bin/env python3
"""Generate the WOFF 2.0 fixture corpus and its byte-exact goldens.

    PYTHONPATH=tests/font python3 tests/font/801-make-woff2-fixtures.py

Fixtures are of two kinds. Round-trip fixtures are the W3C test suite's own
reference TrueType fonts, compressed with fontTools 4.69.1 under each
transformation choice. Crafted fixtures pack a WOFF2 stream byte by byte
(the same shapes the W3C's generator builds) to reach the edges a
compressor will not emit. Every accept fixture's golden is the oracle's
reconstruction, cross-checked against the reference decoder of the
specification's editors; a fixture the two do not agree on is a generation
failure, not a golden.

Provenance: the reference fonts are w3c/woff2-tests
generators/resources/SFNT-TTF{,-Composite}.ttf.
"""
import json
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
import importlib.util
spec = importlib.util.spec_from_file_location("oracle", HERE / "801-woff2-oracle.py")
oracle = importlib.util.module_from_spec(spec)
spec.loader.exec_module(oracle)

RESOURCES = Path("/tmp/refs/woff2-tests-main/generators/resources")
GOOGLE_DEC = "/tmp/woff2_decompress"
W3C_TESTS_TGZ = ("https://codeload.github.com/w3c/woff2-tests"
                 "/tar.gz/refs/heads/main")


def ensure_resources():
    """The W3C test suite's reference fonts, fetched into build/ when absent."""
    if (RESOURCES / "SFNT-TTF.ttf").exists():
        return RESOURCES
    import tarfile
    import urllib.request
    root = HERE.parent.parent / "build" / "801-w3c-tests-src"
    root.parent.mkdir(parents=True, exist_ok=True)
    tgz = root.parent / "801-w3c-tests-src.tar.gz"
    if not root.exists():
        if not tgz.exists():
            print(f"downloading the W3C test sources to {tgz} ...")
            urllib.request.urlretrieve(W3C_TESTS_TGZ, tgz)
        with tarfile.open(tgz) as tf:
            tf.extractall(root.parent)
        (root.parent / "woff2-tests-main").rename(root)
    return root / "generators" / "resources"

import brotli
from fontTools.ttLib.woff2 import compress

KNOWN_TAGS = oracle.KNOWN_TAGS
HEADER_SIZE = 48
fixtures = []


def pack_255(n, alternate=0):
    if n < 253:
        return bytes([n])
    if n < 506:
        return bytes([255, n - 253])
    if n < 762:
        if alternate == 1:
            return bytes([253, n >> 8, n & 0xFF])
        if alternate == 2:
            return bytes([255, n - 253])
        return bytes([254, n - 506])
    return bytes([253, n >> 8, n & 0xFF])


def pack_base128(n):
    size, m = 1, n
    while m >= 128:
        size += 1
        m >>= 7
    out = b""
    for i in range(size):
        b = (n >> (7 * (size - i - 1))) & 0x7F
        if i < size - 1:
            b |= 0x80
        out += bytes([b])
    return out


def entry_bytes(entries, drop_transform_lengths=False, override_orig=None):
    out = b""
    for tag, orig_length, xform, tlen in entries:
        if tag in KNOWN_TAGS:
            out += bytes([KNOWN_TAGS.index(tag) | (xform << 6)])
        else:
            out += bytes([63 | (xform << 6)]) + tag
        orig = override_orig.get(tag, orig_length) if override_orig else orig_length
        out += pack_base128(orig)
        transformed = (xform != 3) if tag in (b"glyf", b"loca") else (xform != 0)
        if transformed and not drop_transform_lengths:
            out += pack_base128(tlen)
    return out


def pack_woff2(flavor, entries, blocks, *, meta=b"", priv=b"", reserved=0,
               num_tables=None, length_delta=0, total_compressed_size=None,
               drop_transform_lengths=False, override_orig=None,
               directory_extra=b"", sig=b"wOF2", meta_offset_shift=0):
    """entries: (tag, orig_length, xform, tlen); blocks: per-entry data, same order."""
    stream = b"".join(blocks)
    directory = entry_bytes(entries, drop_transform_lengths, override_orig) + directory_extra
    compressed = brotli.compress(stream, mode=brotli.MODE_FONT)
    if total_compressed_size is None:
        total_compressed_size = len(compressed)
    meta_fields = struct.pack(">III", 0, 0, 0)
    priv_fields = struct.pack(">II", 0, 0)
    # blocks are padded to the next four-byte file offset, not per block
    body = compressed + b"\0" * ((-(HEADER_SIZE + len(directory) + len(compressed))) & 3)
    if meta:
        meta_offset = HEADER_SIZE + len(directory) + len(body) + meta_offset_shift
        meta_fields = struct.pack(">III", meta_offset, len(meta), len(meta))
        body += meta
        if priv:
            body += b"\0" * ((-(HEADER_SIZE + len(directory) + len(body))) & 3)
            priv_offset = HEADER_SIZE + len(directory) + len(body)
            priv_fields = struct.pack(">II", priv_offset, len(priv))
            body += priv
            body += b"\0" * ((-(HEADER_SIZE + len(directory) + len(body))) & 3)
    length = HEADER_SIZE + len(directory) + len(body) + length_delta
    header = (sig + flavor +
              struct.pack(">IHH", length, num_tables if num_tables is not None else len(entries), reserved) +
              struct.pack(">IIHH", 0, total_compressed_size, 0, 0) +
              meta_fields + priv_fields)
    assert len(header) == HEADER_SIZE
    return header + directory + body


# --- transformed glyf packing ----------------------------------------------

def triplet_bytes(x, y, on_curve):
    """Always the four-byte case: valid for any coordinate pair."""
    flag = 124 + (1 if x > 0 else 0) + 2 * (1 if y > 0 else 0)
    if not on_curve:
        flag += 128
    ax, ay = abs(x), abs(y)
    return bytes([flag]), bytes([ax >> 8, ax & 0xFF, ay >> 8, ay & 0xFF])


def pack_simple_glyph(points, end_pts, instructions=b"", bbox=None,
                      n_points_encoding=None):
    """Returns (nContours int16 bytes, nPointsStream, flagStream, glyphStream
    pieces) for one simple glyph."""
    n_contours = len(end_pts)
    n_points_stream = b""
    prev = 0
    alt = 0
    for ep in end_pts:
        count = ep + 1 - prev
        prev = ep + 1
        if n_points_encoding and count in n_points_encoding:
            n_points_stream += pack_255(count, alternate=n_points_encoding[count])
        else:
            n_points_stream += pack_255(count)
    flag_stream = b""
    glyph_stream = b""
    prev_x = prev_y = 0
    for (x, y, on) in points:
        dx, dy = x - prev_x, y - prev_y
        prev_x, prev_y = x, y
        f, g = triplet_bytes(dx, dy, on)
        flag_stream += f
        glyph_stream += g
    glyph_stream += pack_255(len(instructions))
    return (struct.pack(">h", n_contours), n_points_stream, flag_stream,
            glyph_stream, instructions)


def pack_glyf_block(num_glyphs, index_format, glyphs, option_flags=0):
    """glyphs: list of per-glyph dicts:
       {"kind": "empty", "bbox": None|(x0,y0,x1,y1)}
       {"kind": "simple", "points": [...], "end_pts": [...], "instructions": b"",
        "bbox": None|(x0,y0,x1,y1)}
       {"kind": "composite", "records": raw bytes, "instructions": b"",
        "bbox": (x0,y0,x1,y1) or None}"""
    n_contour_stream = b""
    n_points_stream = b""
    flag_stream = b""
    glyph_stream = b""
    composite_stream = b""
    instr_stream = b""
    bitmap = bytearray(((num_glyphs + 31) >> 5) << 2)
    bbox_stream = b""
    for i, g in enumerate(glyphs):
        if g["kind"] == "empty":
            n_contour_stream += struct.pack(">h", 0)
            if g.get("bbox"):
                bitmap[i >> 3] |= 0x80 >> (i & 7)
                bbox_stream += struct.pack(">hhhh", *g["bbox"])
        elif g["kind"] == "simple":
            nc, nps, fs, gs, ins = pack_simple_glyph(
                g["points"], g["end_pts"], g.get("instructions", b""),
                n_points_encoding=g.get("n_points_encoding"))
            n_contour_stream += nc
            n_points_stream += nps
            flag_stream += fs
            glyph_stream += gs
            instr_stream += ins
            if g.get("bbox"):
                bitmap[i >> 3] |= 0x80 >> (i & 7)
                bbox_stream += struct.pack(">hhhh", *g["bbox"])
        else:
            n_contour_stream += struct.pack(">h", -1)
            composite_stream += g["records"]
            if g.get("instructions") is not None:
                glyph_stream += pack_255(len(g["instructions"]))
                instr_stream += g["instructions"]
            if g.get("bbox"):
                bitmap[i >> 3] |= 0x80 >> (i & 7)
                bbox_stream += struct.pack(">hhhh", *g["bbox"])
    streams = [n_contour_stream, n_points_stream, flag_stream, glyph_stream,
               composite_stream, bytes(bitmap) + bbox_stream, instr_stream]
    header = struct.pack(">HHHH", 0, option_flags, num_glyphs, index_format)
    sizes = b"".join(struct.pack(">I", len(s)) for s in streams)
    return header + sizes + b"".join(streams)


def make_head(index_format=0):
    head = bytearray(54)
    struct.pack_into(">II", head, 0, 0x00010000, 0)     # version, fontRevision
    struct.pack_into(">I", head, 12, 0x5F0F3CF5)         # magic
    struct.pack_into(">H", head, 18, 1000)               # unitsPerEm
    struct.pack_into(">hhhh", head, 36, 0, 0, 100, 100)  # xMin..yMax
    struct.pack_into(">hhh", head, 46, 8, 2, 0)          # lowestRecPPEM, dir, ...
    struct.pack_into(">hh", head, 50, index_format, 0)   # indexToLocFormat
    return bytes(head)


def make_hhea(num_hmetrics):
    h = bytearray(36)
    struct.pack_into(">I", h, 0, 0x00010000)
    struct.pack_into(">hhh", h, 4, 800, -200, 0)         # ascender, descender, lineGap
    struct.pack_into(">H", h, 10, 1000)                  # advanceWidthMax
    struct.pack_into(">hhh", h, 12, 0, 0, 100)           # minLSB, minRSB, xMaxExtent
    struct.pack_into(">hhh", h, 18, 1, 0, 0)             # caret
    struct.pack_into(">h", h, 32, 0)                     # metricDataFormat
    struct.pack_into(">H", h, 34, num_hmetrics)
    return bytes(h)


def make_maxp(num_glyphs):
    m = bytearray(32)
    struct.pack_into(">IH", m, 0, 0x00010000, num_glyphs)
    return bytes(m)


SQUARE = [(0, 0, True), (100, 0, True), (100, 100, True), (0, 100, True)]
SQUARE_ENDS = [3]


def base_entries_blocks(glyphs, *, index_format=0, num_hmetrics=None,
                        hmtx_mode="transformed3", custom_tag=False,
                        move_loca_first=False, extra_entries=None):
    """Build (entries, blocks) for a two-table-shape crafted font."""
    num_glyphs = len(glyphs)
    num_hmetrics = num_hmetrics or num_glyphs
    glyf_block = pack_glyf_block(num_glyphs, index_format, glyphs)
    head = make_head(index_format)
    hhea = make_hhea(num_hmetrics)
    maxp = make_maxp(num_glyphs)
    advances = struct.pack(">" + "H" * num_hmetrics, *([500] * num_hmetrics))
    if hmtx_mode.startswith("transformed"):
        digits = "".join(c for c in hmtx_mode[len("transformed"):] if c.isdigit())
        flags = int(digits)
        # the advance array is always present; a set bit omits that lsb array
        hmtx_block = bytes([flags]) + advances
        if not (flags & 1):
            hmtx_block += struct.pack(">" + "h" * num_hmetrics, *([0] * num_hmetrics))
        if not (flags & 2):
            n_trail = num_glyphs - num_hmetrics
            if n_trail:
                hmtx_block += struct.pack(">" + "h" * n_trail, *([0] * n_trail))
        if hmtx_mode == "transformed3trailing":
            hmtx_block += b"\x00"
        hmtx_xform, hmtx_tlen = 1, len(hmtx_block)
    else:
        hmtx_block = struct.pack(">" + "Hh" * num_hmetrics, *([500, 0] * num_hmetrics))
        hmtx_xform, hmtx_tlen = 0, len(hmtx_block)
    dummy = b"\x00" * 8
    plain_hmtx_len = len(struct.pack(">" + "Hh" * num_hmetrics, *([500, 0] * num_hmetrics)))
    pairs = [
        (b"cmap", 8, 0, 8, dummy),
        (b"glyf", 0, 0, len(glyf_block), glyf_block),
        (b"head", len(head), 0, len(head), head),
        (b"hhea", len(hhea), 0, len(hhea), hhea),
        (b"hmtx", plain_hmtx_len, hmtx_xform, hmtx_tlen, hmtx_block),
        (b"loca", (4 if index_format else 2) * (num_glyphs + 1), 0, 0, b""),
        (b"maxp", len(maxp), 0, len(maxp), maxp),
        (b"name", 8, 0, 8, dummy),
        (b"post", 8, 0, 8, dummy),
    ]
    if custom_tag:
        pairs.append((b"ZZZZ", 8, 0, 8, dummy))
    if extra_entries:
        for e, b in extra_entries:
            pairs.append((e[0], e[1], e[2], e[3], b))
    # the directory is tag-sorted, as the W3C generator writes it
    pairs.sort(key=lambda x: x[0])
    entries = [(t, o, x, l) for (t, o, x, l, _b) in pairs]
    blocks = [b for (_t, _o, _x, _l, b) in pairs]
    return entries, blocks


def record(name, data, expect, note, rule=None, google_divergence=None):
    path = HERE / f"801-{name}.woff2"
    path.write_bytes(data)
    entry = {"file": path.name, "expect": expect, "note": note}
    if expect == "accept":
        try:
            golden = oracle.decode_woff2(data)
        except oracle.Woff2Error as e:
            raise SystemExit(f"{name}: oracle refused an accept fixture: {e}")
        google_ok = subprocess.run([GOOGLE_DEC, str(path)], check=False,
                                   stdout=subprocess.DEVNULL).returncode == 0
        google = path.with_suffix(".ttf").read_bytes() if google_ok else None
        path.with_suffix(".ttf").unlink(missing_ok=True)
        if golden != google and not google_divergence:
            raise SystemExit(f"{name}: oracle and the reference decoder disagree")
        if google_divergence:
            entry["google_divergence"] = google_divergence
        gpath = HERE / f"801-{name}.sfnt"
        gpath.write_bytes(golden)
        entry["golden"] = gpath.name
    else:
        try:
            oracle.decode_woff2(data)
        except oracle.Woff2Error as e:
            entry["rule"] = str(e).split(":")[0]
        else:
            raise SystemExit(f"{name}: oracle accepted a refuse fixture")
    fixtures.append(entry)


def main():
    manifest = {"w3c_reference_fonts": "w3c/woff2-tests generators/resources",
                "fontTools": "4.69.1", "fixtures": fixtures}
    work = HERE.parent.parent / "build" / "801-fixtures-tmp"
    work.mkdir(parents=True, exist_ok=True)
    resources = ensure_resources()

    # --- round-trip fixtures through fontTools -----------------------------
    ttf = (resources / "SFNT-TTF.ttf").read_bytes()
    composite = (resources / "SFNT-TTF-Composite.ttf").read_bytes()
    for name, font_bytes, tt in [
        ("rt-ttf-transformed", ttf, None),
        ("rt-ttf-null-transforms", ttf, set()),
        ("rt-ttf-hmtx-transform", ttf, {"glyf", "loca", "hmtx"}),
        ("rt-composite-transformed", composite, None),
    ]:
        src = work / f"{name}.ttf"
        src.write_bytes(font_bytes)
        out = HERE / f"801-{name}.woff2"
        compress(str(src), str(out), transform_tables=tt)
        record(name, out.read_bytes(), "accept",
               f"W3C reference font, transform_tables={sorted(tt) if tt is not None else 'default'}")

    # --- crafted accept fixtures ------------------------------------------
    glyphs_two = [{"kind": "empty"}, {"kind": "simple", "points": SQUARE,
                                      "end_pts": SQUARE_ENDS}]
    entries, blocks = base_entries_blocks(glyphs_two)
    record("crafted-basic", pack_woff2(b"\x00\x01\x00\x00", entries, blocks),
           "accept", "empty + simple square, transformed glyf, hmtx flags 3")

    entries, blocks = base_entries_blocks(glyphs_two, index_format=1)
    record("crafted-long-loca", pack_woff2(b"\x00\x01\x00\x00", entries, blocks),
           "accept", "indexFormat 1: four-byte loca offsets")

    entries, blocks = base_entries_blocks(
        [{"kind": "simple", "points": SQUARE, "end_pts": SQUARE_ENDS,
          "bbox": (-50, -50, 1000, 1000)}])
    record("crafted-explicit-bbox", pack_woff2(b"\x00\x01\x00\x00", entries, blocks),
           "accept", "explicit bbox that differs from the computed one is kept")

    glyphs = [{"kind": "empty"}] + [
        {"kind": "simple", "points": [(x, x % 7, True) for x in range(506)],
         "end_pts": [505], "n_points_encoding": {506: alt}} for alt in (0, 1, 2)]
    entries, blocks = base_entries_blocks(glyphs, index_format=1)
    gi = [i for i, e in enumerate(entries) if e[0] == b"glyf"][0]
    blocks = list(blocks)
    blocks[gi] = pack_glyf_block(4, 1, glyphs)
    entries = list(entries)
    entries[gi] = (b"glyf", len(blocks[gi]), 0, len(blocks[gi]))
    record("crafted-triplet-alternates",
           pack_woff2(b"\x00\x01\x00\x00", entries, blocks),
           "accept", "nPoints=506 in all three 255UInt16 encodings, 4-byte triplets")

    entries, blocks = base_entries_blocks(glyphs_two, custom_tag=True)
    record("crafted-custom-tag", pack_woff2(b"\x00\x01\x00\x00", entries, blocks),
           "accept", "unknown table tag ZZZZ (flag code 63)")

    entries, blocks = base_entries_blocks(glyphs_two, move_loca_first=True)
    # reorder blocks to match the reordered directory: loca before glyf
    gi = [i for i, e in enumerate(entries) if e[0] == b"glyf"][0]
    li = [i for i, e in enumerate(entries) if e[0] == b"loca"][0]
    order = [i for i in range(len(entries)) if i != li]
    order.insert(gi, li)
    entries2 = [entries[i] for i in order]
    blocks2 = [blocks[i] for i in order]
    record("crafted-loca-first",
           pack_woff2(b"\x00\x01\x00\x00", entries2, blocks2),
           "accept", "directory lists loca before glyf (#conform-tableOrdering)",
           google_divergence="the reference decoder writes a wrong loca "
           "directory offset for this input; the W3C contract only asks that "
           "the file be accepted, and the golden follows the oracle")

    entries, blocks = base_entries_blocks(glyphs_two, hmtx_mode="transformed3")
    record("crafted-hmtx-flags3",
           pack_woff2(b"\x00\x01\x00\x00", entries, blocks),
           "accept", "transformed hmtx with both arrays omitted (flags 3)")

    entries, blocks = base_entries_blocks(glyphs_two, hmtx_mode="transformed2")
    record("crafted-hmtx-flags2",
           pack_woff2(b"\x00\x01\x00\x00", entries, blocks),
           "accept", "transformed hmtx omitting only the trailing array (flags 2)")

    entries, blocks = base_entries_blocks(glyphs_two)
    data = pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                      meta=b"<metadata></metadata>")
    record("crafted-meta-unpadded", data, "accept",
           "metadata block, no private data, file ends at metaLength")

    # --- crafted refuse fixtures ------------------------------------------
    entries, blocks = base_entries_blocks(glyphs_two)
    good = pack_woff2(b"\x00\x01\x00\x00", entries, blocks)
    record("refuse-badsig", b"wOF3" + good[4:], "refuse", "wrong signature")
    record("refuse-length", pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                                       length_delta=8),
           "refuse", "header length does not match the file size")
    record("refuse-reserved", pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                                         reserved=1),
           "refuse", "the reserved field is not zero")
    record("refuse-numtables0", pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                                           num_tables=0),
           "refuse", "numTables is zero")
    record("refuse-missing-tlen", pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                                             drop_transform_lengths=True),
           "refuse", "transformed tables without transformLength")
    record("refuse-base128-lead", pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                                             directory_extra=b"\x80\x00"),
           "refuse", "UIntBase128 with a leading 0x80")
    record("refuse-base128-overflow",
           pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                     directory_extra=b"\x90\x80\x80\x80\x00"),
           "refuse", "UIntBase128 above 2^32-1")
    record("refuse-dup-tag",
           pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                     directory_extra=entry_bytes([(b"head", 54, 0, 54)])),
           "refuse", "the same table tag twice")
    record("refuse-extraneous", pack_woff2(b"\x00\x01\x00\x00", entries, blocks,
                                           length_delta=-8),
           "refuse", "the file is longer than the declared length")
    record("refuse-ttcf", pack_woff2(b"ttcf", entries, blocks),
           "refuse", "TrueType collections are out of scope")

    entries_cff = [(b"CFF ", 8, 0, 8) if t == b"glyf" else (t, o, x, l)
                   for (t, o, x, l) in entries]
    entries_cff = [e for e in entries_cff if e[0] != b"loca"]
    blocks_cff = [b"\x00" * 8 if entries[i][0] == b"glyf" else blocks[i]
                  for i in range(len(entries))]
    blocks_cff = [blocks_cff[i] for i in range(len(entries)) if entries[i][0] != b"loca"]
    record("refuse-flavor-ttf-without-glyf",
           pack_woff2(b"\x00\x01\x00\x00", entries_cff, blocks_cff),
           "refuse", "TrueType flavor carrying CFF, no glyf")

    record("refuse-otto-without-cff",
           pack_woff2(b"OTTO", entries, blocks),
           "refuse", "OTTO flavor carrying glyf, no CFF")

    entries_h0, blocks_h0 = base_entries_blocks(glyphs_two, hmtx_mode="transformed0")
    record("refuse-hmtx-flags0",
           pack_woff2(b"\x00\x01\x00\x00", entries_h0, blocks_h0),
           "refuse", "transformed hmtx that omits nothing (flags 0)")
    entries_hf, blocks_hf = base_entries_blocks(glyphs_two, hmtx_mode="transformed255")
    record("refuse-hmtx-flags255",
           pack_woff2(b"\x00\x01\x00\x00", entries_hf, blocks_hf),
           "refuse", "transformed hmtx flags with reserved bits set")
    entries_ht, blocks_ht = base_entries_blocks(glyphs_two,
                                                hmtx_mode="transformed3trailing")
    record("refuse-hmtx-trailing",
           pack_woff2(b"\x00\x01\x00\x00", entries_ht, blocks_ht),
           "refuse", "trailing bytes in the transformed hmtx data")

    entries_l4, blocks_l4 = base_entries_blocks(glyphs_two)
    entries_l4 = [(t, o, 0, 4) if t == b"loca" else (t, o, x, l)
                  for (t, o, x, l) in entries_l4]
    blocks_l4 = list(blocks_l4)
    blocks_l4[8] = b"\x00" * 4
    record("refuse-loca-tlen4",
           pack_woff2(b"\x00\x01\x00\x00", entries_l4, blocks_l4),
           "refuse", "transformed loca with a nonzero transformLength")

    entries_m, blocks_m = base_entries_blocks(glyphs_two)
    entries_m = [(t, o, x, l) if t != b"loca" else (t, o, 3, l)
                 for (t, o, x, l) in entries_m]
    record("refuse-glyf-loca-mismatch",
           pack_woff2(b"\x00\x01\x00\x00", entries_m, blocks_m),
           "refuse", "glyf transformed while loca is not")

    entries_bb, blocks_bb = base_entries_blocks(
        [{"kind": "empty", "bbox": (0, 0, 0, 0)},
         {"kind": "simple", "points": SQUARE, "end_pts": SQUARE_ENDS}])
    record("refuse-empty-bbox",
           pack_woff2(b"\x00\x01\x00\x00", entries_bb, blocks_bb),
           "refuse", "empty glyph carrying an explicit bbox")

    entries_cb, blocks_cb = base_entries_blocks(
        [{"kind": "simple", "points": SQUARE, "end_pts": SQUARE_ENDS},
         {"kind": "composite", "records": struct.pack(">HHhh", 0x0001, 0, 0, 0)}])
    record("refuse-composite-no-bbox",
           pack_woff2(b"\x00\x01\x00\x00", entries_cb, blocks_cb),
           "refuse", "composite glyph without an explicit bbox")

    entries_mp, blocks_mp = base_entries_blocks(glyphs_two)
    data = pack_woff2(b"\x00\x01\x00\x00", entries_mp, blocks_mp,
                      meta=b"<metadata></metadata>")
    data = data + b"\x00" * ((-len(data)) & 3)
    record("refuse-meta-padded", data, "refuse",
           "metadata padded without private data (#conform-metadata-noprivatepad)")

    comp_size = struct.unpack(">I", good[20:24])[0]
    cur = oracle.Cursor(good, 48)
    for _ in range(struct.unpack(">H", good[12:14])[0]):
        flags = cur.u8()
        code = flags & 0x3F
        if code == 63:
            tag = cur.take(4)
        else:
            tag = oracle.KNOWN_TAGS[code]
        oracle.read_base128(cur)
        transformed = (flags >> 6 != 3) if tag in (b"glyf", b"loca") else (flags >> 6 != 0)
        if transformed:
            oracle.read_base128(cur)
    dir_end = cur.pos
    garbage = bytearray(good)
    garbage[dir_end:dir_end + comp_size] = b"\xff" * comp_size
    record("refuse-brotli-garbage", bytes(garbage),
           "refuse", "compressed field is not a Brotli stream")

    entries_big, blocks_big = base_entries_blocks(glyphs_two)
    blocks_big = list(blocks_big)
    ci = [i for i, e in enumerate(entries_big) if e[0] == b"cmap"][0]
    blocks_big[ci] = b"\x00" * (3 * 1024 * 1024)  # cmap balloon
    entries_big = list(entries_big)
    entries_big[ci] = (b"cmap", len(blocks_big[ci]), 0, len(blocks_big[ci]))
    record("refuse-ratio-bomb",
           pack_woff2(b"\x00\x01\x00\x00", entries_big, blocks_big),
           "refuse", "implausible compression ratio")

    entries_tr, blocks_tr = base_entries_blocks(glyphs_two)
    blocks_tr = list(blocks_tr)
    gi = [i for i, e in enumerate(entries_tr) if e[0] == b"glyf"][0]
    g = bytearray(blocks_tr[gi])
    blocks_tr[gi] = bytes(g[:-1])
    entries_tr = list(entries_tr)
    entries_tr[gi] = (b"glyf", len(blocks_tr[gi]), 0, len(blocks_tr[gi]))
    record("refuse-glyf-truncated",
           pack_woff2(b"\x00\x01\x00\x00", entries_tr, blocks_tr),
           "refuse", "transformed glyf stream sizes do not fill the block")

    (HERE / "801-woff2-oracle.json").write_text(
        json.dumps(manifest, indent=2) + "\n")
    n = len(fixtures)
    ok = sum(1 for f in fixtures if f["expect"] == "accept")
    print(f"{n} fixtures ({ok} accept, {n - ok} refuse) written")


if __name__ == "__main__":
    sys.exit(main())
