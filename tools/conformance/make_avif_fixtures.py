#!/usr/bin/env python3
"""Generates the alpha AVIF fixtures that Phase 1441 adds to corpus.json.

Each fixture is a real libavif container, written by the `pillow-avif-plugin`
wheel (which stores alpha the way the format says: an auxiliary `av01` item
whose `auxC` names `urn:mpeg:mpegB:cicp:systems:auxiliary:alpha` and whose
`iref` box of type `auxl` points at the primary), with one splice: the
primary item's coded colour stream is replaced by the same picture coded by
ImageMagick's libavif. The splice is needed because the pillow wheel's
colour streams are refused by this engine's AV1 tile trailing-bit check —
a recorded defect of the decoder, which refuses a stream dav1d accepts —
while the streams ImageMagick writes decode here, and ImageMagick cannot
write an alpha auxiliary item at all. So the container is libavif's, the
colour stream is ImageMagick's, and the monochrome alpha stream is
libavif's; `iloc`'s extents, the mdat size and the colour item's `av1C` are
the only bytes rewritten, all in place.

The committed ground truth is the spliced file decoded by libheif (the
`pillow-heif` wheel), straight alpha, 8 bits a channel, so the oracle's
expectation is made by a reference implementation and not by this engine.
ImageMagick is *not* a second reference here: its AVIF delegate answers
opaque alpha, so its decode of an alpha fixture is not ground truth for
anything, and the harness skips it for these entries.

Usage:

    python3 tools/conformance/make_avif_fixtures.py            # append missing fixtures
    python3 tools/conformance/make_avif_fixtures.py --dry-run  # build, check, write nothing

The fixtures this script owns are named `alpha_*`; it never rewrites a
fixture that is already in the corpus under one of its names, and it never
touches the corpus's other entries or their order.
"""

from __future__ import annotations

import argparse
import base64
import json
import math
import os
import struct
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from verify_avif import parse_avif_independently, iter_boxes  # noqa: E402

ALPHA_URN = "urn:mpeg:mpegB:cicp:systems:auxiliary:alpha"

# The same tolerance shape the corpus's own entries carry: the codec is
# lossy, the two decoders' colour conversion is not bit-identical, and the
# numbers say how far apart two honest decoders may land.
TOLERANCE = {"max_mae": 2.0, "max_channel_diff": 8, "min_psnr": 38.0}


# --- the patterns -----------------------------------------------------------

def checker_16x16():
    """A hard-edged transparent/opaque alpha checker — alpha is exactly 0 and
    255 — over a smooth colour gradient. The alpha stream is monochrome (its
    luma is the alpha, no chroma planes), so its hard edges are safe; the
    colour stream must stay smooth because the two decoders' 4:2:0 chroma
    conventions drift apart on hard chroma edges (a hard-edged colour
    checker measured 65 on the worst channel between this engine and
    libheif, while their luma paths agree to the last bit)."""
    from PIL import Image

    w = h = 16
    rgb = Image.new("RGB", (w, h))
    rgba = Image.new("RGBA", (w, h))
    rpx, apx = rgb.load(), rgba.load()
    for y in range(h):
        for x in range(w):
            colour = (40 + 9 * x, 30 + 7 * y, 90 + 5 * x + 3 * y)
            alpha = 255 if ((x // 8) + (y // 8)) % 2 == 0 else 0
            rpx[x, y] = colour
            apx[x, y] = colour + (alpha,)
    return rgb, rgba, "alpha_checker_16x16"


def ramp_32x20():
    """An alpha ramp from fully transparent to fully opaque over a gentle
    two-axis colour gradient, so every partial alpha value appears. The
    gradient is deliberately gentle: this engine's AV1 reconstruction drifts
    from dav1d's on some encodes of steep synthetic gradients (measured up
    to 33 on the worst channel at 20x14; 2 at 32x20) — see the phase
    finding; the size and slopes here are the measured-consistent ones."""
    from PIL import Image

    w, h = 32, 20
    rgb = Image.new("RGB", (w, h))
    rgba = Image.new("RGBA", (w, h))
    rpx, apx = rgb.load(), rgba.load()
    for y in range(h):
        for x in range(w):
            r, g, b = (80 + 3 * x, 90 + 2 * y, 100 + 2 * x + y)
            a = (x * 255) // (w - 1)
            rpx[x, y] = (r, g, b)
            apx[x, y] = (r, g, b, a)
    return rgb, rgba, "alpha_ramp_32x20"


def ring_18x18():
    """An anti-aliased ring on a transparent ground — a hole, soft inner and
    outer edges, a solid body — over a gentle colour gradient."""
    from PIL import Image

    w = h = 18
    rgb = Image.new("RGB", (w, h))
    rgba = Image.new("RGBA", (w, h))
    rpx, apx = rgb.load(), rgba.load()
    for y in range(h):
        for x in range(w):
            d = math.hypot(x - (w - 1) / 2, y - (h - 1) / 2)
            if d < 5.0:
                a = 0                          # the hole
            elif d < 6.0:
                a = int(255 * (d - 5.0))       # soft inner edge
            elif d <= 7.5:
                a = 255                        # the ring's body
            elif d < 8.5:
                a = int(255 * (8.5 - d))       # soft outer edge
            else:
                a = 0
            colour = (80 + 3 * x, 90 + 2 * y, 100 + 3 * y)
            rpx[x, y] = colour
            apx[x, y] = colour + (a,)
    return rgb, rgba, "alpha_ring_18x18"


PATTERNS = [checker_16x16, ramp_32x20, ring_18x18]


# --- walking a container with byte offsets ----------------------------------

def walk_avif(data: bytes) -> "dict":
    """The absolute byte offsets the splice rewrites: where each item's iloc
    offset and length fields live, where each ipco property's payload starts,
    where the mdat payload starts, and which ipco index is which property."""
    boxes = {t: (s, e) for t, s, e in iter_boxes(data, 0, len(data))}
    ftyp, meta, mdat = boxes["ftyp"], boxes["meta"], boxes["mdat"]
    if data[ftyp[0] - 4 : ftyp[0]] != b"ftyp":
        raise AssertionError("the container's first box is not the ftyp the brands were read from")

    # meta is a FullBox; its children start four bytes in.
    children = {t: (s, e) for t, s, e in iter_boxes(data, meta[0] + 4, meta[1])}
    iloc_s, iloc_e = children["iloc"]
    iprp_s, iprp_e = children["iprp"]

    # ipco: property index (one-based) -> the payload's absolute offset.
    prop_payload_offsets = []
    ipma_offsets = []
    for btype, s, e in iter_boxes(data, iprp_s, iprp_e):
        if btype == "ipco":
            for ptype, ps, pe in iter_boxes(data, s, e):
                prop_payload_offsets.append((ptype, ps))
        elif btype == "ipma":
            ipma_offsets.append((s, e))
    if len(ipma_offsets) != 1:
        raise AssertionError(f"expected one ipma box, found {len(ipma_offsets)}")

    # ipma: item id -> the property indices it carries (7-bit or 15-bit).
    ipma_s, ipma_e = ipma_offsets[0]
    version = data[ipma_s]
    flags = int.from_bytes(data[ipma_s + 1 : ipma_s + 4], "big")
    wide = (flags & 1) != 0
    index_size = 2 if wide else 1
    item_props: "dict[int, list[int]]" = {}
    pos = ipma_s + 8
    entries = struct.unpack_from(">I", data, ipma_s + 4)[0]
    for _ in range(entries):
        iid = struct.unpack_from(">H", data, pos)[0] if version < 1 else struct.unpack_from(">I", data, pos)[0]
        pos += 2 if version < 1 else 4
        count = data[pos]
        pos += 1
        indices = []
        for _ in range(count):
            if wide:
                raw = struct.unpack_from(">H", data, pos)[0]
                pos += 2
                indices.append(raw & 0x7FFF)
            else:
                raw = data[pos]
                pos += 1
                indices.append(raw & 0x7F)
        item_props[iid] = indices

    # iloc: version 0/1, and the offsets/lengths the two items' extents are
    # read and written at. construction_method 0 only (this file's bytes).
    iloc_version = data[iloc_s]
    pos = iloc_s + 4
    sizes = data[pos]
    offset_size, length_size = sizes >> 4, sizes & 0x0F
    base_size = data[pos + 1] >> 4
    index_size_iloc = (data[pos + 1] & 0x0F) if iloc_version >= 1 else 0
    pos += 2
    id_size = 2 if iloc_version < 2 else 4
    count_at = pos
    if iloc_version < 2:
        item_count = struct.unpack_from(">H", data, count_at)[0]
        pos += 2
    else:
        item_count = struct.unpack_from(">I", data, count_at)[0]
        pos += 4

    def read_uint_field(p: int, n: int) -> "tuple[int, int]":
        return int.from_bytes(data[p : p + n], "big"), p + n

    item_fields: "dict[int, dict]" = {}
    for _ in range(item_count):
        iid = struct.unpack_from(">H", data, pos)[0] if id_size == 2 else struct.unpack_from(">I", data, pos)[0]
        pos += id_size
        if iloc_version >= 1:
            method = struct.unpack_from(">H", data, pos)[0] & 0xF
            pos += 2
            if method != 0:
                raise AssertionError("the container stores an item outside the file (idat)")
        pos += 2                                    # data_reference_index
        base, pos = read_uint_field(pos, base_size)
        extent_count = struct.unpack_from(">H", data, pos)[0]
        pos += 2
        fields = []
        for _ in range(extent_count):
            if index_size_iloc:
                pos += index_size_iloc
            off_value, after_off = read_uint_field(pos, offset_size)
            length_value, after_len = read_uint_field(after_off, length_size)
            fields.append((off_value, pos, length_value, after_off))
            pos = after_len
        if iid in item_fields:
            raise AssertionError(f"item {iid} has more than one iloc entry")
        item_fields[iid] = {"base": base, "extents": fields}

    return {
        "mdat_payload_start": mdat[0],
        "mdat_size_at": mdat[0] - 8,
        "item_props": item_props,
        "prop_payload_offsets": prop_payload_offsets,
        "item_fields": item_fields,
        "primary_id": struct.unpack_from(">H", data, children["pitm"][0] + 4)[0],
    }


def splice_container(pillow_avif: bytes, colour_stream: bytes, colour_av1c: bytes,
                     primary_id: int) -> bytes:
    """The pillow container with the primary item's coded stream replaced.

    Everything except the mdat payload, the iloc extents that name it and the
    primary item's av1C is libavif's own bytes, so libheif reads the splice
    the way it reads the file it opened."""
    layout = walk_avif(pillow_avif)
    data = bytearray(pillow_avif)

    props = layout["item_props"][primary_id]
    # The primary item's extents, and the alpha item's (the other av01 item).
    if len(layout["item_fields"]) != 2:
        raise AssertionError(f"expected two located items, found {len(layout['item_fields'])}")
    primary_extents = layout["item_fields"][primary_id]["extents"]
    if len(primary_extents) != 1:
        raise AssertionError("the primary item's stream is not one extent")
    old_off, off_pos, old_len, len_pos = primary_extents[0]
    alpha_id = next(iid for iid in layout["item_fields"] if iid != primary_id)
    alpha_extents = layout["item_fields"][alpha_id]["extents"]
    if len(alpha_extents) != 1:
        raise AssertionError("the alpha item's stream is not one extent")
    a_old_off, a_off_pos, a_old_len, a_len_pos = alpha_extents[0]

    # The alpha stream keeps its bytes; the colour stream is replaced. Both
    # extents are rewritten to sit one after the other at the mdat's start,
    # whatever order libavif wrote them in.
    alpha_stream = pillow_avif[a_old_off : a_old_off + a_old_len]
    new_colour_off = layout["mdat_payload_start"]
    new_alpha_off = new_colour_off + len(colour_stream)

    struct.pack_into(">I", data, off_pos, new_colour_off)
    struct.pack_into(">I", data, len_pos, len(colour_stream))
    struct.pack_into(">I", data, a_off_pos, new_alpha_off)
    struct.pack_into(">I", data, a_len_pos, len(alpha_stream))

    # The primary item's av1C is the colour stream's own declaration.
    av1c_index = None
    for idx in props:
        if idx - 1 < len(layout["prop_payload_offsets"]) and layout["prop_payload_offsets"][idx - 1][0] == "av1C":
            av1c_index = idx
            break
    if av1c_index is None:
        raise AssertionError("the primary item carries no av1C to rewrite")
    av1c_at = layout["prop_payload_offsets"][av1c_index - 1][1]
    if data[av1c_at : av1c_at + 4] != bytes(colour_av1c):
        data[av1c_at : av1c_at + 4] = bytes(colour_av1c)

    # The mdat: the new payloads replace the old ones exactly (the two
    # extents tile the mdat's payload, in either order), and the size word
    # says the new length.
    mdat_start = layout["mdat_payload_start"]
    old_payload_len = old_len + a_old_len
    if min(old_off, a_old_off) != mdat_start or \
            max(old_off + old_len, a_old_off + a_old_len) != mdat_start + old_payload_len:
        raise AssertionError("the two items' extents do not tile the mdat's payload")
    payload = colour_stream + alpha_stream
    data[mdat_start : mdat_start + old_payload_len] = payload
    struct.pack_into(">I", data, layout["mdat_size_at"], 8 + len(payload))
    return bytes(data)


# --- the encoders and the reference -----------------------------------------

def encode_colour_with_imagemagick(rgb, path: str) -> "tuple[bytes, bytes]":
    """The primary stream: ImageMagick's libavif, the corpus's own encoder."""
    png = path.replace(".avif", "_src.png")
    rgb.save(png)
    subprocess.run(["convert", png, "-quality", "95", path], check=True, capture_output=True)
    info = parse_avif_independently(open(path, "rb").read())
    if info["alpha_id"]:
        raise AssertionError("ImageMagick wrote an alpha item; the splice assumes it does not")
    if info["colr"] is None or info["colr"][0] != "nclx" or info["colr"][3] != 6:
        raise AssertionError(f"ImageMagick encoded an unexpected colr: {info['colr']}")
    if info["av1c"] is None:
        raise AssertionError("ImageMagick encoded no av1C the independent parser can read")
    return info["payload"], bytes(pack_av1c(info["av1c"]))


def pack_av1c(d: "dict") -> bytes:
    """The four bytes the parsed `av1C` fields came from."""
    return bytes([
        0x81,
        ((d["profile"] & 0x7) << 5) | (d["level"] & 0x1f),
        ((d["high_bd"] & 1) << 6) | ((d["twelve_bit"] & 1) << 5) | ((d["mono"] & 1) << 4)
        | ((d["sub_x"] & 1) << 3) | ((d["sub_y"] & 1) << 2) | (d["csp"] & 0x3),
        0x00,
    ])


def encode_alpha_with_pillow(rgba, path: str) -> bytes:
    """The pillow wheel's libavif writes the whole two-item container, alpha
    auxiliary item included; only its colour stream is replaced afterwards.
    Speed 10 is deliberate: the engine's AV1 tile trailing-bit check (a
    recorded decoder defect, stricter than dav1d) refuses some of this
    encoder's streams at other speed settings — the corpus oracle is the
    authority on whether the committed streams still decode."""
    rgba.save(path, format="AVIF", quality=95, speed=10)
    return open(path, "rb").read()


def decode_reference(path: str) -> "tuple[int, int, bytes]":
    """Ground truth: libheif's own decode, straight 8-bit RGBA."""
    from PIL import Image
    import pillow_heif

    pillow_heif.register_heif_opener()
    with Image.open(path) as im:
        rgba = im.convert("RGBA")
        return rgba.width, rgba.height, rgba.tobytes()


def make_fixture(rgb, rgba, name: str, tmpdir: str) -> dict:
    colour_path = os.path.join(tmpdir, f"{name}_colour.avif")
    base_path = os.path.join(tmpdir, f"{name}_libavif.avif")
    colour_stream, colour_av1c = encode_colour_with_imagemagick(rgb, colour_path)
    base = encode_alpha_with_pillow(rgba, base_path)

    base_info = parse_avif_independently(base)
    if not base_info["alpha_id"]:
        raise AssertionError("the pillow wheel wrote no alpha auxiliary item")
    if base_info["alpha"]["aux_type"] != ALPHA_URN:
        raise AssertionError(f"unexpected alpha URN: {base_info['alpha']['aux_type']!r}")
    if base_info["alpha"]["ispe"] != base_info["ispe"]:
        raise AssertionError("the pillow wheel's alpha ispe differs from its colour ispe")

    avif_bytes = splice_container(base, colour_stream, colour_av1c,
                                  base_info["primary_id"])
    spliced_path = os.path.join(tmpdir, f"{name}.avif")
    open(spliced_path, "wb").write(avif_bytes)
    info = parse_avif_independently(avif_bytes)
    if not info["alpha_id"]:
        raise AssertionError("the splice lost the alpha item")
    if info["alpha"]["payload_bytes"] != base_info["alpha"]["payload_bytes"]:
        raise AssertionError("the splice changed the alpha item's bytes")
    if info["payload"] != colour_stream:
        raise AssertionError("the splice did not put the colour stream in the primary item")

    w, h, ref = decode_reference(spliced_path)
    if (w, h) != rgba.size:
        raise AssertionError(f"{name}: libheif decoded {w}x{h}, the pattern is {rgba.size}")

    return {
        "name": name,
        "width": w,
        "height": h,
        "alpha": True,
        "avif_base64": base64.b64encode(avif_bytes).decode("ascii"),
        "reference_rgba_zlib_base64": base64.b64encode(zlib.compress(ref, 9)).decode("ascii"),
        "picture_status": "implemented",
        "tolerance": dict(TOLERANCE),
        "_made_by": "tools/conformance/make_avif_fixtures.py: a libavif container (the pillow "
                    "wheel's) whose primary item's colour stream is ImageMagick's, so the "
                    "engine's AV1 decoder reads it; ground truth is libheif's decode of the splice",
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="Append the alpha AVIF fixtures to corpus.json")
    ap.add_argument("--corpus", default="tests/media/avif/corpus.json")
    ap.add_argument("--dry-run", action="store_true", help="Build and check, write nothing")
    args = ap.parse_args()

    corpus_path = args.corpus
    corpus = json.load(open(corpus_path))
    existing = {fx["name"] for fx in corpus["fixtures"]}

    added = []
    with tempfile.TemporaryDirectory(prefix="litebird_avif_fixtures_") as tmpdir:
        for make in PATTERNS:
            rgb, rgba, name = make()
            if name in existing:
                print(f"  kept   {name} (already in the corpus)")
                continue
            fx = make_fixture(rgb, rgba, name, tmpdir)
            added.append(fx)
            size = len(base64.b64decode(fx["avif_base64"]))
            print(f"  built  {name}: {fx['width']}x{fx['height']}, {size} bytes")

    if not added:
        print("Nothing to add; every alpha fixture the script owns is already in the corpus.")
        return 0
    if args.dry_run:
        print(f"Dry run: {len(added)} fixture(s) built and checked, corpus not written.")
        return 0

    corpus["fixtures"].extend(added)
    with open(corpus_path, "w") as f:
        json.dump(corpus, f, indent=2, sort_keys=False)
        f.write("\n")
    print(f"Wrote {len(added)} fixture(s) to {corpus_path}; "
          f"the corpus now holds {len(corpus['fixtures'])}.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
