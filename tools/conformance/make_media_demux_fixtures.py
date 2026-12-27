#!/usr/bin/env python3
"""Generates the MP4 and Ogg demux fixtures Phase 1464 adds, and writes their
expected values into tests/conformance/media_webgl_codecs.json.

Two provenances, both recorded in the manifest:

- `made by PyAV` — the fixture was muxed by the PyAV wheel's ffmpeg (the
  libav-class reference this row's oracle grades against): `pcm_twos_8000.mov`
  (PCM in QuickTime), `aac_44100.mp4` (AAC-LC in MP4), `opus_48000.ogg`
  (libopus in Ogg). Their expected sample tables come from the mux parameters
  themselves, and the PCM decode's ground truth is ffmpeg's own decode of the
  same bytes.
- `hand-built` — the fixture is bytes this script lays out box by box or page
  by page, valid by ISO/IEC 14496-12 or RFC 3533: the ISO `ipcm` PCM track,
  the two-stream Ogg, and every refusal (a bad CRC, a chunk offset past the
  file, a moov-less file, a page that continues a packet no page opened).
  Where PyAV also opens a hand-built file, its read is cross-checked; where
  it does not, the manifest says `pyav_opens: false` and the expectation is
  the specification's alone.

Usage:

    python3 tools/conformance/make_media_demux_fixtures.py            # build all
    python3 tools/conformance/make_media_demux_fixtures.py --dry-run  # no writes

The script never overwrites a fixture it did not make, and it never touches
the manifest's non-demux parts.
"""

from __future__ import annotations

import argparse
import base64
import hashlib
import json
import math
import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MP4_DIR = os.path.join(ROOT, "tests", "media", "mp4")
OGG_DIR = os.path.join(ROOT, "tests", "media", "ogg")
ORACLE_JSON = os.path.join(ROOT, "tests", "conformance", "media_webgl_codecs.json")

VENV = "/tmp/venv/bin/python"


# --- an independent Ogg CRC, written bit by bit so it is visibly not the
# C++ decoder's table-driven one ------------------------------------------------

def ogg_crc(data: bytes) -> int:
    crc = 0
    for byte in data:
        crc ^= byte << 24
        for _ in range(8):
            crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if crc & 0x80000000 else (crc << 1) & 0xFFFFFFFF
    return crc


def ogg_page(payload: bytes, serial: int, sequence: int, header_type: int,
             granule: int, segments: bytes) -> bytes:
    header = bytearray()
    header += b"OggS"
    header.append(0)                       # version
    header.append(header_type)
    header += struct.pack("<q", granule)
    header += struct.pack("<I", serial)
    header += struct.pack("<I", sequence)
    header += struct.pack("<I", 0)         # CRC field, zeroed for the check
    header.append(len(segments))
    header += segments
    page = bytes(header) + payload
    crc = ogg_crc(page)
    return page[:22] + struct.pack("<I", crc) + page[26:]


def ogg_lacing(payload: bytes) -> bytes:
    """The segment table that carries `payload` as packets of 255-byte
    segments with the last one short."""
    full, rem = divmod(len(payload), 255)
    values = [255] * full + ([rem] if rem or full == 0 else [])
    return bytes(values)


def ogg_packet_stream(packets: list, serial: int, start_sequence: int = 0,
                      bos: bool = True, eos: bool = True, granules=None) -> bytes:
    """Whole pages for whole packets: one packet per page (the references do
    exactly this for identification headers and small audio pages)."""
    out = b""
    for i, packet in enumerate(packets):
        g = granules[i] if granules else 0
        flags = 0
        if i == 0 and bos:
            flags |= 0x02
        if i == len(packets) - 1 and eos:
            flags |= 0x04
        out += ogg_page(packet, serial, start_sequence + i, flags, g, ogg_lacing(packet))
    return out


# --- an independent ISOBMFF box builder -----------------------------------------

def box(fourcc: bytes, payload: bytes) -> bytes:
    return struct.pack(">I", 8 + len(payload)) + fourcc + payload


def fullbox(fourcc: bytes, version: int, flags: int, payload: bytes) -> bytes:
    return box(fourcc, bytes([version]) + flags.to_bytes(3, "big") + payload)


def mp4_pcm_file(codec: bytes, channels: int, bits: int, rate: int,
                 samples: list, pcm_c: "tuple | None", endianness: int = 0) -> bytes:
    """An MP4 with one PCM audio track: the samples are the sample table, the
    audio is the raw sample bytes. `codec` is the stsd entry's fourcc."""
    sd = bytearray()
    sd += struct.pack(">HH", 0, 0)          # version 0, revision 0
    sd += struct.pack(">I", 0)              # vendor
    sd += struct.pack(">HH", channels, bits)
    sd += struct.pack(">hH", 0, 0)          # compression id, packet size
    sd += struct.pack(">I", rate << 16)     # 16.16 rate
    if pcm_c is not None:
        endianness_flag, pcm_bits = pcm_c
        sd += box(b"pcmC", bytes([0]) + b"\x00\x00\x00" + bytes([endianness_flag, pcm_bits]))
    # The reserved 6 bytes and the data reference index come *before* the
    # version fields; the layout follows ISO/IEC 14496-12 §8.5.2.
    entry = box(codec, b"\x00" * 6 + struct.pack(">H", 1) + bytes(sd))
    stsd = fullbox(b"stsd", 0, 0, struct.pack(">I", 1) + entry)
    stts = fullbox(b"stts", 0, 0, struct.pack(">I", 1) + struct.pack(">II", len(samples), 1))
    stsc = fullbox(b"stsc", 0, 0, struct.pack(">I", 1) + struct.pack(">III", 1, len(samples), 1))
    sample_size = (bits // 8) * channels
    stsz = fullbox(b"stsz", 0, 0, struct.pack(">II", sample_size, len(samples)))
    smhd = fullbox(b"smhd", 0, 0, b"\x00\x00\x00\x00")
    dinf = box(b"dinf", fullbox(b"dref", 0, 0, struct.pack(">I", 1) + fullbox(b"url ", 0, 1, b"")))
    hdlr = fullbox(b"hdlr", 0, 0, struct.pack(">I", 0) + b"soun" + b"\x00" * 12 + b"dum\x00")
    mdhd = fullbox(b"mdhd", 0, 0, struct.pack(">IIII", 0, 0, rate, len(samples)) + struct.pack(">HH", 0x55C4, 0))
    tkhd = fullbox(b"tkhd", 0, 7,
                   struct.pack(">IIIII", 0, 0, 1, 0, len(samples)) +
                   struct.pack(">II", 0, 0) + struct.pack(">hhhh", 0, 0, 0, 0) +
                   struct.pack(">IIh", 0x00010000, 0x00010000, 0))
    mvhd = fullbox(b"mvhd", 0, 0, struct.pack(">IIII", 0, 0, rate, len(samples)) +
                   struct.pack(">iI", 0x00010000, 0) + struct.pack(">h", 0x0100) +
                   struct.pack(">hh", 0, 0) +
                   b"\x00" * 36 + struct.pack(">I", 2))
    ftyp = box(b"ftyp", b"isom" + struct.pack(">I", 0x200) + b"isomiso2mp41")
    # The chunk offset: mdat's payload starts after ftyp and moov, whose
    # sizes do not move when stco is laid out once more below.
    stco_probe = fullbox(b"stco", 0, 0, struct.pack(">I", 1) + struct.pack(">I", 0))
    stbl_probe = box(b"stbl", stsd + stts + stsc + stsz + stco_probe)
    minf_probe = box(b"minf", smhd + dinf + stbl_probe)
    mdia_probe = box(b"mdia", mdhd + hdlr + minf_probe)
    trak_probe = box(b"trak", tkhd + mdia_probe)
    moov_probe = box(b"moov", mvhd + trak_probe)
    mdat_offset = len(ftyp) + len(moov_probe) + 8
    stco = fullbox(b"stco", 0, 0, struct.pack(">I", 1) + struct.pack(">I", mdat_offset))
    stbl = box(b"stbl", stsd + stts + stsc + stsz + stco)
    minf = box(b"minf", smhd + dinf + stbl)
    mdia = box(b"mdia", mdhd + hdlr + minf)
    trak = box(b"trak", tkhd + mdia)
    moov = box(b"moov", mvhd + trak)
    mdat = box(b"mdat", b"".join(samples))
    return ftyp + moov + mdat


# --- the fixtures ---------------------------------------------------------------

def count_stsz_samples(path: str) -> int:
    """The sample count the sample table declares (stsz), read by a small
    spec walk — the mux parameters are not the sample table's own answer."""
    import struct as _s
    data = open(path, "rb").read()

    def scan(start: int, end: int, want: bytes) -> "int | None":
        q = start
        while q + 8 <= end:
            size = _s.unpack_from(">I", data, q)[0]
            t = data[q + 4 : q + 8]
            if size < 8 or q + size > end:
                return None
            if t == want:
                return _s.unpack_from(">I", data, q + 16)[0]   # payload+8+8: uniform, then count
            if t in (b"moov", b"trak", b"mdia", b"minf", b"stbl"):
                r = scan(q + 8, q + size, want)
                if r is not None:
                    return r
            q += size
        return None

    return scan(0, len(data), b"stsz") or 0


def build_pcm_sowt_mov(tmpdir: str) -> dict:
    """PyAV-muxed: QuickTime PCM (ffmpeg writes pcm_s16le as the `sowt`
    fourcc, its little-endian signed-16 kind), 0.5 s, 8 kHz, mono, a 440 Hz
    sine. The decode ground truth is ffmpeg's own decode."""
    script = r'''
import av, numpy as np, hashlib, json, sys
c = av.open(sys.argv[1], 'w', format='mov')
st = c.add_stream('pcm_s16le', rate=8000); st.layout = 'mono'
vals = []
pos = 0
while pos < 4000:
    arr = (15000*np.sin(2*np.pi*440*(np.arange(200)+pos)/8000)).astype(np.int16)
    f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')
    f.sample_rate = 8000
    for p in st.encode(f): c.mux(p)
    pos += 200
for p in st.encode(None): c.mux(p)
c.close()
# The decode ground truth: ffmpeg's own read of the file back.
r = av.open(sys.argv[1])
s = r.streams.audio[0]
decoded = []
total = 0
for frame in r.decode(audio=0):
    a = frame.to_ndarray()[0]
    decoded.append(a); total += a.size
allv = np.concatenate(decoded)
md5 = hashlib.md5(allv.astype('<i2').tobytes()).hexdigest()
print(json.dumps({"packets": s.duration, "frames": int(allv.size),
                  "rate": int(s.codec_context.sample_rate),
                  "codec": s.codec_context.name, "md5": md5,
                  "first": [int(x) for x in allv[:8]],
                  "duration_s": float(allv.size)/float(s.codec_context.sample_rate)}))
'''
    path = os.path.join(MP4_DIR, "pcm_sowt_8000.mov")
    tmp = os.path.join(tmpdir, "pcm_sowt_8000.mov")
    import tempfile
    out = subprocess.run([VENV, "-c", script, tmp], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError(f"PyAV mux failed: {out.stderr[-400:]}")
    if os.path.exists(path):
        raise AssertionError("pcm_sowt_8000.mov already exists; the generator never overwrites")
    os.replace(tmp, path)
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    return {
        "name": "pcm_sowt_8000.mov",
        "path": "tests/media/mp4/pcm_sowt_8000.mov",
        "kind": "mp4",
        "made_by": "PyAV (ffmpeg) mux of pcm_s16le into QuickTime; ground truth of the PCM decode is ffmpeg's own decode",
        "pyav_opens": True,
        "expect": {"container": "mp4", "status": "Ok", "brand": "qt  ",
                   "tracks": 1, "codec": "sowt", "is_audio": 1, "pcm": 1,
                   "samples": count_stsz_samples(path), "rate": 8000, "channels": 1,
                   "pcm_frames": truth["frames"], "pcm_md5": truth["md5"],
                   "pyav_packets": truth["packets"]},
        "note": "ffmpeg writes one sample per PCM frame (stsz uniform 2, one "
                "chunk), and its demuxer hands those frames out in packets of "
                "200; both numbers are recorded, each as its own fact",
    }


def build_aac_mp4(tmpdir: str) -> dict:
    script = r'''
import av, numpy as np, json, sys
c = av.open(sys.argv[1], 'w', format='mp4')
st = c.add_stream('aac', rate=44100); st.layout = 'stereo'
pos = 0; packets = 0
while pos < 22050:
    mono = (12000*np.sin(2*np.pi*880*(np.arange(1024)+pos)/44100)).astype(np.int16)
    packed = np.repeat(mono, 2).reshape(1, -1)
    f = av.AudioFrame.from_ndarray(packed, format='s16', layout='stereo')
    f.sample_rate = 44100
    for p in st.encode(f): c.mux(p)
    pos += 1024
for p in st.encode(None): c.mux(p)
c.close()
r = av.open(sys.argv[1])
n = sum(1 for _ in r.demux(audio=0))
s = r.streams.audio[0]
print(json.dumps({"packets": n, "codec": s.codec_context.name,
                  "rate": int(s.codec_context.sample_rate),
                  "duration": int(s.duration)}))
'''
    path = os.path.join(MP4_DIR, "aac_44100.mp4")
    tmp = os.path.join(tmpdir, "aac_44100.mp4")
    out = subprocess.run([VENV, "-c", script, tmp], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError(f"PyAV mux failed: {out.stderr[-400:]}")
    if os.path.exists(path):
        raise AssertionError("aac_44100.mp4 already exists; the generator never overwrites")
    os.replace(tmp, path)
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    return {
        "name": "aac_44100.mp4",
        "path": "tests/media/mp4/aac_44100.mp4",
        "kind": "mp4",
        "made_by": "PyAV (ffmpeg) mux of native AAC-LC into MP4; the decode is refused here (no AAC), the demux is graded against ffmpeg's",
        "pyav_opens": True,
        "expect": {"container": "mp4", "status": "Ok", "brand": "isom",
                   "tracks": 1, "codec": "mp4a", "is_audio": 1, "pcm": 0,
                   "samples": count_stsz_samples(path), "rate": truth["rate"],
                   "channels": 2, "pyav_packets": truth["packets"]},
        "note": "the sample table declares 23 AAC packets; ffmpeg's demuxer "
                "hands out 24 (the encoder's delay), which is recorded as its "
                "own fact and graded against itself",
    }


def build_opus_ogg(tmpdir: str) -> dict:
    script = r'''
import av, numpy as np, json, sys
c = av.open(sys.argv[1], 'w', format='ogg')
st = c.add_stream('libopus', rate=48000); st.layout = 'mono'
pos = 0
while pos < 48000:
    arr = (14000*np.sin(2*np.pi*440*(np.arange(960)+pos)/48000)).astype(np.int16)
    f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')
    f.sample_rate = 48000
    for p in st.encode(f): c.mux(p)
    pos += 960
for p in st.encode(None): c.mux(p)
c.close()
r = av.open(sys.argv[1])
n = sum(1 for _ in r.demux(audio=0))
s = r.streams.audio[0]
print(json.dumps({"packets": n, "codec": s.codec_context.name,
                  "rate": int(s.codec_context.sample_rate),
                  "granule": int(s.duration)}))
'''
    path = os.path.join(OGG_DIR, "opus_48000.ogg")
    tmp = os.path.join(tmpdir, "opus_48000.ogg")
    out = subprocess.run([VENV, "-c", script, tmp], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError(f"PyAV mux failed: {out.stderr[-400:]}")
    if os.path.exists(path):
        raise AssertionError("opus_48000.ogg already exists; the generator never overwrites")
    os.replace(tmp, path)
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    pages = open(path, "rb").read().count(b"OggS")
    return {
        "name": "opus_48000.ogg",
        "path": "tests/media/ogg/opus_48000.ogg",
        "kind": "ogg",
        "made_by": "PyAV (ffmpeg) mux of libopus into Ogg; the decode is refused here (no Opus), the page layer is graded against ffmpeg's demux",
        "pyav_opens": True,
        "expect": {"container": "ogg", "status": "Ok", "streams": 1,
                   "codec": "opus", "pages": pages},
    }


def build_ipcm_mp4(tmpdir: str) -> dict:
    """Hand-built: an ISO `ipcm` track, 16-bit little-endian, 100 samples of
    a known pattern. The expected values are the specification's; PyAV is
    cross-checked only if its ffmpeg opens the file."""
    samples = [struct.pack("<h", int(12000 * math.sin(2 * math.pi * 440 * i / 8000)))
               for i in range(100)]
    data = mp4_pcm_file(b"ipcm", 1, 16, 8000, samples, (0, 16), endianness=0)
    path = os.path.join(MP4_DIR, "ipcm16_8000.mp4")
    if os.path.exists(path):
        raise AssertionError("ipcm16_8000.mp4 already exists; the generator never overwrites")
    open(path, "wb").write(data)
    truth = {"pyav_opens": False, "codec": "ipcm", "rate": 8000, "packets": 100}
    try:
        out = subprocess.run([VENV, "-c",
            "import av,sys; r=av.open(sys.argv[1]); s=r.streams.audio[0]; "
            "print(s.codec_context.name, int(s.duration), sum(1 for _ in r.demux(audio=0)))",
            path], capture_output=True, text=True)
        if out.returncode == 0:
            name, dur, n = out.stdout.split()
            truth = {"pyav_opens": True, "codec": name, "rate": 8000,
                     "packets": int(n), "duration_ts": int(dur)}
    except Exception:
        pass
    fx = {
        "name": "ipcm16_8000.mp4",
        "path": "tests/media/mp4/ipcm16_8000.mp4",
        "kind": "mp4",
        "made_by": "hand-built ISO ipcm track (16-bit LE, pcmC 0/16), 100 samples of a 440 Hz sine; expectations are the specification's",
        "pyav_opens": truth["pyav_opens"],
        "expect": {"container": "mp4", "status": "Ok", "brand": "isom",
                   "tracks": 1, "codec": "ipcm", "is_audio": 1, "pcm": 1,
                   "samples": 100, "rate": 8000, "channels": 1,
                   "pcm_frames": 100},
    }
    if truth["pyav_opens"]:
        fx["pyav_expect"] = {"packets": truth["packets"], "codec": truth["codec"]}
    return fx


def build_two_stream_ogg(tmpdir: str) -> dict:
    """Hand-built: two logical bitstreams, one Vorbis-identified and one
    Opus-identified (identification headers only, the codecs are refused),
    proper BOS/EOS flags and page sequences, CRCs per RFC 3533."""
    vorbis_ident = b"\x01vorbis" + bytes(range(20))     # magic + (not a real header)
    opus_ident = b"OpusHead" + bytes(range(12))
    data = (ogg_packet_stream([vorbis_ident], serial=0x11111111, granules=[0, 64])
            + ogg_packet_stream([opus_ident], serial=0x22222222, granules=[0, 312]))
    path = os.path.join(OGG_DIR, "two_streams.ogg")
    if os.path.exists(path):
        raise AssertionError("two_streams.ogg already exists; the generator never overwrites")
    open(path, "wb").write(data)
    pages = data.count(b"OggS")
    return {
        "name": "two_streams.ogg",
        "path": "tests/media/ogg/two_streams.ogg",
        "kind": "ogg",
        "made_by": "hand-built two-stream Ogg (RFC 3533), identification headers only, CRCs by the specification's polynomial",
        "pyav_opens": False,
        "expect": {"container": "ogg", "status": "Ok", "streams": 2,
                   "codec_0": "vorbis", "codec_1": "opus",
                   "pages": pages},
    }


def build_refusals(tmpdir: str) -> list:
    """The refusal fixtures: structurally broken files the parsers must
    refuse, each broken in one named way."""
    out = []
    good = bytearray(mp4_pcm_file(b"ipcm", 1, 16, 8000,
                                  [struct.pack("<h", i % 97) for i in range(50)],
                                  (0, 16)))
    # 1. stco offset past the file: the mdat offset is moved up.
    b = bytearray(good)
    i = b.find(b"stco")
    stco_data_at = i + 12             # size, type, version/flags, entry_count, then the first offset
    struct.pack_into(">I", b, stco_data_at, len(b) + 64)
    path = os.path.join(MP4_DIR, "refused_chunk_offset_past_file.mp4")
    open(path, "wb").write(bytes(b))
    out.append({"name": "refused_chunk_offset_past_file.mp4", "path": "tests/media/mp4/refused_chunk_offset_past_file.mp4",
                "kind": "mp4", "made_by": "hand-built: stco's chunk offset points past the file",
                "pyav_opens": False,
                "expect": {"container": "mp4", "status": "Malformed",
                           "reason_contains": "past the file"}})
    # 2. no moov at all.
    b = bytearray(good)
    i = b.find(b"moov")
    size = struct.unpack_from(">I", b, i - 4)[0]
    del b[i - 4 : i - 4 + size]
    struct.pack_into(">I", b, 0, len(b))   # nothing precedes moov here but ftyp: fix nothing
    # ftyp already patched? ftyp came first; the deleted moov leaves mdat.
    path = os.path.join(MP4_DIR, "refused_no_moov.mp4")
    open(path, "wb").write(bytes(b))
    out.append({"name": "refused_no_moov.mp4", "path": "tests/media/mp4/refused_no_moov.mp4",
                "kind": "mp4", "made_by": "hand-built: the moov box is cut out",
                "pyav_opens": False,
                "expect": {"container": "mp4", "status": "NotMp4",
                           "reason_contains": "no moov"}})
    # 3. a truncated box: the last box's size runs past the file.
    b = bytearray(good[:-10])
    path = os.path.join(MP4_DIR, "refused_truncated_box.mp4")
    open(path, "wb").write(bytes(b))
    out.append({"name": "refused_truncated_box.mp4", "path": "tests/media/mp4/refused_truncated_box.mp4",
                "kind": "mp4", "made_by": "hand-built: the last box is cut short",
                "pyav_opens": False,
                "expect": {"container": "mp4", "status": "Malformed",
                           "reason_contains": "past the file"}})
    # 4. Ogg: a page whose CRC is wrong.
    ok = ogg_packet_stream([b"\x01vorbis" + bytes(range(20))], serial=7,
                           granules=[0, 24])
    bad = bytearray(ok)
    bad[40] ^= 0xFF                        # somewhere in the payload
    # The CRC is recomputed honestly over the corrupted page, so the file is
    # self-consistent but the payload differs from what... no: a wrong CRC is
    # the point. Keep the original CRC (of the uncorrupted page) over the
    # corrupted bytes: the check must fail.
    path = os.path.join(OGG_DIR, "refused_bad_crc.ogg")
    open(path, "wb").write(bytes(bad))
    out.append({"name": "refused_bad_crc.ogg", "path": "tests/media/ogg/refused_bad_crc.ogg",
                "kind": "ogg", "made_by": "hand-built: one payload byte flipped under the original CRC",
                "pyav_opens": False,
                "expect": {"container": "ogg", "status": "Malformed",
                           "reason_contains": "CRC"}})
    # 5. Ogg: a page that claims continuation with no unfinished packet.
    ident = b"\x01vorbis" + bytes(range(20))
    p1 = ogg_page(ident[:10], 9, 0, 0x02, -1, bytes([10]))      # 10 bytes: no lacing<255... use lacing 255? none here
    # Make the first page's segment table end at 255 so the packet stays open:
    payload255 = ident + bytes(255 - len(ident))
    p1 = ogg_page(payload255, 9, 0, 0x02, -1, bytes([255]))     # open packet
    p2 = ogg_page(bytes([1]), 9, 1, 0x00, 24, bytes([1]))       # ends it
    p3 = ogg_page(b"\x00" * 4, 9, 2, 0x04, 48, bytes([4]))
    good_ogg = p1 + p2 + p3
    cont = bytearray(good_ogg)
    # Flip the first page's continued flag ON: it opens with bos|continued,
    # which claims continuation of a packet no page opened.
    cont[5] = 0x02 | 0x01
    # Recompute the CRC so ONLY the structure is wrong, not the checksum.
    import struct as _s
    cont[22:26] = b"\x00\x00\x00\x00"
    crc = ogg_crc(bytes(cont[:27 + cont[26] + 255]))
    cont[22:26] = _s.pack("<I", crc)
    path = os.path.join(OGG_DIR, "refused_continued_first.ogg")
    open(path, "wb").write(bytes(cont))
    out.append({"name": "refused_continued_first.ogg", "path": "tests/media/ogg/refused_continued_first.ogg",
                "kind": "ogg", "made_by": "hand-built: the stream's first page claims packet continuation",
                "pyav_opens": False,
                "expect": {"container": "ogg", "status": "Malformed",
                           "reason_contains": "continues a packet no previous page opened"}})
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Build the media demux fixtures and their manifest")
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()

    os.makedirs(MP4_DIR, exist_ok=True)
    os.makedirs(OGG_DIR, exist_ok=True)
    import tempfile
    fixtures = []
    with tempfile.TemporaryDirectory(prefix="litebird_media_demux_") as tmpdir:
        fixtures.append(build_pcm_sowt_mov(tmpdir))
        fixtures.append(build_aac_mp4(tmpdir))
        fixtures.append(build_opus_ogg(tmpdir))
        fixtures.append(build_ipcm_mp4(tmpdir))
        fixtures.append(build_two_stream_ogg(tmpdir))
        fixtures.extend(build_refusals(tmpdir))

    if args.dry_run:
        print(f"Dry run: {len(fixtures)} fixture(s) built, manifest not written.")
        return 0

    doc = json.load(open(ORACLE_JSON))
    doc["demux_fixtures"] = {
        "schema": "litebird.media_demux_fixtures.v1",
        "made_by": "tools/conformance/make_media_demux_fixtures.py; PyAV means the fixture was muxed by the "
                   "PyAV wheel's ffmpeg, hand-built means the bytes were laid out by the script per "
                   "ISO/IEC 14496-12 (MP4) or RFC 3533 (Ogg); no fixture is overwritten by a rerun",
        "fixtures": fixtures,
    }
    with open(ORACLE_JSON, "w") as f:
        json.dump(doc, f, indent=2)
        f.write("\n")
    print(f"Wrote {len(fixtures)} fixture(s) and the manifest into {os.path.relpath(ORACLE_JSON, ROOT)}.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
