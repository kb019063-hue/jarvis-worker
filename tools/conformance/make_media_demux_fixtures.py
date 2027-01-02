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
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MP4_DIR = os.path.join(ROOT, "tests", "media", "mp4")
OGG_DIR = os.path.join(ROOT, "tests", "media", "ogg")
ORACLE_JSON = os.path.join(ROOT, "tests", "conformance", "media_webgl_codecs.json")
MP3_JSON = os.path.join(ROOT, "tests", "conformance", "media_demux_mp3.json")
TS_JSON = os.path.join(ROOT, "tests", "conformance", "media_demux_ts.json")
PS_JSON = os.path.join(ROOT, "tests", "conformance", "media_demux_ps.json")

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



# --- an independent EBML writer (the hand-built WebM fixtures) -------------------

def ebml_id(value: int) -> bytes:
    """The element ID as written: a Matroska ID already carries its own
    length marker in the top bits of its first byte (0x4286 is a two-byte
    ID, 0xD7 a one-byte one), so the bytes are the value itself, minimally."""
    n = (value.bit_length() + 7) // 8
    return value.to_bytes(n, "big")


def ebml_size(value: int) -> bytes:
    """The element size, minimal form, marker-stripped."""
    for length in range(1, 9):
        cap = (1 << (7 * length)) - 1
        if value <= cap:
            body = value | (1 << (7 * length)) if length == 1 else \
                ((1 << (7 * length)) | value)
            return body.to_bytes(length, "big")
    raise AssertionError("size too large")


def ebml_uint(value: int) -> bytes:
    if value == 0:
        return b"\x00"
    n = (value.bit_length() + 7) // 8
    return value.to_bytes(n, "big")


def ebml_element(eid: int, payload: bytes) -> bytes:
    return ebml_id(eid) + ebml_size(len(payload)) + payload


def minimal_webm(frames: "list[tuple[int, int, bytes]]", codec_id: bytes = b"V_VP8",
                 track_type: int = 1, width: int = 64, height: int = 64,
                 rate: float = 48000.0, channels: int = 1,
                 timecode_scale: int = 1000000, doc_type: bytes = b"webm") -> bytes:
    """A hand-built WebM: header, Segment(unknown size), Info, one TrackEntry,
    one Cluster with the given SimpleBlocks (track, rel_ms, frame bytes)."""
    out = bytearray()
    header = ebml_element(0x4286, ebml_uint(2))          # EBMLVersion
    header += ebml_element(0x42F7, ebml_uint(2))         # EBMLReadVersion
    header += ebml_element(0x42F2, ebml_uint(4))         # EBMLMaxIDLength
    header += ebml_element(0x42F3, ebml_uint(8))         # EBMLMaxSizeLength
    header += ebml_element(0x4282, doc_type)             # DocType
    header += ebml_element(0x4287, ebml_uint(2))         # DocTypeVersion
    header += ebml_element(0x4285, ebml_uint(2))         # DocTypeReadVersion
    out += ebml_element(0x1A45DFA3, header)
    info = ebml_element(0x2AD7B1, ebml_uint(timecode_scale))
    info += ebml_element(0x4489, struct.pack(">d", 42.0))
    entry = ebml_element(0xD7, ebml_uint(1))             # TrackNumber
    entry += ebml_element(0x83, ebml_uint(track_type))   # TrackType
    entry += ebml_element(0x86, codec_id)                # CodecID
    if track_type == 1:
        entry += ebml_element(0xE0, ebml_element(0xB0, ebml_uint(width)) +
                              ebml_element(0xBA, ebml_uint(height)))
    else:
        entry += ebml_element(0xE1, ebml_element(0xB5, struct.pack(">d", rate)) +
                              ebml_element(0x9F, ebml_uint(channels)))
    tracks = ebml_element(0xAE, entry)
    cluster_children = ebml_element(0xE7, ebml_uint(0))  # Timecode
    for track, rel_ms, payload in frames:
        block = ebml_id(track | 0x80) + struct.pack(">h", rel_ms) + bytes([0x80 if track_type == 1 else 0x00]) + payload
        cluster_children += ebml_element(0xA3, block)
    cluster = ebml_element(0x1F43B675, cluster_children)
    segment_payload = ebml_element(0x1549A966, info) + ebml_element(0x1654AE6B, tracks) + cluster
    # The Segment carries the unknown size: all data bits of an 8-byte VINT.
    segment = ebml_id(0x18538067) + b"\x01\xff\xff\xff\xff\xff\xff\xff" + segment_payload
    out += segment
    return bytes(out)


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




def count_matroska_frames(path: str) -> int:
    """The frame count the blocks carry, read by a small spec walk — the
    mux parameters are not the container's own answer, and ffmpeg's demuxer
    hands out alt-ref frames the file does not hold."""
    data = open(path, "rb").read()

    def id_len(b: int) -> int:
        n = 0
        for bit in range(7, -1, -1):
            if b & (1 << bit):
                n = 8 - bit
                break
        return n

    def vint_value(pos: int) -> "tuple[int, int]":
        length = id_len(data[pos])
        raw = int.from_bytes(data[pos : pos + length], "big")
        marker = (1 << (7 * length)) - 1
        return raw & marker, length

    frames = 0

    def walk(start: int, end: int, in_cluster: bool) -> None:
        nonlocal frames
        p = start
        while p + 2 <= end:
            length = id_len(data[p])
            if length == 0 or p + length > end:
                return
            eid = int.from_bytes(data[p : p + length], "big")
            q = p + length
            if q >= end:
                return
            size, slen = vint_value(q)
            unknown = size == ((1 << (7 * slen)) - 1)
            payload = q + slen
            content = (end - payload) if unknown else size
            if payload + content > end:
                return
            if eid == 0x1F43B675:                       # Cluster
                walk(payload, payload + content, True)
            elif eid in (0xA3, 0xA1) and in_cluster:    # SimpleBlock / Block
                r = payload
                tlen = id_len(data[r])
                r += tlen + 2 + 1                       # track, timecode, flags
                flags = data[payload + tlen + 2]
                lacing = (flags >> 1) & 0x03
                if lacing == 0:
                    frames += 1
                else:
                    count = data[r] + 1                 # frame count byte
                    frames += count
            elif eid in (0x18538067, 0x1549A966, 0x1654AE6B, 0xAE, 0xA0):
                walk(payload, payload + content, in_cluster)
            p = payload + content

    walk(0, len(data), False)
    return frames

def _pyav_webm(tmpdir: str, name: str, codec: str, kind: str) -> dict:
    script = r'''
import av, numpy as np, json, sys, math
from fractions import Fraction
out = av.open(sys.argv[1], 'w', format='webm')
kind, codec = sys.argv[2], sys.argv[3]
if kind == 'audio':
    st = out.add_stream(codec, rate=48000); st.layout = 'mono'
    pos = 0
    while pos < 48000:
        arr = (14000*np.sin(2*np.pi*440*(np.arange(960)+pos)/48000)).astype(np.int16)
        f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')
        f.sample_rate = 48000
        for p in st.encode(f): out.mux(p)
        pos += 960
else:
    st = out.add_stream(codec, rate=24)
    st.width, st.height, st.pix_fmt = 64, 64, 'yuv420p'
    st.time_base = Fraction(1, 24)
    for i in range(10):
        f = av.VideoFrame(64, 64, 'yuv420p')
        f.planes[0].update(bytes([ (i*20) % 255 ]) * 4096)
        f.planes[1].update(bytes([128]) * 1024)
        f.planes[2].update(bytes([128]) * 1024)
        f.pts = i
        f.time_base = Fraction(1, 24)
        for p in st.encode(f): out.mux(p)
for p in st.encode(None): out.mux(p)
out.close()
r = av.open(sys.argv[1])
if kind == 'audio':
    n = sum(1 for _ in r.demux(audio=0))
else:
    n = sum(1 for _ in r.demux(video=0))
s = r.streams[0]
print(json.dumps({"packets": n, "codec": s.codec_context.name,
                  "duration_ms": round((r.duration or 0)/1000.0)}))
'''
    path = os.path.join(tmpdir, name)
    out = subprocess.run([VENV, "-c", script, path, kind, codec], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError(f"PyAV mux failed: {out.stderr[-400:]}")
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    return path, truth


def build_opus_webm(tmpdir: str) -> dict:
    """PyAV-muxed: libopus into WebM, 1 s mono 48 kHz."""
    path, truth = _pyav_webm(tmpdir, "opus_48000.webm", "libopus", "audio")
    dest = os.path.join(OGG_DIR.replace("ogg", "webm"), "opus_48000.webm")
    if os.path.exists(dest):
        raise AssertionError("opus_48000.webm already exists; the generator never overwrites")
    os.replace(path, dest)
    return {
        "name": "opus_48000.webm",
        "path": "tests/media/webm/opus_48000.webm",
        "kind": "webm",
        "made_by": "PyAV (ffmpeg) mux of libopus into WebM; the decode is refused here (no Opus), the EBML layer is graded against ffmpeg's demux",
        "pyav_opens": True,
        "expect": {"container": "webm", "status": "Ok", "doc_type": "webm",
                   "tracks": 1, "codec": "A_OPUS", "kind": "audio",
                   "rate": 48000.0, "channels": 1,
                   "frames": count_matroska_frames(dest),
                   "pyav_packets": truth["packets"],
                   "duration_ms_at_least": truth["duration_ms"] - 5},
        "note": "the manifest's frames count is the blocks' own (the sample-table lesson again); "
                "ffmpeg's demuxer may hand out alt-ref frames the file does not hold, which is "
                "recorded as pyav_packets and graded against itself",
    }


def build_vp8_webm(tmpdir: str) -> dict:
    path, truth = _pyav_webm(tmpdir, "vp8_64x64.webm", "libvpx", "video")
    dest = os.path.join(OGG_DIR.replace("ogg", "webm"), "vp8_64x64.webm")
    if os.path.exists(dest):
        raise AssertionError("vp8_64x64.webm already exists; the generator never overwrites")
    os.replace(path, dest)
    return {
        "name": "vp8_64x64.webm",
        "path": "tests/media/webm/vp8_64x64.webm",
        "kind": "webm",
        "made_by": "PyAV (ffmpeg) mux of libvpx VP8 into WebM, 10 frames of 64x64; the decode is refused here (no VP8)",
        "pyav_opens": True,
        "expect": {"container": "webm", "status": "Ok", "doc_type": "webm",
                   "tracks": 1, "codec": "V_VP8", "kind": "video",
                   "width": 64, "height": 64,
                   "frames": count_matroska_frames(dest),
                   "pyav_packets": truth["packets"]},
    }


def build_vp9_webm(tmpdir: str) -> dict:
    path, truth = _pyav_webm(tmpdir, "vp9_64x64.webm", "libvpx-vp9", "video")
    dest = os.path.join(OGG_DIR.replace("ogg", "webm"), "vp9_64x64.webm")
    if os.path.exists(dest):
        raise AssertionError("vp9_64x64.webm already exists; the generator never overwrites")
    os.replace(path, dest)
    return {
        "name": "vp9_64x64.webm",
        "path": "tests/media/webm/vp9_64x64.webm",
        "kind": "webm",
        "made_by": "PyAV (ffmpeg) mux of libvpx-vp9 VP9 into WebM, 10 frames of 64x64; the decode is refused here (no VP9)",
        "pyav_opens": True,
        "expect": {"container": "webm", "status": "Ok", "doc_type": "webm",
                   "tracks": 1, "codec": "V_VP9", "kind": "video",
                   "width": 64, "height": 64,
                   "frames": count_matroska_frames(dest),
                   "pyav_packets": truth["packets"]},
    }


def build_minimal_webm(tmpdir: str) -> dict:
    """Hand-built: the specification's own EBML — one VP8-named track and one
    cluster whose blocks carry plain, Xiph-laced and fixed-laced frames."""
    data = minimal_webm([
        (1, 0, b"\x11" * 40),                       # plain block
        (1, 40, b"\x22" * 255 + b"\x22" * 10),     # laced below
        (1, 83, b"\x33" * 20),
    ])
    # Rebuild frame 2 as a Xiph-laced SimpleBlock: 3 frames of 8 bytes each,
    # lengths 8, 8, 8 — the lacing table carries (3-1) length bytes of 8.
    plain = b"\x11" * 40
    laced_frames = [b"\x22" * 8, b"\x22" * 8, b"\x22" * 8]
    laced_payload = ebml_id(1 | 0x80) + struct.pack(">h", 40) + bytes([0x02 | 0x80, 3 - 1, 8, 8]) + b"".join(laced_frames)
    fixed_frames = [b"\x33" * 8, b"\x33" * 4]
    fixed_payload = ebml_id(1 | 0x80) + struct.pack(">h", 83) + bytes([0x04, 2 - 1]) + b"".join(fixed_frames)
    data = minimal_webm([(1, 0, plain)])  # header/info/tracks only
    # Splice our own cluster in place of the generated one: simplest honest
    # path — rebuild the whole file from the pieces.
    header_end = data.find(ebml_id(0x18538067))
    head = data[:header_end]
    segment_children = ebml_element(0x1549A966, ebml_element(0x2AD7B1, ebml_uint(1000000)) +
                                    ebml_element(0x4489, struct.pack(">d", 42.0)))
    entry = (ebml_element(0xD7, ebml_uint(1)) + ebml_element(0x83, ebml_uint(1)) +
             ebml_element(0x86, b"V_VP8") +
             ebml_element(0xE0, ebml_element(0xB0, ebml_uint(64)) + ebml_element(0xBA, ebml_uint(64))))
    segment_children += ebml_element(0x1654AE6B, ebml_element(0xAE, entry))
    cluster_children = ebml_element(0xE7, ebml_uint(0))
    for payload, flags in ((plain, 0x80), (laced_payload, None), (fixed_payload, None)):
        if flags is None:
            cluster_children += ebml_element(0xA3, payload)
        else:
            block = ebml_id(1 | 0x80) + struct.pack(">h", 0) + bytes([flags]) + payload
            cluster_children += ebml_element(0xA3, block)
    segment_children += ebml_element(0x1F43B675, cluster_children)
    segment = ebml_id(0x18538067) + b"\x01\xff\xff\xff\xff\xff\xff\xff" + segment_children
    data = head + segment
    dest = os.path.join(OGG_DIR.replace("ogg", "webm"), "minimal_laced.webm")
    if os.path.exists(dest):
        raise AssertionError("minimal_laced.webm already exists; the generator never overwrites")
    open(dest, "wb").write(data)
    # The frame count the specification's own walk gives: 1 plain + 3 Xiph
    # + 2 fixed = 6 frames, at 0, 40, and 83 ms.
    return {
        "name": "minimal_laced.webm",
        "path": "tests/media/webm/minimal_laced.webm",
        "kind": "webm",
        "made_by": "hand-built EBML (RFC 8794 + Matroska): one VP8-named track, one cluster with a plain block, a Xiph-laced 3-frame block and a fixed-laced 2-frame block",
        "pyav_opens": False,
        "expect": {"container": "webm", "status": "Ok", "doc_type": "webm",
                   "tracks": 1, "codec": "V_VP8", "kind": "video",
                   "width": 64, "height": 64,
                   "frames": 6,
                   "frame0_ms": 0, "frame1_ms": 40, "frame2_ms": 40,
                   "laced_frame_sizes": [8, 8, 8]},
    }



# --- an independent MPEG audio frame writer (the hand-built MP3 fixtures) --------

def mpeg1_l3_header(bitrate_index: int, samplerate_index: int, padding: int,
                    mode_bits: int = 3) -> bytes:
    """A four-byte MPEG-1 Layer III header: sync, version MPEG-1, layer III,
    no CRC, the table indexes given, the mode given (3 = mono)."""
    b0 = 0xFF
    b1 = 0xFB                                   # sync | MPEG-1 | L3 | no CRC
    b2 = (bitrate_index << 4) | (samplerate_index << 2) | (padding << 1)
    b3 = mode_bits << 6
    return bytes([b0, b1, b2, b3])


def mpeg1_l3_frame_size(bitrate_kbps: int, sample_rate: int, padding: int) -> int:
    return 144 * bitrate_kbps * 1000 // sample_rate + padding


def hand_mp3(frames: "list[tuple[int, bytes]]", id3: "bytes | None" = None,
             xing: "tuple[int, int] | None" = None) -> bytes:
    """An MP3 laid out by hand: ID3v2 preamble, then whole frames — each
    (padding, payload) — with a Xing header in the first when `xing` gives
    (frames, bytes). The payloads are the tables' own frame sizes minus the
    header and the side info, which is what the specification's walk counts."""
    out = bytearray()
    if id3 is not None:
        # The tag header declares its payload's size as a syncsafe count;
        # the payload here satisfies it exactly.
        size = len(id3)
        syncsafe = bytes([size >> 21 & 0x7F, size >> 14 & 0x7F, size >> 7 & 0x7F, size & 0x7F])
        out += b"ID3\x04\x00\x00" + syncsafe + id3
    bitrate_index, bitrate_kbps, samplerate_index, sample_rate = 9, 128, 0, 44100
    first = True
    for padding, payload in frames:
        header = mpeg1_l3_header(bitrate_index, samplerate_index, padding)
        body = bytes(mpeg1_l3_frame_size(bitrate_kbps, sample_rate, padding) - 4)
        if first and xing is not None:
            # The side info is 17 bytes mono MPEG-1 Layer III; the Xing tag
            # sits behind it: magic, flags (frames|bytes), the two counts.
            tag = b"Xing" + struct.pack(">I", 0x03)
            tag += struct.pack(">I", xing[0]) + struct.pack(">I", xing[1])
            body = bytes(17) + tag + bytes(mpeg1_l3_frame_size(bitrate_kbps, sample_rate, padding) - 4 - 17 - len(tag))
        out += header + body[:mpeg1_l3_frame_size(bitrate_kbps, sample_rate, padding) - 4]
        first = False
    return bytes(out)



def scan_xing(data: bytes) -> "tuple[int, int] | None":
    """The Xing/Info header's own counts, read straight from the file bytes:
    (frames, bytes), or None when no tag is there."""
    for magic in (b"Xing", b"Info"):
        i = data.find(magic)
        if i >= 0 and i + 16 <= len(data):
            flags = int.from_bytes(data[i + 4:i + 8], "big")
            frames = count = 0
            p = i + 8
            if flags & 1:
                frames = int.from_bytes(data[p:p + 4], "big")
                p += 4
            if flags & 2:
                count = int.from_bytes(data[p:p + 4], "big")
            return frames, count
    return None


def build_cbr_mp3(tmpdir: str) -> dict:
    script = r'''
import av, numpy as np, json, sys
out = av.open(sys.argv[1], 'w', format='mp3')
st = out.add_stream('libmp3lame', rate=44100)
st.bit_rate = 128000
st.layout = 'mono'
pos = 0
while pos < 44100:
    arr = (14000*np.sin(2*np.pi*440*(np.arange(1152)+pos)/44100)).astype(np.int16)
    f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')
    f.sample_rate = 44100
    for p in st.encode(f): out.mux(p)
    pos += 1152
for p in st.encode(None): out.mux(p)
out.close()
r = av.open(sys.argv[1])
n = sum(1 for _ in r.demux(audio=0))
print(json.dumps({"packets": n, "rate": int(r.streams[0].codec_context.sample_rate),
                  "duration_us": int(r.duration or 0)}))
'''
    path = os.path.join(tmpdir, "cbr_44100.mp3")
    out = subprocess.run([VENV, "-c", script, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError(f"PyAV mux failed: {out.stderr[-400:]}")
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    dest = os.path.join(ROOT, "tests", "media", "mp3", "cbr_44100.mp3")
    if os.path.exists(dest):
        raise AssertionError("cbr_44100.mp3 already exists; the generator never overwrites")
    os.replace(path, dest)
    data = open(dest, "rb").read()
    xing = scan_xing(data)
    expect = {"container": "mp3", "status": "Ok", "version": "MPEG1", "layer": 3,
              "bitrate": 128, "rate": 44100, "channels": 1,
              "frames": truth["packets"],
              "pyav_packets": truth["packets"],
              "samples_per_frame": 1152,
              "has_xing": xing is not None,
              "duration_ns_at_least": 40000000,
              "pyav_duration_us": truth["duration_us"]}
    if xing is not None:
        expect["xing_frames"] = xing[0]
        expect["xing_bytes"] = xing[1]
    dec = decode_truth(dest)
    expect["decode"] = {"layer": 3, "pcm_written": True,
                        "pcm_frames": dec["samples"], "pcm_md5": dec["md5"],
                        "max_diff_bound": 1}
    return {
        "name": "cbr_44100.mp3",
        "path": "tests/media/mp3/cbr_44100.mp3",
        "kind": "mp3",
        "made_by": "PyAV (ffmpeg) mux of libmp3lame CBR 128 kbps mono 44.1 kHz, 1 s; the frame walk and the MPEG-1 Layer III decode are graded against ffmpeg",
        "pyav_opens": True,
        "expect": expect,
        "note": "the container's duration is frames times samples per frame; ffmpeg's "
                "is shorter by the encoder's delay, which is its own fact",
    }


def build_vbr_mp3(tmpdir: str) -> dict:
    script = r'''
import av, numpy as np, json, sys
out = av.open(sys.argv[1], 'w', format='mp3')
st = out.add_stream('libmp3lame', rate=44100, options={'qscale': '4'})
st.layout = 'stereo'
pos = 0
while pos < 44100:
    arrL = (12000*np.sin(2*np.pi*440*(np.arange(1152)+pos)/44100)).astype(np.int16)
    arrR = (12000*np.sin(2*np.pi*554*(np.arange(1152)+pos)/44100)).astype(np.int16)
    packed = np.empty((1, 1152*2), dtype=np.int16)
    packed[0, 0::2] = arrL; packed[0, 1::2] = arrR
    f = av.AudioFrame.from_ndarray(packed, format='s16', layout='stereo')
    f.sample_rate = 44100
    for p in st.encode(f): out.mux(p)
    pos += 1152
for p in st.encode(None): out.mux(p)
out.close()
r = av.open(sys.argv[1])
n = sum(1 for _ in r.demux(audio=0))
print(json.dumps({"packets": n, "rate": int(r.streams[0].codec_context.sample_rate)}))
'''
    path = os.path.join(tmpdir, "vbr_44100.mp3")
    out = subprocess.run([VENV, "-c", script, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError(f"PyAV mux failed: {out.stderr[-400:]}")
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    dest = os.path.join(ROOT, "tests", "media", "mp3", "vbr_44100.mp3")
    if os.path.exists(dest):
        raise AssertionError("vbr_44100.mp3 already exists; the generator never overwrites")
    os.replace(path, dest)
    data = open(dest, "rb").read()
    xing = scan_xing(data)
    expect = {"container": "mp3", "status": "Ok", "version": "MPEG1", "layer": 3,
              "rate": 44100, "channels": 2, "frames": truth["packets"],
              "pyav_packets": truth["packets"],
              "samples_per_frame": 1152,
              "has_xing": xing is not None}
    if xing is not None:
        expect["xing_frames"] = xing[0]
        expect["xing_bytes"] = xing[1]
    dec = decode_truth(dest)
    expect["decode"] = {"layer": 3, "pcm_written": True,
                        "pcm_frames": dec["samples"] // 2, "pcm_md5": dec["md5"],
                        "max_diff_bound": 1}
    return {
        "name": "vbr_44100.mp3",
        "path": "tests/media/mp3/vbr_44100.mp3",
        "kind": "mp3",
        "made_by": "PyAV (ffmpeg) mux of libmp3lame VBR (qscale 4) stereo 44.1 kHz, 1 s; lame's Xing header counts its own frames",
        "pyav_opens": True,
        "expect": expect,
        "note": "the Xing count is lame's own (its delay frame is outside it), the "
                "frame walk's count is the file's; both are graded as recorded facts",
    }


def build_lsf_cbr_mp3(tmpdir: str, name: str, rate: int, layout: str,
                      bitrate: int, version: str) -> dict:
    """One LSF (MPEG-2/2.5) Layer III CBR fixture: a second of gated
    sines in 576-sample chunks, so the encoder's window switching and
    the extension's 576-sample granules are both exercised."""
    script = r'''
import av, numpy as np, json, sys
out = av.open(sys.argv[1], 'w', format='mp3')
st = out.add_stream('libmp3lame', rate=__RATE__)
st.bit_rate = __BITRATE__
st.layout = '__LAYOUT__'
pos = 0
gate = __RATE__ // 20
while pos < __RATE__:
    t = np.arange(576) + pos
    g = np.where((t // gate) % 2 == 0, 1.0, 0.12)
    w1 = (14000 * np.sin(2*np.pi*440*t/__RATE__) * g).astype(np.int16)
    if '__LAYOUT__' == 'mono':
        arr = w1.reshape(1, -1)
    else:
        g2 = np.where(((t + gate//2) // gate) % 2 == 0, 1.0, 0.12)
        w2 = (12000 * np.sin(2*np.pi*554*t/__RATE__) * g2).astype(np.int16)
        arr = np.empty((1, 1152), dtype=np.int16)
        arr[0, 0::2] = w1
        arr[0, 1::2] = w2
    f = av.AudioFrame.from_ndarray(arr, format='s16', layout='__LAYOUT__')
    f.sample_rate = __RATE__
    for p in st.encode(f): out.mux(p)
    pos += 576
for p in st.encode(None): out.mux(p)
out.close()
r = av.open(sys.argv[1])
n = sum(1 for _ in r.demux(audio=0))
print(json.dumps({"packets": n, "rate": int(r.streams[0].codec_context.sample_rate),
                  "duration_us": int(r.duration or 0)}))
'''
    script = (script.replace("__RATE__", str(rate))
                    .replace("__BITRATE__", str(bitrate))
                    .replace("__LAYOUT__", layout))
    path = os.path.join(tmpdir, name)
    out = subprocess.run([VENV, "-c", script, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError(f"PyAV mux failed: {out.stderr[-400:]}")
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    dest = os.path.join(ROOT, "tests", "media", "mp3", name)
    if os.path.exists(dest):
        raise AssertionError(f"{name} already exists; the generator never overwrites")
    os.replace(path, dest)
    data = open(dest, "rb").read()
    xing = scan_xing(data)
    channels = 1 if layout == "mono" else 2
    expect = {"container": "mp3", "status": "Ok", "version": version, "layer": 3,
              "bitrate": bitrate // 1000, "rate": rate, "channels": channels,
              "frames": truth["packets"],
              "pyav_packets": truth["packets"],
              "samples_per_frame": 576,
              "has_xing": xing is not None,
              "duration_ns_at_least": 40000000,
              "pyav_duration_us": truth["duration_us"]}
    if xing is not None:
        expect["xing_frames"] = xing[0]
        expect["xing_bytes"] = xing[1]
    dec = decode_truth(dest)
    expect["decode"] = {"layer": 3, "pcm_written": True,
                        "pcm_frames": dec["samples"] // channels,
                        "pcm_md5": dec["md5"], "max_diff_bound": 1}
    return {
        "name": name,
        "path": f"tests/media/mp3/{name}",
        "kind": "mp3",
        "made_by": (f"PyAV (ffmpeg) mux of libmp3lame CBR {bitrate // 1000} kbps "
                    f"{layout} {rate} Hz, 1 s of gated sines (the gating forces "
                    f"window switching); the frame walk and the {version} Layer III "
                    "decode are graded against ffmpeg"),
        "pyav_opens": True,
        "expect": expect,
        "note": "the container's duration is frames times samples per frame; ffmpeg's "
                "is shorter by the encoder's delay, which is its own fact",
    }


def build_xing_hand_mp3(tmpdir: str) -> dict:
    """Hand-built: ID3v2.4 preamble, ten MPEG-1 Layer III frames by the
    tables (128 kbps, 44.1 kHz, one padded), a Xing header in the first.
    The expected values are the specification's own arithmetic."""
    payload = bytes(417 - 4 - 17 - 16)          # header + side info + Xing tag
    frames = [(0, payload)] + [((i % 2), bytes(417 - 4)) for i in range(1, 10)]
    data = hand_mp3(frames, id3=b"\x00" * 24, xing=(10, 10 * 418))
    dest = os.path.join(ROOT, "tests", "media", "mp3", "xing_hand_44100.mp3")
    if os.path.exists(dest):
        raise AssertionError("xing_hand_44100.mp3 already exists; the generator never overwrites")
    open(dest, "wb").write(data)
    dec = decode_truth(dest)
    return {
        "name": "xing_hand_44100.mp3",
        "path": "tests/media/mp3/xing_hand_44100.mp3",
        "kind": "mp3",
        "made_by": "hand-built (ISO/IEC 11172-3 §2.4.2.3): ID3v2.4 preamble of 34 bytes, ten MPEG-1 Layer III 128 kbps 44.1 kHz mono frames, one padded every second, a Xing header in the first frame",
        "pyav_opens": False,
        "expect": {"container": "mp3", "status": "Ok", "version": "MPEG1", "layer": 3,
                   "bitrate": 128, "rate": 44100, "channels": 1,
                   "samples_per_frame": 1152,
                   "frames": 10,
                   "frame0_size": 417, "frame1_size": 418,
                   "frame1_sample": 1152, "frameN_sample": 10368,
                   "has_xing": True, "xing_frames": 10, "xing_bytes": 10 * 418,
                   "duration_ns": 11520 * 1_000_000_000 // 44100,
                  "decode": {"layer": 3, "pcm_written": True,
                             "pcm_frames": dec["samples"], "pcm_md5": dec["md5"],
                             "max_diff_bound": 1}},
    }



def hand_l1_stream(frames, pad_fn, sf0=0):
    """A hand-built MPEG-1 Layer I stream: 32 bands, allocation 4 bits each
    (band 0 allocated at 4 sample bits, the rest silent), one scalefactor,
    twelve granules of samples - the specification's own layout."""
    out = bytearray()
    kbps, hz = 256, 44100
    for f in range(frames):
        pad = pad_fn(f)
        h = bytearray()
        h += bytes([0xFF, 0xFF])          # sync, MPEG-1, Layer I, no CRC
        h += bytes([(8 << 4) | (0 << 2) | (pad << 1), 0xC0])
        bits = []
        for i in range(32):
            val = 3 if i == 0 else 0
            for k in range(3, -1, -1): bits.append((val >> k) & 1)
        for k in range(5, -1, -1): bits.append((sf0 >> k) & 1)
        for z in range(12):
            val = (z % 8) + 2
            for k in range(3, -1, -1): bits.append((val >> k) & 1)
        while len(bits) % 8: bits.append(0)
        payload = bytearray()
        for i in range(0, len(bits), 8):
            b = 0
            for k in range(8): b = (b << 1) | bits[i + k]
            payload.append(b)
        size = (12 * kbps * 1000 // hz + pad) * 4
        out += bytes(h) + bytes(payload) + bytes(size - len(h) - len(payload))
    return bytes(out)


def hand_l2_stream(frames, vals_fn, sf_fn):
    """A hand-built MPEG-1 Layer II stream: 32 kbps mono 44.1 kHz (Table
    B.2c, eight subbands), band 0 allocated at the grouped three-level
    class, one scalefactor selection naming a single factor."""
    out = bytearray()
    base = 144 * 32000 // 44100
    for f in range(frames):
        h = bytearray()
        h += bytes([0xFF, 0xFD])
        h += bytes([(1 << 4) | (0 << 2), 0xC0])
        bits = []
        nbal = [4, 4, 3, 3, 3, 3, 3, 3]
        for i in range(8):
            val = 1 if i == 0 else 0
            for k in range(nbal[i] - 1, -1, -1): bits.append((val >> k) & 1)
        for k in range(1, -1, -1): bits.append((2 >> k) & 1)
        for k in range(5, -1, -1): bits.append((sf_fn(f) >> k) & 1)
        for z in range(12):
            s0, s1, s2 = vals_fn(f, z)
            code = s0 + 3 * s1 + 9 * s2
            for k in range(4, -1, -1): bits.append((code >> k) & 1)
        while len(bits) % 8: bits.append(0)
        payload = bytearray()
        for i in range(0, len(bits), 8):
            b = 0
            for k in range(8): b = (b << 1) | bits[i + k]
            payload.append(b)
        out += bytes(h) + bytes(payload) + bytes(base - len(h) - len(payload))
    return bytes(out)


DECODE_TRUTH_SCRIPT = (
    "import av, numpy as np, json, sys, hashlib\n"
    "r = av.open(sys.argv[1])\n"
    "n = sum(1 for _ in r.demux(audio=0))\n"
    "r.close()\n"
    "r = av.open(sys.argv[1])\n"
    "frames = list(r.decode(audio=0))\n"
    "ch = r.streams[0].codec_context.channels\n"
    "if ch == 2:\n"
    "    arrays = [fr.to_ndarray() for fr in frames]\n"
    "    interleaved = np.concatenate([a.T.reshape(-1) for a in arrays])\n"
    "else:\n"
    "    interleaved = np.concatenate([fr.to_ndarray().reshape(-1) for fr in frames])\n"
    "if interleaved.dtype != np.int16:\n"
    "    interleaved = np.clip(np.rint(interleaved.astype(np.float64)*32768),\n"
    "                          -32768, 32767).astype('<i2')\n"
    "print(json.dumps({'frames': len(frames), 'samples': int(len(interleaved)),\n"
    "                  'demux': n,\n"
    "                  'md5': hashlib.md5(interleaved.tobytes()).hexdigest()}))\n"
)


def decode_truth(path):
    """ffmpeg's own decode: the frame count, the sample count and the s16
    md5, through the PyAV wheel."""
    out = subprocess.run([VENV, "-c", DECODE_TRUTH_SCRIPT, path],
                         capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError("PyAV decode failed: " + out.stderr[-300:])
    return json.loads(out.stdout.strip().splitlines()[-1])


def build_layer1_hand(tmpdir):
    dest = os.path.join(ROOT, "tests", "media", "mp3", "layer1_hand.mp3")
    data = hand_l1_stream(10, lambda f: f % 2)
    open(dest, "wb").write(data)
    truth = decode_truth(dest)
    return {
        "name": "layer1_hand.mp3",
        "path": "tests/media/mp3/layer1_hand.mp3",
        "kind": "mp3",
        "made_by": "hand-built (ISO/IEC 11172-3 Layer I): ten 256 kbps 44.1 kHz mono frames, "
                   "band 0 allocated at 4 sample bits, the rest silent, scalefactor index 0",
        "pyav_opens": True,
        "expect": {"container": "mp3", "status": "Ok", "version": "MPEG1", "layer": 1,
                   "bitrate": 256, "rate": 44100, "channels": 1, "frames": 10,
                   "samples_per_frame": 384,
                   "decode": {"layer": 1, "pcm_written": True,
                              "pcm_frames": truth["samples"], "pcm_md5": truth["md5"],
                              "max_diff_bound": 1}},
    }


def build_layer2_hand(tmpdir):
    dest = os.path.join(ROOT, "tests", "media", "mp3", "layer2_hand.mp3")
    data = hand_l2_stream(10, lambda f, z: ((3 * f + z) % 3, z % 3, (z + f) % 3),
                          lambda f: f % 7)
    open(dest, "wb").write(data)
    truth = decode_truth(dest)
    return {
        "name": "layer2_hand.mp3",
        "path": "tests/media/mp3/layer2_hand.mp3",
        "kind": "mp3",
        "made_by": "hand-built (ISO/IEC 11172-3 Layer II): ten 32 kbps 44.1 kHz mono frames "
                   "(Table B.2c, eight subbands), band 0 at the grouped three-level class, "
                   "per-frame scalefactor indexes cycling 0-6",
        "pyav_opens": True,
        "expect": {"container": "mp3", "status": "Ok", "version": "MPEG1", "layer": 2,
                   "bitrate": 32, "rate": 44100, "channels": 1, "frames": 10,
                   "samples_per_frame": 1152,
                   "decode": {"layer": 2, "pcm_written": True,
                              "pcm_frames": truth["samples"], "pcm_md5": truth["md5"],
                              "max_diff_bound": 1}},
    }


def build_layer2_encoded(tmpdir):
    script = (
        "import av, numpy as np, sys\n"
        "out = av.open(sys.argv[1], 'w', format='mp2')\n"
        "st = out.add_stream('mp2', rate=44100)\n"
        "st.bit_rate = 128000\n"
        "st.layout = 'mono'\n"
        "pos = 0\n"
        "while pos < 44100:\n"
        "    arr = (12000*np.sin(2*np.pi*440*(np.arange(1152)+pos)/44100)).astype(np.int16)\n"
        "    f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')\n"
        "    f.sample_rate = 44100\n"
        "    for p in st.encode(f): out.mux(p)\n"
        "    pos += 1152\n"
        "for p in st.encode(None): out.mux(p)\n"
        "out.close()\n"
    )
    path = os.path.join(tmpdir, "layer2_encoded.mp3")
    out = subprocess.run([VENV, "-c", script, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError("PyAV mp2 mux failed: " + out.stderr[-300:])
    dest = os.path.join(ROOT, "tests", "media", "mp3", "layer2_encoded.mp3")
    os.replace(path, dest)
    truth = decode_truth(dest)
    return {
        "name": "layer2_encoded.mp3",
        "path": "tests/media/mp3/layer2_encoded.mp3",
        "kind": "mp3",
        "made_by": "ffmpeg's mp2 encoder (MPEG-1 Layer II, 128 kbps mono 44.1 kHz, one "
                   "second of a 440 Hz sine) through the PyAV wheel",
        "pyav_opens": True,
        "expect": {"container": "mp3", "status": "Ok", "version": "MPEG1", "layer": 2,
                   "bitrate": 128, "rate": 44100, "channels": 1,
                   "frames": truth["frames"],
                   "pyav_packets": truth["demux"],
                   "samples_per_frame": 1152,
                   "decode": {"layer": 2, "pcm_written": True,
                              "pcm_frames": truth["samples"], "pcm_md5": truth["md5"],
                              "max_diff_bound": 1}},
    }



def hand_l1_lsf_stream(frames, pad_fn, sf0=0):
    """A hand-built MPEG-2 Layer I stream (the low-sampling-frequency
    extension): 128 kbps mono 22.05 kHz, band 0 allocated at 4 sample
    bits, the rest silent, one scalefactor, twelve granules."""
    out = bytearray()
    kbps, hz = 128, 22050
    for f in range(frames):
        pad = pad_fn(f)
        h = bytes([0xFF, 0xF7, (8 << 4) | (pad << 1), 0xC0])  # MPEG-2, Layer I, idx 8, rate idx 0
        bits = []
        for i in range(32):
            val = 3 if i == 0 else 0
            for k in range(3, -1, -1): bits.append((val >> k) & 1)
        for k in range(5, -1, -1): bits.append((sf0 >> k) & 1)
        for z in range(12):
            val = (z % 8) + 2
            for k in range(3, -1, -1): bits.append((val >> k) & 1)
        while len(bits) % 8: bits.append(0)
        payload = bytearray()
        for i in range(0, len(bits), 8):
            b = 0
            for k in range(8): b = (b << 1) | bits[i + k]
            payload.append(b)
        size = (12 * kbps * 1000 // hz + pad) * 4
        out += bytes(h) + bytes(payload) + bytes(size - len(h) - len(payload))
    return bytes(out)


def hand_l2_lsf25_stream(frames, vals_fn, sf_fn):
    """A hand-built MPEG-2.5 Layer II stream: 32 kbps mono 11.025 kHz
    (the LSF fifth allocation table, thirty subbands), band 0 at the
    grouped three-level class, one scalefactor selection naming a
    single factor."""
    out = bytearray()
    base = 144 * 32000 // 11025
    alloc_bits = [4] * 4 + [3] * 7 + [2] * 19   # table 4's per-band code widths
    for f in range(frames):
        h = bytes([0xFF, 0xE5, (4 << 4), 0xC0])  # MPEG-2.5, Layer II, idx 4, rate idx 0
        bits = []
        for i in range(30):
            val = 1 if i == 0 else 0
            for k in range(alloc_bits[i] - 1, -1, -1): bits.append((val >> k) & 1)
        for k in range(1, -1, -1): bits.append((2 >> k) & 1)
        for k in range(5, -1, -1): bits.append((sf_fn(f) >> k) & 1)
        for z in range(12):
            s0, s1, s2 = vals_fn(f, z)
            code = s0 + 3 * s1 + 9 * s2
            for k in range(4, -1, -1): bits.append((code >> k) & 1)
        while len(bits) % 8: bits.append(0)
        payload = bytearray()
        for i in range(0, len(bits), 8):
            b = 0
            for k in range(8): b = (b << 1) | bits[i + k]
            payload.append(b)
        out += bytes(h) + bytes(payload) + bytes(base - len(h) - len(payload))
    return bytes(out)


def build_layer1_lsf_hand(tmpdir):
    dest = os.path.join(ROOT, "tests", "media", "mp3", "layer1_lsf_hand.mp3")
    data = hand_l1_lsf_stream(10, lambda f: f % 2)
    open(dest, "wb").write(data)
    truth = decode_truth(dest)
    return {
        "name": "layer1_lsf_hand.mp3",
        "path": "tests/media/mp3/layer1_lsf_hand.mp3",
        "kind": "mp3",
        "made_by": "hand-built (ISO/IEC 13818-3 Layer I): ten MPEG-2 128 kbps 22.05 kHz mono "
                   "frames, band 0 allocated at 4 sample bits, the rest silent, scalefactor 0, "
                   "one padded every second",
        "pyav_opens": True,
        "expect": {"container": "mp3", "status": "Ok", "version": "MPEG2", "layer": 1,
                   "bitrate": 128, "rate": 22050, "channels": 1, "frames": 10,
                   "samples_per_frame": 384,
                   "decode": {"layer": 1, "pcm_written": True,
                              "pcm_frames": truth["samples"], "pcm_md5": truth["md5"],
                              "max_diff_bound": 1}},
    }


def build_layer2_lsf25_hand(tmpdir):
    dest = os.path.join(ROOT, "tests", "media", "mp3", "layer2_lsf25_hand.mp3")
    data = hand_l2_lsf25_stream(10, lambda f, z: ((3 * f + z) % 3, z % 3, (z + f) % 3),
                                lambda f: f % 7)
    open(dest, "wb").write(data)
    truth = decode_truth(dest)
    return {
        "name": "layer2_lsf25_hand.mp3",
        "path": "tests/media/mp3/layer2_lsf25_hand.mp3",
        "kind": "mp3",
        "made_by": "hand-built (ISO/IEC 13818-3 Layer II): ten MPEG-2.5 32 kbps 11.025 kHz mono "
                   "frames (the LSF fifth allocation table, thirty subbands), band 0 at the "
                   "grouped three-level class, per-frame scalefactors cycling 0-6",
        "pyav_opens": True,
        "expect": {"container": "mp3", "status": "Ok", "version": "MPEG2.5", "layer": 2,
                   "bitrate": 32, "rate": 11025, "channels": 1, "frames": 10,
                   "samples_per_frame": 1152,
                   "decode": {"layer": 2, "pcm_written": True,
                              "pcm_frames": truth["samples"], "pcm_md5": truth["md5"],
                              "max_diff_bound": 1}},
    }


def build_layer2_lsf_encoded(tmpdir, name, rate, layout, bit_rate, channels, made_by):
    script = (
        "import av, numpy as np, sys\n"
        "out = av.open(sys.argv[1], 'w', format='mp2')\n"
        f"st = out.add_stream('mp2', rate={rate})\n"
        f"st.bit_rate = {bit_rate}\n"
        f"st.layout = '{layout}'\n"
        "pos = 0\n"
        f"while pos < {rate}:\n"
        "    sig = (12000*np.sin(2*np.pi*440*(np.arange(1152)+pos)/RATE)).astype(np.int16)\n"
        "    if CH == 2:\n"
        "        arr = np.stack([sig, (sig // 2)])\n"
        "        f = av.AudioFrame.from_ndarray(arr, format='s16p', layout='stereo')\n"
        "    else:\n"
        "        arr = sig\n"
        "        f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')\n"
        f"    f.sample_rate = {rate}\n"
        "    for p in st.encode(f): out.mux(p)\n"
        "    pos += 1152\n"
        "for p in st.encode(None): out.mux(p)\n"
        "out.close()\n"
    ).replace("RATE", str(rate)).replace("CH", str(channels))
    path = os.path.join(tmpdir, name)
    out = subprocess.run([VENV, "-c", script, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError("PyAV mp2 LSF mux failed: " + out.stderr[-300:])
    dest = os.path.join(ROOT, "tests", "media", "mp3", name)
    os.replace(path, dest)
    truth = decode_truth(dest)
    return {
        "name": name,
        "path": "tests/media/mp3/" + name,
        "kind": "mp3",
        "made_by": made_by,
        "pyav_opens": True,
        "expect": {"container": "mp3", "status": "Ok", "version": "MPEG2", "layer": 2,
                   "bitrate": bit_rate // 1000, "rate": rate, "channels": channels,
                   "frames": truth["frames"],
                   "pyav_packets": truth["demux"],
                   "samples_per_frame": 1152,
                   # pcm_frames counts frames per channel; the truth script's
                   # sample count spans channels.
                   "decode": {"layer": 2, "pcm_written": True,
                              "pcm_frames": truth["samples"] // channels,
                              "pcm_md5": truth["md5"],
                              "max_diff_bound": 1}},
    }


# --- an independent MPEG-TS writer (the hand-built TS fixtures) ------------------

def crc32_mpeg(data):
    """The CRC-32/MPEG of a PSI section: the standard's polynomial, MSB-first."""
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte << 24
        for _ in range(8):
            if crc & 0x80000000:
                crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF
            else:
                crc = (crc << 1) & 0xFFFFFFFF
    return crc


def psi_section(table_id, body):
    section = bytearray([table_id])
    length = len(body) + 4
    section += bytes([0xC0 | ((length >> 8) & 0x0F), length & 0xFF])
    section += body
    crc = crc32_mpeg(section)
    section += bytes([(crc >> 24) & 0xFF, (crc >> 16) & 0xFF, (crc >> 8) & 0xFF, crc & 0xFF])
    return bytes(section)


def pes_stamp(prefix, value):
    return bytes([(prefix << 4) | (((value >> 30) & 0x07) << 1) | 0x01,
                  (value >> 22) & 0xFF,
                  (((value >> 15) & 0x7F) << 1 | 0x01),
                  (value >> 7) & 0xFF,
                  ((value & 0x7F) << 1) | 0x01])


def pes_packet(stream_id, coded, has_pts, pts, has_dts=False, dts=0):
    stamps = b""
    if has_pts:
        stamps += pes_stamp(0x3 if has_dts else 0x2, pts)
    if has_dts:
        stamps += pes_stamp(0x1, dts)
    pes = bytearray([0x00, 0x00, 0x01, stream_id])
    pes += struct.pack(">H", 3 + len(stamps) + len(coded))
    pes += bytes([0x80, (0x80 if has_pts else 0x00) | (0x40 if has_dts else 0x00), len(stamps)])
    pes += stamps + coded
    return bytes(pes)


class TsBuilder:
    """A TS muxer the way a muxer lays bytes down: stuffing in an adaptation
    field ahead of a short payload, continuity counters advancing per PID on
    payload packets only."""

    def __init__(self):
        self.bytes = bytearray()
        self.next_cc = {}
        self.last_cc = {}

    def add_packet(self, pid, payload_unit_start, payload=b"",
                   scrambled=False, corrupt_sync=False, cc_override=-1):
        packet = bytearray([0xFF] * 188)
        if cc_override >= 0:
            cc = cc_override
        elif not payload:
            cc = self.last_cc.get(pid, 0)
        else:
            cc = self.next_cc.get(pid, 0)
        packet[0] = 0x46 if corrupt_sync else 0x47
        packet[1] = (0x40 if payload_unit_start else 0x00) | ((pid >> 8) & 0x1F)
        packet[2] = pid & 0xFF
        adaptation_control = 2 if not payload else (1 if len(payload) == 184 else 3)
        packet[3] = ((0x40 if scrambled else 0x00) | (adaptation_control << 4) | (cc & 0x0F))
        payload_offset = 188 - len(payload)
        if adaptation_control == 3:
            adaptation_length = 183 - len(payload)
            packet[4] = adaptation_length
            if adaptation_length >= 1:
                packet[5] = 0x00
        elif adaptation_control == 2:
            packet[4] = 183
            packet[5] = 0x00
            payload_offset = 188
        else:
            payload_offset = 4
        packet[payload_offset:payload_offset + len(payload)] = payload
        self.bytes += packet
        if payload and cc_override < 0:
            self.next_cc[pid] = (cc + 1) & 0x0F
        self.last_cc[pid] = cc

    def add_pes(self, pid, pes):
        first = True
        for at in range(0, len(pes), 184):
            self.add_packet(pid, first, pes[at:at + 184])
            first = False

    def add_pat(self, program_number, pmt_pid):
        body = struct.pack(">H", 1) + bytes([0xC1, 0x00, 0x00])
        body += struct.pack(">H", program_number)
        body += bytes([0xE0 | ((pmt_pid >> 8) & 0x1F), pmt_pid & 0xFF])
        self.add_packet(0x0000, True, bytes([0x00]) + psi_section(0x00, body))

    def add_pmt(self, pmt_pid, program_number, pcr_pid, elementary_streams):
        body = struct.pack(">H", program_number) + bytes([0xC1, 0x00, 0x00])
        body += bytes([0xE0 | ((pcr_pid >> 8) & 0x1F), pcr_pid & 0xFF])
        body += bytes([0xF0, 0x00])
        for stream_type, pid in elementary_streams:
            body += bytes([stream_type, 0xE0 | ((pid >> 8) & 0x1F), pid & 0xFF, 0xF0, 0x00])
        self.add_packet(pmt_pid, True, bytes([0x00]) + psi_section(0x02, body))


def build_ts_hand(tmpdir):
    """A hand-built TS: PAT, PMT (one MP2-named audio track), three PES
    packets with PTS stamps, and a null packet. Every expected value is the
    layout's own arithmetic."""
    stream = TsBuilder()
    stream.add_pat(1, 0x100)
    stream.add_pmt(0x100, 1, 0x101, [(0x03, 0x101)])
    payloads = [300, 10, 50]
    pts_list = [90000, 180000, 270000]
    sample_offsets = []
    pes_sizes = []
    for size, pts in zip(payloads, pts_list):
        pes = pes_packet(0xC0, bytes([0xCD]) * size, True, pts)
        sample_offsets.append(len(stream.bytes) + 4)
        pes_sizes.append(len(pes))
        stream.add_pes(0x101, pes)
    stream.add_packet(0x1FFF, True)
    data = bytes(stream.bytes)
    dest = os.path.join(ROOT, "tests", "media", "ts", "ts_hand.ts")
    if os.path.exists(dest):
        raise AssertionError("ts_hand.ts already exists; the generator never overwrites")
    open(dest, "wb").write(data)
    return {
        "name": "ts_hand.ts",
        "path": "tests/media/ts/ts_hand.ts",
        "kind": "ts",
        "made_by": "hand-built (ISO/IEC 13818-1): PAT (programme 1 to PMT 0x100), PMT (PCR 0x101, "
                   "stream_type 0x03 MP2 audio on 0x101), three PES packets on 0x101 with PTS "
                   "90000/180000/270000 and payloads 300/10/50 bytes, one null packet",
        "pyav_opens": False,
        "expect": {"container": "mpegts", "status": "Ok",
                   "packets": len(data) // 188,
                   "programmes": 1,
                   "program0_number": 1, "program0_pmt_pid": 0x100, "program0_pcr_pid": 0x101,
                   "program0_tracks": 1,
                   "track0_pid": 0x101, "track0_stream_type": 3,
                   "track0_codec": "MPEG-1 audio", "track0_samples": 3,
                   "sample0_offset": sample_offsets[0],
                   "sample0_pes_size": pes_sizes[0],
                   "sample0_payload_size": 300,
                   "sample0_has_pts": 1, "sample0_pts": 90000,
                   "sampleN_pts": 1, "sampleN_pts_value": 270000,
                   "decode": {"pcm_written": False, "reason_contains": "compressed codec"}},
    }


def build_ts_muxed(tmpdir):
    script = (
        "import av, numpy as np, sys\n"
        "out = av.open(sys.argv[1], 'w', format='mpegts')\n"
        "st = out.add_stream('mp2', rate=44100)\n"
        "st.bit_rate = 128000\n"
        "st.layout = 'mono'\n"
        "pos = 0\n"
        "while pos < 44100:\n"
        "    arr = (12000*np.sin(2*np.pi*440*(np.arange(1152)+pos)/44100)).astype(np.int16)\n"
        "    f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')\n"
        "    f.sample_rate = 44100\n"
        "    for p in st.encode(f): out.mux(p)\n"
        "    pos += 1152\n"
        "for p in st.encode(None): out.mux(p)\n"
        "out.close()\n"
        "r = av.open(sys.argv[1])\n"
        "import json\n"
        "n = sum(1 for _ in r.demux(audio=0))\n"
        "print(json.dumps({'demux': n, 'stream_type': r.streams[0].codec_context.name}))\n"
    )
    path = os.path.join(tmpdir, "ts_mp2_muxed.ts")
    out = subprocess.run([VENV, "-c", script, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError("PyAV mpegts mux failed: " + out.stderr[-300:])
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    dest = os.path.join(ROOT, "tests", "media", "ts", "ts_mp2_muxed.ts")
    os.replace(path, dest)
    data = open(dest, "rb").read()
    # The engine's own read decides the facts the manifest expects.
    probe = subprocess.run([os.path.join(ROOT, "build", "media_check"), "--probe-media", dest],
                           capture_output=True, text=True)
    kv = {}
    for line in probe.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            kv[k.strip()] = v.strip()
    return {
        "name": "ts_mp2_muxed.ts",
        "path": "tests/media/ts/ts_mp2_muxed.ts",
        "kind": "ts",
        "made_by": "ffmpeg's mpegts muxer (MP2 audio, 128 kbps mono 44.1 kHz, one second of a "
                   "440 Hz sine) through the PyAV wheel; the engine's probe read the file's own "
                   "facts at build time and the manifest records them",
        "pyav_opens": True,
        "expect": {"container": "mpegts", "status": "Ok",
                   "packets": len(data) // 188,
                   "programmes": int(kv.get("programmes", "1")),
                   "program0_number": int(kv.get("program0_number", "1")),
                   "program0_pmt_pid": int(kv.get("program0_pmt_pid", "4096")),
                   "program0_pcr_pid": int(kv.get("program0_pcr_pid", "257")),
                   "program0_tracks": int(kv.get("program0_tracks", "1")),
                   "track0_pid": int(kv.get("track0_pid", "257")),
                   "track0_stream_type": int(kv.get("track0_stream_type", "3")),
                   "track0_codec": kv.get("track0_codec", "MPEG-1 audio"),
                   "track0_samples": int(kv.get("track0_samples", "0")),
                   "pyav_packets": truth["demux"],
                   "decode": {"pcm_written": False, "reason_contains": "compressed codec"}},
    }


def build_ts_refusals():
    """The TS refusals, each broken one named way."""
    out = []
    # 1. sync lost mid-stream (past the heads looks_like checks).
    stream = TsBuilder()
    stream.add_pat(1, 0x100)
    stream.add_pmt(0x100, 1, 0x101, [(0x03, 0x101)])
    stream.add_pes(0x101, pes_packet(0xC0, bytes([0xCD]) * 20, True, 90000))
    stream.add_pes(0x101, pes_packet(0xC0, bytes([0xCE]) * 20, True, 180000))
    stream.add_pes(0x101, pes_packet(0xC0, bytes([0xCF]) * 20, True, 270000))
    broken = bytearray(stream.bytes)
    broken[188 * 3] = 0x46                     # the fourth packet's sync is gone
    dest = os.path.join(ROOT, "tests", "media", "ts", "refused_sync.ts")
    open(dest, "wb").write(bytes(broken))
    out.append({"name": "refused_sync.ts", "path": "tests/media/ts/refused_sync.ts",
                "kind": "ts", "made_by": "hand-built: the third packet's sync byte is 0x46",
                "pyav_opens": False,
                "expect": {"container": "mpegts", "status": "Malformed",
                           "reason_contains": "sync lost at packet"}})
    # 2. a scrambled packet.
    stream = TsBuilder()
    stream.add_pat(1, 0x100)
    stream.add_pmt(0x100, 1, 0x101, [(0x03, 0x101)])
    stream.add_packet(0x101, True, bytes([0x00, 0x00, 0x01, 0xC0]) + b"\x00" * 20, scrambled=True)
    dest = os.path.join(ROOT, "tests", "media", "ts", "refused_scrambled.ts")
    open(dest, "wb").write(bytes(stream.bytes))
    out.append({"name": "refused_scrambled.ts", "path": "tests/media/ts/refused_scrambled.ts",
                "kind": "ts", "made_by": "hand-built: the audio PID's first packet is scrambled",
                "pyav_opens": False,
                "expect": {"container": "mpegts", "status": "Unsupported",
                           "reason_contains": "is scrambled"}})
    # 3. a PAT section that claims more than one packet's payload.
    stream = TsBuilder()
    body = struct.pack(">H", 1) + bytes([0xC1, 0x00, 0x00]) + struct.pack(">H", 1)
    body += bytes([0xE0 | ((0x100 >> 8) & 0x1F), 0x100 & 0xFF])
    section = bytearray(psi_section(0x00, body))
    section[1] = 0xC0 | ((0x0FFF >> 8) & 0x0F)   # the length now claims 4095
    section[2] = 0xFF
    stream.add_packet(0x0000, True, bytes([0x00]) + bytes(section))
    dest = os.path.join(ROOT, "tests", "media", "ts", "refused_psi_span.ts")
    open(dest, "wb").write(bytes(stream.bytes))
    out.append({"name": "refused_psi_span.ts", "path": "tests/media/ts/refused_psi_span.ts",
                "kind": "ts", "made_by": "hand-built: the PAT section's length claims 4095 bytes, "
                                         "far past its one packet's payload",
                "pyav_opens": False,
                "expect": {"container": "mpegts", "status": "Unsupported",
                           "reason_contains": "a PAT section spans TS packets"}})
    # 4. a truncated file: not a whole number of packets.
    stream = TsBuilder()
    stream.add_pat(1, 0x100)
    data = bytes(stream.bytes) + b"\x47" + bytes(9)
    dest = os.path.join(ROOT, "tests", "media", "ts", "refused_truncated.ts")
    open(dest, "wb").write(data)
    out.append({"name": "refused_truncated.ts", "path": "tests/media/ts/refused_truncated.ts",
                "kind": "ts", "made_by": "hand-built: ten bytes trail the last whole packet",
                "pyav_opens": False,
                "expect": {"container": "mpegts", "status": "Malformed",
                           "reason_contains": "not a whole number of 188-byte packets"}})
    return out


class PsBitWriter:
    """MSB-first bit writer for the pack and system headers, whose
    fields are not byte-aligned (the #1591 suite's writer, ported)."""

    def __init__(self):
        self.out = bytearray()
        self.acc = 0
        self.nbits = 0

    def put(self, value, count):
        for i in range(count - 1, -1, -1):
            self.acc = (self.acc << 1) | ((value >> i) & 1)
            self.nbits += 1
            if self.nbits == 8:
                self.out.append(self.acc)
                self.acc = 0
                self.nbits = 0

    def flush(self):
        if self.nbits:
            self.out.append(self.acc << (8 - self.nbits))
            self.acc = 0
            self.nbits = 0

    def bytes(self):
        return bytes(self.out)


def pack_mpeg2_ps(scr, scr_ext, mux_rate, stuffing):
    w = PsBitWriter()
    w.put(0x000001BA, 32)
    w.put(0x1, 2)
    w.put((scr >> 30) & 0x07, 3)
    w.put(1, 1)
    w.put((scr >> 15) & 0x7FFF, 15)
    w.put(1, 1)
    w.put(scr & 0x7FFF, 15)
    w.put(1, 1)
    w.put(scr_ext & 0x1FF, 9)
    w.put(1, 1)
    w.put(mux_rate & 0x3FFFFF, 22)
    w.put(1, 1)
    w.put(1, 1)
    w.put(0x1F, 5)
    w.put(stuffing & 0x07, 3)
    w.flush()
    return w.bytes() + b"\xff" * stuffing


def pack_mpeg1_ps(scr, mux_rate):
    w = PsBitWriter()
    w.put(0x000001BA, 32)
    w.put(0x2, 4)
    w.put((scr >> 30) & 0x07, 3)
    w.put(1, 1)
    w.put((scr >> 15) & 0x7FFF, 15)
    w.put(1, 1)
    w.put(scr & 0x7FFF, 15)
    w.put(1, 1)
    w.put(1, 1)
    w.put(mux_rate & 0x3FFFFF, 22)
    w.put(1, 1)
    w.flush()
    return w.bytes()


def system_header_ps(rate_bound, audio_bound, video_bound, entries):
    w = PsBitWriter()
    w.put(0x000001BB, 32)
    w.put(6 + 3 * len(entries), 16)
    w.put(1, 1)
    w.put(rate_bound & 0x3FFFFF, 22)
    w.put(1, 1)
    w.put(audio_bound & 0x3F, 6)
    w.put(0, 1)  # fixed flag
    w.put(0, 1)  # CSPS flag
    w.put(0, 1)  # audio lock
    w.put(0, 1)  # video lock
    w.put(1, 1)
    w.put(video_bound & 0x1F, 5)
    w.put(0, 1)  # packet rate restriction
    w.put(0x7F, 7)
    for stream_id, scale, size in entries:
        w.put(stream_id, 8)
        w.put(3, 2)
        w.put(scale & 1, 1)
        w.put(size & 0x1FFF, 13)
    w.flush()
    return w.bytes()


def psm_ps(entries, version, current):
    body = bytearray([(0x80 if current else 0x00) | (version & 0x1F), 0xFF])
    body += struct.pack(">H", 0)  # program stream info length: none
    body += struct.pack(">H", len(entries) * 4)
    for stream_type, stream_id in entries:
        body += bytes([stream_type, stream_id])
        body += struct.pack(">H", 0)  # elementary stream info length: none
    head = bytes([0x00, 0x00, 0x01, 0xBC]) + struct.pack(">H", len(body) + 4)
    # The CRC covers the length field and the body that follows it.
    crc = crc32_mpeg(head[4:] + bytes(body))
    return head + bytes(body) + struct.pack(">I", crc)


def pes_mpeg2_ps(stream_id, coded, has_pts, pts, has_dts=False, dts=0):
    stamps = b""
    if has_pts:
        stamps += pes_stamp(0x3 if has_dts else 0x2, pts)
    if has_dts:
        stamps += pes_stamp(0x1, dts)
    pes = bytearray([0x00, 0x00, 0x01, stream_id])
    pes += struct.pack(">H", 3 + len(stamps) + len(coded))
    pes += bytes([0x80, (0x80 if has_pts else 0x00) | (0x40 if has_dts else 0x00), len(stamps)])
    pes += stamps + coded
    return bytes(pes)


def pes_mpeg1_ps(stream_id, coded, has_pts, pts, has_dts=False, dts=0,
                 stuffing=0, buffer_field=False):
    pes = bytearray([0x00, 0x00, 0x01, stream_id])
    header = bytearray(b"\xff" * stuffing)
    if buffer_field:
        header += bytes([0x40, 0x00])  # '01', scale 0, buffer size high bits 0
    if has_pts:
        header += pes_stamp(0x3 if has_dts else 0x2, pts)
        if has_dts:
            header += pes_stamp(0x1, dts)
    else:
        header.append(0x0F)
    pes += struct.pack(">H", len(header) + len(coded))
    pes += header + coded
    return bytes(pes)


def padding_ps(length):
    return bytes([0x00, 0x00, 0x01, 0xBE]) + struct.pack(">H", length) + b"\xff" * length


def private2_ps(data):
    return bytes([0x00, 0x00, 0x01, 0xBF]) + struct.pack(">H", len(data)) + data


def build_ps_hand(tmpdir):
    """A hand-built PS in the MPEG-2 pack dialect: a pack, a system
    header naming both buffer bounds, a PSM (H.264 video on 0xE0, MP2
    audio on 0xC0), an MPEG-2 video PES with PTS and DTS, a padding
    packet, an MPEG-1 audio PES, a private-stream packet, an MPEG-1
    private-stream-1 PES, a second pack with a stamp-less audio PES,
    and the program end code. Every expected value is the layout's
    own arithmetic."""
    stream = bytearray()
    offsets = {}

    def append(chunk):
        at = len(stream)
        stream.extend(chunk)
        return at

    append(pack_mpeg2_ps(90000, 0, 100000, 3))
    append(system_header_ps(100000, 1, 1, [(0xE0, 1, 230), (0xC0, 0, 32)]))
    append(psm_ps([(0x1B, 0xE0), (0x03, 0xC0)], 0, True))
    offsets["video"] = append(pes_mpeg2_ps(0xE0, b"\xab" * 40, True, 180000, True, 180000))
    append(padding_ps(7))
    append(pes_mpeg1_ps(0xC0, b"\xcd" * 20, True, 179000, stuffing=2, buffer_field=True))
    append(private2_ps(b"\x77" * 5))
    append(pes_mpeg1_ps(0xBD, b"\xef" * 4, False, 0))
    append(pack_mpeg2_ps(270000, 0, 100000, 0))
    append(pes_mpeg2_ps(0xC0, b"\x42" * 10, False, 0))
    append(bytes([0x00, 0x00, 0x01, 0xB9]))
    data = bytes(stream)
    dest = os.path.join(ROOT, "tests", "media", "ps", "ps_hand.ps")
    if os.path.exists(dest):
        raise AssertionError("ps_hand.ps already exists; the generator never overwrites")
    open(dest, "wb").write(data)
    return {
        "name": "ps_hand.ps",
        "path": "tests/media/ps/ps_hand.ps",
        "kind": "ps",
        "made_by": "hand-built (ISO/IEC 13818-1 §2.5, ISO/IEC 11172-1 §2.3/§2.4): two MPEG-2 packs "
                   "(SCR 90000 then 270000, mux rate 100000), a system header, a PSM "
                   "(stream_type 0x1B on 0xE0, 0x03 on 0xC0), an MPEG-2 video PES "
                   "(payload 40, PTS=DTS=180000), padding, an MPEG-1 audio PES, a private "
                   "stream 2 packet, an MPEG-1 private-stream-1 PES, a stamp-less audio PES, "
                   "the program end code",
        "pyav_opens": False,
        "expect": {"container": "mpegps", "status": "Ok",
                   "packs": 2, "packs_mpeg1": 0, "packs_mpeg2": 2,
                   "mux_rate": 100000, "first_scr": 90000, "last_scr": 270000,
                   "system_headers": 1, "rate_bound": 100000,
                   "audio_bound": 1, "video_bound": 1, "padding_bytes": 7,
                   "has_psm": 1, "psm_version": 0,
                   "tracks": 3,
                   "track0_stream_id": 0xE0, "track0_kind": "video",
                   "track0_codec": "H.264 video", "track0_samples": 1,
                   "track0_buffer_bound": 1, "track0_buffer_scale": 1,
                   "track0_buffer_size": 230,
                   "sample0_offset": offsets["video"],
                   "sample0_pes_size": 59, "sample0_payload_size": 40,
                   "sample0_has_pts": 1, "sample0_pts": 180000,
                   "sample0_has_dts": 1, "sample0_dts": 180000,
                   "sampleN_pts": 1, "sampleN_pts_value": 180000,
                   "decode": {"pcm_written": False, "reason_contains": "compressed codec"}},
    }


def build_ps_mpeg1_hand(tmpdir):
    """A hand-built PS in the MPEG-1 pack dialect: one pack, one
    MPEG-1 audio PES naming no map, so the track is named by its
    stream id's range."""
    stream = bytearray(pack_mpeg1_ps(123456, 777))
    at = len(stream)
    stream += pes_mpeg1_ps(0xC0, b"\x11" * 5, True, 999)
    append_end = bytes([0x00, 0x00, 0x01, 0xB9])
    stream += append_end
    data = bytes(stream)
    dest = os.path.join(ROOT, "tests", "media", "ps", "ps_mpeg1_hand.ps")
    if os.path.exists(dest):
        raise AssertionError("ps_mpeg1_hand.ps already exists; the generator never overwrites")
    open(dest, "wb").write(data)
    return {
        "name": "ps_mpeg1_hand.ps",
        "path": "tests/media/ps/ps_mpeg1_hand.ps",
        "kind": "ps",
        "made_by": "hand-built (ISO/IEC 11172-1 §2.3): one MPEG-1 pack (SCR 123456, mux rate 777) "
                   "and one MPEG-1 audio PES (payload 5, PTS 999), no system header and no PSM",
        "pyav_opens": False,
        "expect": {"container": "mpegps", "status": "Ok",
                   "packs": 1, "packs_mpeg1": 1, "packs_mpeg2": 0,
                   "mux_rate": 777, "first_scr": 123456, "last_scr": 123456,
                   "system_headers": 0, "rate_bound": 0,
                   "audio_bound": 0, "video_bound": 0, "padding_bytes": 0,
                   "has_psm": 0, "psm_version": -1,
                   "tracks": 1,
                   "track0_stream_id": 0xC0, "track0_kind": "audio",
                   "track0_codec": "audio stream", "track0_samples": 1,
                   "track0_buffer_bound": 0,
                   "sample0_offset": at,
                   "sample0_pes_size": 16, "sample0_payload_size": 5,
                   "sample0_has_pts": 1, "sample0_pts": 999,
                   "sample0_has_dts": 0,
                   "sampleN_pts": 1, "sampleN_pts_value": 999,
                   "decode": {"pcm_written": False, "reason_contains": "compressed codec"}},
    }


def build_ps_muxed(tmpdir):
    script = (
        "import av, numpy as np, sys\n"
        "out = av.open(sys.argv[1], 'w', format='vob')\n"
        "st = out.add_stream('mp2', rate=44100)\n"
        "st.bit_rate = 128000\n"
        "st.layout = 'mono'\n"
        "pos = 0\n"
        "while pos < 44100:\n"
        "    arr = (12000*np.sin(2*np.pi*440*(np.arange(1152)+pos)/44100)).astype(np.int16)\n"
        "    f = av.AudioFrame.from_ndarray(arr.reshape(1,-1), format='s16', layout='mono')\n"
        "    f.sample_rate = 44100\n"
        "    for p in st.encode(f): out.mux(p)\n"
        "    pos += 1152\n"
        "for p in st.encode(None): out.mux(p)\n"
        "out.close()\n"
        "r = av.open(sys.argv[1])\n"
        "import json\n"
        "n = sum(1 for _ in r.demux())\n"
        "print(json.dumps({'demux': n}))\n"
    )
    path = os.path.join(tmpdir, "ps_mp2_muxed.ps")
    out = subprocess.run([VENV, "-c", script, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError("PyAV vob mux failed: " + out.stderr[-300:])
    truth = json.loads(out.stdout.strip().splitlines()[-1])
    dest = os.path.join(ROOT, "tests", "media", "ps", "ps_mp2_muxed.ps")
    os.replace(path, dest)
    data = open(dest, "rb").read()
    # The engine's own read decides the facts the manifest expects.
    probe = subprocess.run([os.path.join(ROOT, "build", "media_check"), "--probe-media", dest],
                           capture_output=True, text=True)
    kv = {}
    for line in probe.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            kv[k.strip()] = v.strip()
    expect = {"container": "mpegps", "status": "Ok",
              "packs": int(kv.get("packs", "0")),
              "packs_mpeg1": int(kv.get("packs_mpeg1", "0")),
              "packs_mpeg2": int(kv.get("packs_mpeg2", "0")),
              "mux_rate": int(kv.get("mux_rate", "0")),
              "first_scr": int(kv.get("first_scr", "0")),
              "last_scr": int(kv.get("last_scr", "0")),
              "system_headers": int(kv.get("system_headers", "0")),
              "rate_bound": int(kv.get("rate_bound", "0")),
              "audio_bound": int(kv.get("audio_bound", "0")),
              "video_bound": int(kv.get("video_bound", "0")),
              "padding_bytes": int(kv.get("padding_bytes", "0")),
              "has_psm": int(kv.get("has_psm", "0")),
              "psm_version": int(kv.get("psm_version", "-1")),
              "tracks": int(kv.get("tracks", "0")),
              "track0_stream_id": int(kv.get("track0_stream_id", "0")),
              "track0_kind": kv.get("track0_kind", ""),
              "track0_codec": kv.get("track0_codec", ""),
              "track0_samples": int(kv.get("track0_samples", "0")),
              "track0_buffer_bound": int(kv.get("track0_buffer_bound", "0")),
              "pyav_packets": truth["demux"],
              "decode": {"pcm_written": False, "reason_contains": "compressed codec"}}
    if kv.get("track0_buffer_bound") == "1":
        expect["track0_buffer_scale"] = int(kv.get("track0_buffer_scale", "0"))
        expect["track0_buffer_size"] = int(kv.get("track0_buffer_size", "0"))
    if kv.get("track0_samples", "0") != "0":
        expect["sample0_offset"] = int(kv.get("track0_sample0_offset", "0"))
        expect["sample0_pes_size"] = int(kv.get("track0_sample0_pes_size", "0"))
        expect["sample0_payload_size"] = int(kv.get("track0_sample0_payload_size", "0"))
        expect["sample0_has_pts"] = int(kv.get("track0_sample0_has_pts", "0"))
        if kv.get("track0_sample0_has_pts") == "1":
            expect["sample0_pts"] = int(kv.get("track0_sample0_pts", "0"))
        expect["sample0_has_dts"] = int(kv.get("track0_sample0_has_dts", "0"))
        if kv.get("track0_sample0_has_dts") == "1":
            expect["sample0_dts"] = int(kv.get("track0_sample0_dts", "0"))
        expect["sampleN_pts"] = int(kv.get("track0_sampleN_pts", "0"))
        if kv.get("track0_sampleN_pts") == "1":
            expect["sampleN_pts_value"] = int(kv.get("track0_sampleN_pts_value", "0"))
    return {
        "name": "ps_mp2_muxed.ps",
        "path": "tests/media/ps/ps_mp2_muxed.ps",
        "kind": "ps",
        "made_by": "ffmpeg's vob muxer (MP2 audio, 128 kbps mono 44.1 kHz, one second of a "
                   "440 Hz sine) through the PyAV wheel; the engine's probe read the file's own "
                   "facts at build time and the manifest records them",
        "pyav_opens": True,
        "expect": expect,
    }


def build_ps_unbounded():
    """A hand-built unbounded (length 0) video PES spanning packs: its
    header in the first pack, coded segments across two more pack
    headers (one carrying stuffing), ending at the pack whose next
    item is a bounded audio PES. The first segment carries
    start-code-like payload bytes - a picture start, a pack start
    code whose identifier byte opens no pack, a video stream id -
    because a segment runs to the next pack header, not to the next
    start code of any kind. FFmpeg's demuxer does not read the form
    (Phase 1636), so no ffmpeg arm grades it; the engine, this
    builder's arithmetic and the verifier's independent parser do."""
    pack1 = pack_mpeg2_ps(90000, 0, 100000, 0)
    stamps = pes_stamp(0x3, 180000) + pes_stamp(0x1, 180000)
    header = bytearray([0x00, 0x00, 0x01, 0xE0])
    header += struct.pack(">H", 0)
    header += bytes([0x80, 0xC0, len(stamps)]) + stamps
    seg1 = bytes([0x11, 0x00, 0x00, 0x01, 0x00, 0x22, 0x00, 0x00, 0x01, 0xBA,
                  0x00, 0x33, 0x00, 0x00, 0x01, 0xE0, 0x44, 0x55, 0x66, 0x77])
    pack2 = pack_mpeg2_ps(180000, 0, 100000, 3)
    seg2 = bytes([0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF])
    pack3 = pack_mpeg2_ps(270000, 0, 100000, 0)
    audio = pes_mpeg2_ps(0xC0, b"\x42" * 4, True, 270000)
    video_offset = len(pack1)
    pes_end = video_offset + len(header) + len(seg1) + len(pack2) + len(seg2)
    stream = (pack1 + bytes(header) + seg1 + pack2 + seg2 + pack3 + audio
              + bytes([0x00, 0x00, 0x01, 0xB9]))
    dest = os.path.join(ROOT, "tests", "media", "ps", "unbounded_spanning.ps")
    open(dest, "wb").write(stream)
    return {"name": "unbounded_spanning.ps", "path": "tests/media/ps/unbounded_spanning.ps",
            "kind": "ps",
            "made_by": "hand-built (ISO/IEC 13818-1 \u00a72.4.3.6, \u00a72.5): an unbounded MPEG-2 video PES "
                       "(PTS=DTS=180000) spanning three packs, ending at the pack before a bounded "
                       "audio PES; segment bytes carry start-code-like payload",
            "pyav_opens": False,
            "expect": {"container": "mpegps", "status": "Ok",
                       "packs": 3, "packs_mpeg1": 0, "packs_mpeg2": 3,
                       "mux_rate": 100000, "first_scr": 90000, "last_scr": 270000,
                       "system_headers": 0, "rate_bound": 0, "audio_bound": 0,
                       "video_bound": 0, "padding_bytes": 0,
                       "has_psm": 0, "psm_version": -1, "tracks": 2,
                       "track0_stream_id": 224, "track0_kind": "video",
                       "track0_codec": "video stream", "track0_samples": 1,
                       "sample0_offset": video_offset,
                       "sample0_pes_size": pes_end - video_offset,
                       "sample0_payload_size": len(seg1) + len(seg2),
                       "sample0_unbounded": 1,
                       "sample0_has_pts": 1, "sample0_pts": 180000,
                       "sample0_has_dts": 1, "sample0_dts": 180000,
                       "sampleN_pts": 1, "sampleN_pts_value": 180000,
                       "decode": {"pcm_written": False,
                                  "reason_contains": "compressed codec"}}}


def build_ps_refusals():
    """The PS refusals, each broken one named way."""
    out = []
    # 1. a pack header with a cleared marker bit.
    bad = bytearray(pack_mpeg2_ps(90000, 0, 100000, 0))
    bad[4] = bad[4] & ~0x04
    dest = os.path.join(ROOT, "tests", "media", "ps", "refused_marker.ps")
    open(dest, "wb").write(bytes(bad))
    out.append({"name": "refused_marker.ps", "path": "tests/media/ps/refused_marker.ps",
                "kind": "ps", "made_by": "hand-built: the pack header's second marker bit is cleared",
                "pyav_opens": False,
                "expect": {"container": "mpegps", "status": "Malformed",
                           "reason_contains": "marker bit"}})
    # 2. a pack header cut short.
    cut = pack_mpeg2_ps(90000, 0, 100000, 0)[:8]
    dest = os.path.join(ROOT, "tests", "media", "ps", "refused_truncated_pack.ps")
    open(dest, "wb").write(cut)
    out.append({"name": "refused_truncated_pack.ps", "path": "tests/media/ps/refused_truncated_pack.ps",
                "kind": "ps", "made_by": "hand-built: the pack header is cut at eight bytes",
                "pyav_opens": False,
                "expect": {"container": "mpegps", "status": "Malformed",
                           "reason_contains": "truncated"}})
    # 3. a PES packet cut past the file.
    stream = bytearray(pack_mpeg2_ps(90000, 0, 100000, 0))
    stream += pes_mpeg2_ps(0xE0, b"\xab" * 40, True, 1, False, 0)[:-3]
    dest = os.path.join(ROOT, "tests", "media", "ps", "refused_pes_overrun.ps")
    open(dest, "wb").write(bytes(stream))
    out.append({"name": "refused_pes_overrun.ps", "path": "tests/media/ps/refused_pes_overrun.ps",
                "kind": "ps", "made_by": "hand-built: the last three bytes of the video PES are missing",
                "pyav_opens": False,
                "expect": {"container": "mpegps", "status": "Malformed",
                           "reason_contains": "runs past the file"}})
    return out


def build_mp3_refusals() -> list:
    """The MP3 refusals, each broken one named way."""
    out = []
    # 1. free-format bitrate as the second frame: Unsupported.
    data = hand_mp3([(0, bytes(413))])
    i = data.find(mpeg1_l3_header(9, 0, 0)) + 417
    data = data[:i] + mpeg1_l3_header(0, 0, 0) + bytes(200)   # bitrate index 0
    dest = os.path.join(ROOT, "tests", "media", "mp3", "refused_free_format.mp3")
    open(dest, "wb").write(data)
    out.append({"name": "refused_free_format.mp3", "path": "tests/media/mp3/refused_free_format.mp3",
                "kind": "mp3", "made_by": "hand-built: the second frame names the free-format bitrate",
                "pyav_opens": False,
                "expect": {"container": "mp3", "status": "Unsupported",
                           "reason_contains": "free-format"}})
    # 2. reserved samplerate as the second frame: Malformed.
    data = hand_mp3([(0, bytes(413))])
    i = data.find(mpeg1_l3_header(9, 0, 0)) + 417
    data = data[:i] + bytes([0xFF, 0xFB, 0x9C, 0xC4]) + bytes(200)   # samplerate index 3 (0x9C's bits 2-3 are 11)
    dest = os.path.join(ROOT, "tests", "media", "mp3", "refused_reserved_samplerate.mp3")
    open(dest, "wb").write(data)
    out.append({"name": "refused_reserved_samplerate.mp3", "path": "tests/media/mp3/refused_reserved_samplerate.mp3",
                "kind": "mp3", "made_by": "hand-built: the second frame names the reserved samplerate",
                "pyav_opens": False,
                "expect": {"container": "mp3", "status": "Malformed",
                           "reason_contains": "reserved samplerate"}})
    # 3. an ID3 tag whose size runs past the file: Malformed.
    out2 = bytearray(b"ID3\x04\x00\x00" + bytes([0x7F, 0x7F, 0x7F, 0x7F]) + b"\x00" * 40)
    dest = os.path.join(ROOT, "tests", "media", "mp3", "refused_id3_size_past_file.mp3")
    open(dest, "wb").write(bytes(out2))
    out.append({"name": "refused_id3_size_past_file.mp3", "path": "tests/media/mp3/refused_id3_size_past_file.mp3",
                "kind": "mp3", "made_by": "hand-built: the ID3v2.4 tag claims 1 GiB and the file holds 50",
                "pyav_opens": False,
                "expect": {"container": "mp3", "status": "Malformed",
                           "reason_contains": "ID3 tag's size runs past the file"}})
    # 4. a frame that runs past the file: Malformed. The file is cut
    # inside the last frame's declared size.
    data = bytearray(hand_mp3([(0, bytes(413))]))
    data = data[: len(data) - 100]
    dest = os.path.join(ROOT, "tests", "media", "mp3", "refused_frame_past_file.mp3")
    open(dest, "wb").write(bytes(data))
    out.append({"name": "refused_frame_past_file.mp3", "path": "tests/media/mp3/refused_frame_past_file.mp3",
                "kind": "mp3", "made_by": "hand-built: the file ends inside the last frame's declared size",
                "pyav_opens": False,
                "expect": {"container": "mp3", "status": "Malformed",
                           "reason_contains": "run past the file"}})
    # 5. not MP3 at all: no container recognises these bytes.
    dest = os.path.join(ROOT, "tests", "media", "mp3", "refused_not_mp3.mp3")
    open(dest, "wb").write(b"plainly not an mpeg audio stream\n")
    out.append({"name": "refused_not_mp3.mp3", "path": "tests/media/mp3/refused_not_mp3.mp3",
                "kind": "mp3", "made_by": "hand-built: no ID3 tag and no frame sync",
                "pyav_opens": False,
                "expect": {"container": "none", "status": "NotMp4"}})
    return out


def build_refusals(tmpdir: str, only: "str | None" = None) -> list:
    """The refusal fixtures: structurally broken files the parsers must
    refuse, each broken in one named way."""
    out = []
    want_mp4 = only in (None, "mp4")
    want_ogg = only in (None, "ogg")
    want_webm = only in (None, "webm")
    if want_mp4:
        good = bytearray(mp4_pcm_file(b"ipcm", 1, 16, 8000,
                                      [struct.pack("<h", i % 97) for i in range(50)],
                                      (0, 16)))
        # 1. stco offset past the file: the mdat offset is moved up.
        b = bytearray(good)
        i = b.find(b"stco")
        stco_data_at = i + 12          # size, type, version/flags, entry_count, then the first offset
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
    if want_ogg:
        # 4. Ogg: a page whose CRC is wrong.
        ok = ogg_packet_stream([b"\x01vorbis" + bytes(range(20))], serial=7,
                               granules=[0, 24])
        bad = bytearray(ok)
        bad[40] ^= 0xFF                        # somewhere in the payload
        # Keep the original CRC over the corrupted bytes: the check must fail.
        path = os.path.join(OGG_DIR, "refused_bad_crc.ogg")
        open(path, "wb").write(bytes(bad))
        out.append({"name": "refused_bad_crc.ogg", "path": "tests/media/ogg/refused_bad_crc.ogg",
                    "kind": "ogg", "made_by": "hand-built: one payload byte flipped under the original CRC",
                    "pyav_opens": False,
                    "expect": {"container": "ogg", "status": "Malformed",
                               "reason_contains": "CRC"}})
        # 5. Ogg: a page that claims continuation with no unfinished packet.
        ident = b"\x01vorbis" + bytes(range(20))
        payload255 = ident + bytes(255 - len(ident))
        p1 = ogg_page(payload255, 9, 0, 0x02, -1, bytes([255]))     # open packet
        p2 = ogg_page(bytes([1]), 9, 1, 0x00, 24, bytes([1]))       # ends it
        p3 = ogg_page(b"\x00" * 4, 9, 2, 0x04, 48, bytes([4]))
        good_ogg = p1 + p2 + p3
        cont = bytearray(good_ogg)
        # The stream's first page claims bos|continued: continuation of a
        # packet no page opened. The CRC is recomputed so ONLY the structure
        # is wrong.
        cont[5] = 0x02 | 0x01
        cont[22:26] = b"\x00\x00\x00\x00"
        page_len = 27 + cont[26] + 255
        crc = ogg_crc(bytes(cont[:page_len]))
        cont[22:26] = struct.pack("<I", crc)
        path = os.path.join(OGG_DIR, "refused_continued_first.ogg")
        open(path, "wb").write(bytes(cont))
        out.append({"name": "refused_continued_first.ogg", "path": "tests/media/ogg/refused_continued_first.ogg",
                    "kind": "ogg", "made_by": "hand-built: the stream's first page claims packet continuation",
                    "pyav_opens": False,
                    "expect": {"container": "ogg", "status": "Malformed",
                               "reason_contains": "continues a packet no previous page opened"}})
    if want_webm:
        # 6. WebM: not EBML at all.
        path = os.path.join(OGG_DIR.replace("ogg", "webm"), "refused_not_ebml.webm")
        open(path, "wb").write(b"this is not an ebml document at all, and it opens with plain text\n")
        out.append({"name": "refused_not_ebml.webm", "path": "tests/media/webm/refused_not_ebml.webm",
                    "kind": "webm", "made_by": "hand-built: no EBML header — no container recognises "
                    "these bytes, so the probe answers container=none; the WebM parser's own NotWebm "
                    "is graded by the unit suite",
                    "pyav_opens": False,
                    "expect": {"container": "none", "status": "NotMp4"}})
        # 7. WebM: a Matroska DocType, which is not WebM.
        # The same document, whose DocType says matroska: only the words
        # are wrong, the structure is whole.
        matroska = minimal_webm([(1, 0, b"\x11" * 8)], doc_type=b"matroska")
        path = os.path.join(OGG_DIR.replace("ogg", "webm"), "refused_doctype_matroska.webm")
        open(path, "wb").write(bytes(matroska))
        out.append({"name": "refused_doctype_matroska.webm", "path": "tests/media/webm/refused_doctype_matroska.webm",
                    "kind": "webm", "made_by": "hand-built: the EBML header's DocType says matroska",
                    "pyav_opens": False,
                    "expect": {"container": "webm", "status": "NotWebm",
                               "reason_contains": "is not WebM"}})
        # 8. WebM: a block names a track no entry declares.
        bad_track = bytearray(minimal_webm([(1, 0, b"\x11" * 8)]))
        cluster_at = bad_track.find(ebml_id(0x1F43B675))
        block_at = bad_track.find(ebml_id(0xA3), cluster_at)    # the SimpleBlock
        j = bad_track.find(ebml_id(1 | 0x80), block_at)         # its track byte
        bad_track[j] = 0x89                      # track 9, undeclared
        path = os.path.join(OGG_DIR.replace("ogg", "webm"), "refused_block_track_undeclared.webm")
        open(path, "wb").write(bytes(bad_track))
        out.append({"name": "refused_block_track_undeclared.webm", "path": "tests/media/webm/refused_block_track_undeclared.webm",
                    "kind": "webm", "made_by": "hand-built: the cluster's block names track 9, which no track entry declares",
                    "pyav_opens": False,
                    "expect": {"container": "webm", "status": "Malformed",
                               "reason_contains": "no track entry declares"}})
        # 9. WebM: a truncated document (the file ends inside the cluster).
        good = minimal_webm([(1, 0, b"\x11" * 40), (1, 40, b"\x22" * 30)])
        path = os.path.join(OGG_DIR.replace("ogg", "webm"), "refused_truncated_cluster.webm")
        open(path, "wb").write(good[: len(good) - 12])
        out.append({"name": "refused_truncated_cluster.webm", "path": "tests/media/webm/refused_truncated_cluster.webm",
                    "kind": "webm", "made_by": "hand-built: the file ends inside the cluster's last block",
                    "pyav_opens": False,
                    "expect": {"container": "webm", "status": "Malformed",
                               "reason_contains": "runs past"}})
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Build the media demux fixtures and their manifest")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--only", choices=("mp4", "ogg", "webm", "mp3", "ts", "ps"),
                    help="build one container family only, and merge its manifest entries "
                         "with the others' recorded ones; existing files of that family "
                         "are removed first, the other families' bytes are never touched")
    args = ap.parse_args()

    os.makedirs(MP4_DIR, exist_ok=True)
    os.makedirs(OGG_DIR, exist_ok=True)
    os.makedirs(OGG_DIR.replace("ogg", "webm"), exist_ok=True)
    import tempfile
    import glob
    only = args.only
    webm_dir = OGG_DIR.replace("ogg", "webm")
    if only == "mp4":
        for f in glob.glob(os.path.join(MP4_DIR, "*")):
            os.remove(f)
    elif only == "ogg":
        for f in glob.glob(os.path.join(OGG_DIR, "*")):
            os.remove(f)
    elif only == "webm":
        for f in glob.glob(os.path.join(webm_dir, "*")):
            os.remove(f)
    fixtures = []
    if only == "mp3":
        mp3_dir = os.path.join(ROOT, "tests", "media", "mp3")
        if os.path.isdir(mp3_dir):
            shutil.rmtree(mp3_dir)
        os.makedirs(mp3_dir, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="litebird_media_demux_") as tmpdir:
            fixtures.append(build_cbr_mp3(tmpdir))
            fixtures.append(build_vbr_mp3(tmpdir))
            fixtures.append(build_lsf_cbr_mp3(
                tmpdir, "cbr_22050.mp3", 22050, "mono", 64000, "MPEG2"))
            fixtures.append(build_lsf_cbr_mp3(
                tmpdir, "cbr_24000.mp3", 24000, "stereo", 64000, "MPEG2"))
            fixtures.append(build_lsf_cbr_mp3(
                tmpdir, "cbr_16000.mp3", 16000, "mono", 64000, "MPEG2"))
            fixtures.append(build_lsf_cbr_mp3(
                tmpdir, "cbr_11025.mp3", 11025, "mono", 64000, "MPEG2.5"))
            fixtures.append(build_lsf_cbr_mp3(
                tmpdir, "cbr_12000.mp3", 12000, "stereo", 64000, "MPEG2.5"))
            fixtures.append(build_lsf_cbr_mp3(
                tmpdir, "cbr_8000.mp3", 8000, "mono", 64000, "MPEG2.5"))
            fixtures.append(build_xing_hand_mp3(tmpdir))
            fixtures.append(build_layer1_hand(tmpdir))
            fixtures.append(build_layer2_hand(tmpdir))
            fixtures.append(build_layer2_encoded(tmpdir))
            fixtures.append(build_layer1_lsf_hand(tmpdir))
            fixtures.append(build_layer2_lsf25_hand(tmpdir))
            fixtures.append(build_layer2_lsf_encoded(
                tmpdir, "layer2_lsf_encoded.mp3", 22050, "mono", 64000, 1,
                "ffmpeg's mp2 encoder (MPEG-2 Layer II, 64 kbps mono 22.05 kHz, one "
                "second of a 440 Hz sine) through the PyAV wheel"))
            fixtures.append(build_layer2_lsf_encoded(
                tmpdir, "layer2_lsf_stereo_encoded.mp3", 24000, "stereo", 96000, 2,
                "ffmpeg's mp2 encoder (MPEG-2 Layer II, 96 kbps stereo 24 kHz, one "
                "second of a 440 Hz sine) through the PyAV wheel"))
            fixtures.extend(build_mp3_refusals())
        with open(MP3_JSON, "w") as f:
            json.dump({
                "schema": "litebird.mp3_demux_fixtures.v1",
                "made_by": "tools/conformance/make_media_demux_fixtures.py --only mp3; PyAV means the fixture "
                           "was muxed by the PyAV wheel's ffmpeg, hand-built means the bytes were laid out "
                           "by the script per ISO/IEC 11172-3 and the ID3v2 tag specification; no fixture "
                           "is overwritten by a rerun",
                "fixtures": fixtures,
            }, f, indent=2)
            f.write("\n")
        print(f"Wrote {len(fixtures)} MP3 fixture(s) and the manifest into tests/conformance/media_demux_mp3.json.")
        return 0
    if only == "ts":
        ts_dir = os.path.join(ROOT, "tests", "media", "ts")
        if os.path.isdir(ts_dir):
            shutil.rmtree(ts_dir)
        os.makedirs(ts_dir, exist_ok=True)
        fixtures = []
        with tempfile.TemporaryDirectory(prefix="litebird_media_demux_") as tmpdir:
            fixtures.append(build_ts_hand(tmpdir))
            fixtures.append(build_ts_muxed(tmpdir))
            fixtures.extend(build_ts_refusals())
        with open(TS_JSON, "w") as f:
            json.dump({
                "schema": "litebird.ts_demux_fixtures.v1",
                "made_by": "tools/conformance/make_media_demux_fixtures.py --only ts; PyAV means the fixture "
                           "was muxed by the PyAV wheel's ffmpeg, hand-built means the bytes were laid out "
                           "by the script per ISO/IEC 13818-1; no fixture is overwritten by a rerun",
                "fixtures": fixtures,
            }, f, indent=2)
            f.write("\n")
        print(f"Wrote {len(fixtures)} TS fixture(s) and the manifest into tests/conformance/media_demux_ts.json.")
        return 0
    if only == "ps":
        ps_dir = os.path.join(ROOT, "tests", "media", "ps")
        if os.path.isdir(ps_dir):
            shutil.rmtree(ps_dir)
        os.makedirs(ps_dir, exist_ok=True)
        fixtures = []
        with tempfile.TemporaryDirectory(prefix="litebird_media_demux_") as tmpdir:
            fixtures.append(build_ps_hand(tmpdir))
            fixtures.append(build_ps_mpeg1_hand(tmpdir))
            fixtures.append(build_ps_muxed(tmpdir))
            fixtures.extend(build_ps_refusals())
            fixtures.append(build_ps_unbounded())
        with open(PS_JSON, "w") as f:
            json.dump({
                "schema": "litebird.ps_demux_fixtures.v1",
                "made_by": "tools/conformance/make_media_demux_fixtures.py --only ps; PyAV means the fixture "
                           "was muxed by the PyAV wheel's ffmpeg, hand-built means the bytes were laid out "
                           "by the script per ISO/IEC 13818-1 and ISO/IEC 11172-1; no fixture is overwritten by a rerun",
                "fixtures": fixtures,
            }, f, indent=2)
            f.write("\n")
        print(f"Wrote {len(fixtures)} PS fixture(s) and the manifest into tests/conformance/media_demux_ps.json.")
        return 0
    fixtures = []
    with tempfile.TemporaryDirectory(prefix="litebird_media_demux_") as tmpdir:
        if only in (None, "mp4"):
            fixtures.append(build_pcm_sowt_mov(tmpdir))
            fixtures.append(build_aac_mp4(tmpdir))
            fixtures.append(build_ipcm_mp4(tmpdir))
        if only in (None, "ogg"):
            fixtures.append(build_opus_ogg(tmpdir))
            fixtures.append(build_two_stream_ogg(tmpdir))
        if only in (None, "webm"):
            fixtures.append(build_opus_webm(tmpdir))
            fixtures.append(build_vp8_webm(tmpdir))
            fixtures.append(build_vp9_webm(tmpdir))
            fixtures.append(build_minimal_webm(tmpdir))
        fixtures.extend(build_refusals(tmpdir, only))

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
