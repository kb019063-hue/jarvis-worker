#!/usr/bin/env python3
"""Spec-backed conformance oracle for HTMLMediaElement (<audio>/<video>),
MediaSource/Web Audio, WebCodecs, and WebGL 1/2.

Executes every case in tests/conformance/media_webgl_codecs.json inside
Litebird via `--run-script` against expected values derived strictly from the
published WHATWG HTML, W3C MSE / Web Audio / WebCodecs, and Khronos WebGL
specifications.

Grading contract (same as tools/conformance/render_check.py and verify_avif.py):
  - PASS  : case without known_failure matches spec-expected JSON value.
  - KNOWN : case with known_failure does NOT match expected (printed with reason,
            never counted as a pass).
  - FIXED : case with known_failure NOW matches expected -> exits 1 so the
            implementer removes known_failure and promotes it to permanent CI.
  - FAIL  : case without known_failure differs, throws unexpectedly, or goes
            missing -> exits 1 immediately.
"""

from __future__ import annotations

import argparse
import base64
import json
import math
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_CORPUS = ROOT / "tests/conformance/media_webgl_codecs.json"
DEFAULT_BINARY = ROOT / "build/litebird"
MARKER = "__LB_MWC_RESULT__:"


def make_pcm_wav_bytes(sample_rate: int = 8000, duration_s: float = 0.1, freq_hz: float = 440.0) -> bytes:
    """Generate a valid uncompressed 16-bit mono PCM RIFF/WAVE file."""
    n_samples = int(round(sample_rate * duration_s))
    pcm = bytearray()
    for i in range(n_samples):
        val = int(round(16000.0 * math.sin(2.0 * math.pi * freq_hz * i / sample_rate)))
        pcm.extend(struct.pack("<h", max(-32768, min(32767, val))))
    data_size = len(pcm)
    num_channels = 1
    bits_per_sample = 16
    byte_rate = sample_rate * num_channels * (bits_per_sample // 8)
    block_align = num_channels * (bits_per_sample // 8)
    fmt_chunk = struct.pack(
        "<4sIHHIIHH",
        b"fmt ",
        16,
        1,  # PCM
        num_channels,
        sample_rate,
        byte_rate,
        block_align,
        bits_per_sample,
    )
    data_chunk = struct.pack("<4sI", b"data", data_size) + bytes(pcm)
    riff_size = 4 + len(fmt_chunk) + len(data_chunk)
    return struct.pack("<4sI4s", b"RIFF", riff_size, b"WAVE") + fmt_chunk + data_chunk


def make_pcm_wav_data_uri() -> str:
    return "data:audio/wav;base64," + base64.b64encode(make_pcm_wav_bytes()).decode("ascii")


def build_probe_script(cases: list[dict[str, Any]], wav_data_uri: str) -> str:
    lines: list[str] = [
        f"var __PCM_WAV_DATA_URI__ = {json.dumps(wav_data_uri)};",
        f"var __MARKER__ = {json.dumps(MARKER)};",
        "function __emit__(name, status, value) {",
        "  console.log(__MARKER__ + JSON.stringify({ name: name, status: status, value: value }));",
        "}",
        "function __runSync__(name, fn) {",
        "  try {",
        "    __emit__(name, 'ok', fn());",
        "  } catch (e) {",
        "    __emit__(name, 'throw', (e && e.name ? e.name + ': ' : '') + String(e));",
        "  }",
        "}",
        "function __runAsync__(name, fn) {",
        "  try {",
        "    var res = fn();",
        "    if (res && typeof res.then === 'function') {",
        "      res.then(",
        "        function(v) { __emit__(name, 'ok', v); },",
        "        function(e) { __emit__(name, 'throw', (e && e.name ? e.name + ': ' : '') + String(e)); }",
        "      );",
        "    } else {",
        "      __emit__(name, 'ok', res);",
        "    }",
        "  } catch (e) {",
        "    __emit__(name, 'throw', (e && e.name ? e.name + ': ' : '') + String(e));",
        "  }",
        "}",
    ]
    for c in cases:
        runner = "__runAsync__" if c.get("async") else "__runSync__"
        lines.append(f"{runner}({json.dumps(c['name'])}, function() {{ {c['script']} }});")
    return "\n".join(lines) + "\n"


def parse_probe_output(stdout: str) -> dict[str, dict[str, Any]]:
    results: dict[str, dict[str, Any]] = {}
    for line in stdout.splitlines():
        if line.startswith(MARKER):
            payload = json.loads(line[len(MARKER) :])
            results[payload["name"]] = payload
    return results


def grade_cases(
    cases: list[dict[str, Any]],
    observed: dict[str, dict[str, Any]],
    strict: bool = False,
) -> tuple[list[dict[str, Any]], dict[str, int]]:
    rows: list[dict[str, Any]] = []
    counts = {"pass": 0, "known": 0, "fixed": 0, "fail": 0}
    for case in cases:
        name = case["name"]
        expected = case["expected"]
        known_reason = case.get("known_failure")
        rec = observed.get(name)
        if rec is None:
            matched = False
            actual_repr = "<missing output>"
            status_raw = "missing"
        else:
            status_raw = rec.get("status", "unknown")
            actual_val = rec.get("value")
            matched = status_raw == "ok" and actual_val == expected
            actual_repr = (
                f"THROWS {actual_val}" if status_raw == "throw" else json.dumps(actual_val)
            )

        if known_reason:
            if matched:
                verdict = "FIXED"
                counts["fixed"] += 1
            elif strict:
                verdict = "FAIL"
                counts["fail"] += 1
            else:
                verdict = "KNOWN"
                counts["known"] += 1
        else:
            if matched:
                verdict = "PASS"
                counts["pass"] += 1
            else:
                verdict = "FAIL"
                counts["fail"] += 1

        rows.append(
            {
                "name": name,
                "domain": case["domain"],
                "verdict": verdict,
                "expected": json.dumps(expected),
                "actual": actual_repr,
                "known_failure": known_reason,
                "status_raw": status_raw,
            }
        )
    return rows, counts


def run_self_tests() -> bool:
    """5 built-in negative controls verifying the grader and WAV fixture."""
    checks_passed = 0
    total = 5

    # 1. Passing case with wrong observed output MUST produce FAIL
    c1 = [{"name": "a", "domain": "webgl", "expected": [1, 2]}]
    _, cnt1 = grade_cases(c1, {"a": {"status": "ok", "value": [1, 999]}})
    assert cnt1["fail"] == 1 and cnt1["pass"] == 0, f"Control 1 failed: {cnt1}"
    checks_passed += 1

    # 2. Passing case that throws unexpectedly MUST produce FAIL
    _, cnt2 = grade_cases(c1, {"a": {"status": "throw", "value": "TypeError: boom"}})
    assert cnt2["fail"] == 1 and cnt2["pass"] == 0, f"Control 2 failed: {cnt2}"
    checks_passed += 1

    # 3. known_failure case that now matches expected MUST produce FIXED
    c3 = [{"name": "b", "domain": "webgl", "expected": True, "known_failure": "unimplemented"}]
    _, cnt3 = grade_cases(c3, {"b": {"status": "ok", "value": True}})
    assert cnt3["fixed"] == 1 and cnt3["known"] == 0, f"Control 3 failed: {cnt3}"
    checks_passed += 1

    # 4. Missing output line (e.g. silent crash) MUST produce FAIL on a non-known case
    _, cnt4 = grade_cases(c1, {})
    assert cnt4["fail"] == 1 and cnt4["pass"] == 0, f"Control 4 failed: {cnt4}"
    checks_passed += 1

    # 5. Generated 100ms 8kHz mono 16-bit PCM WAV header & payload structure
    wav = make_pcm_wav_bytes(sample_rate=8000, duration_s=0.1)
    assert wav[:4] == b"RIFF" and wav[8:12] == b"WAVE", "Bad RIFF/WAVE header"
    riff_size = struct.unpack_from("<I", wav, 4)[0]
    assert riff_size + 8 == len(wav), f"Bad RIFF size: {riff_size + 8} != {len(wav)}"
    fmt_tag, fmt_size, audio_fmt, channels, rate, _, _, bps = struct.unpack_from("<4sIHHIIHH", wav, 12)
    assert (fmt_tag, fmt_size, audio_fmt, channels, rate, bps) == (b"fmt ", 16, 1, 1, 8000, 16)
    data_tag, data_size = struct.unpack_from("<4sI", wav, 36)
    assert data_tag == b"data" and data_size == 800 * 2 and len(wav) == 44 + 1600
    checks_passed += 1

    print(f"self-test: {checks_passed}/{total} negative controls verified")
    return checks_passed == total



# ---------------------------------------------------------------------------
# The container-demux half (Phase 1464): MP4 sample tables and Ogg pages,
# graded three ways — against the manifest's recorded expectations, against
# independent spec parsers written here, and, when the PyAV wheel is
# installed, against ffmpeg's own demux.
# ---------------------------------------------------------------------------

def _u32be(b: bytes, p: int) -> int:
    return struct.unpack_from(">I", b, p)[0]


def parse_isobmff_independently(data: bytes) -> dict:
    """A readable ISO base media walk written from ISO/IEC 14496-12 §8: the
    top-level boxes, the moov's movie header, and per trak the mdhd/hdlr/
    stsd fourcc and the sample table (stts/stsc/stsz/stco/co64), each field
    bounds-checked. This is the oracle's own answer, not the engine's."""
    if len(data) < 8 or data[4:8] not in (b"ftyp", b"moov", b"mdat", b"free", b"skip"):
        return {"status": "NotMp4"}
    out: dict = {"status": "Malformed", "tracks": []}
    pos, end = 0, len(data)
    have_moov = False
    while pos + 8 <= end:
        size = _u32be(data, pos)
        btype = data[pos + 4 : pos + 8]
        header = 8
        if size == 1:
            if pos + 16 > end:
                return {"status": "Malformed", "error": "64-bit size past file"}
            size = struct.unpack_from(">Q", data, pos + 8)[0]
            header = 16
        elif size == 0:
            size = end - pos
        if size < header or pos + size > end:
            return {"status": "Malformed", "error": "box past file"}
        payload, pend = pos + header, pos + size
        if btype == b"ftyp":
            out["brand"] = data[payload : payload + 4].decode("latin1")
        elif btype == b"moof" or btype == b"mfra":
            return {"status": "Unsupported", "error": "movie fragments"}
        elif btype == b"moov":
            have_moov = True
            # mvhd
            p = payload
            while p + 8 <= pend:
                msize = _u32be(data, p)
                mtype = data[p + 4 : p + 8]
                if msize < 8 or p + msize > pend:
                    return {"status": "Malformed", "error": "moov child past moov"}
                mp = p + 8
                if mtype == b"mvhd":
                    v = data[mp]
                    if v == 1:
                        out["timescale"] = _u32be(data, mp + 20)
                        out["duration"] = struct.unpack_from(">Q", data, mp + 24)[0]
                    else:
                        out["timescale"] = _u32be(data, mp + 12)
                        out["duration"] = _u32be(data, mp + 16)
                elif mtype == b"trak":
                    trk = _walk_trak_independently(data, p + 8, p + msize)
                    if "error" in trk:
                        return {"status": "Malformed", "error": trk["error"]}
                    if trk:
                        out["tracks"].append(trk)
                p += msize
        pos = pend
    if not have_moov:
        return {"status": "NotMp4", "error": "no moov"}
    if not out["tracks"]:
        return {"status": "Malformed", "error": "no readable track"}
    out["status"] = "Ok"
    return out


def _walk_trak_independently(data: bytes, start: int, end: int) -> dict:
    """One trak: mdhd, hdlr, and the stbl's sample table, per the spec."""
    trk: dict = {}
    p = start
    while p + 8 <= end:
        size = _u32be(data, p)
        btype = data[p + 4 : p + 8]
        if size < 8 or p + size > end:
            return {"error": "trak child past trak"}
        payload, pend = p + 8, p + size
        if btype == b"tkhd":
            v = data[payload]
            trk["id"] = _u32be(data, payload + (20 if v == 1 else 12))
        elif btype == b"mdia":
            q = payload
            while q + 8 <= pend:
                msize = _u32be(data, q)
                mtype = data[q + 4 : q + 8]
                if msize < 8 or q + msize > pend:
                    return {"error": "mdia child past mdia"}
                mp = q + 8
                if mtype == b"mdhd":
                    v = data[mp]
                    if v == 1:
                        trk["timescale"] = _u32be(data, mp + 20)
                        trk["duration"] = struct.unpack_from(">Q", data, mp + 24)[0]
                    else:
                        trk["timescale"] = _u32be(data, mp + 12)
                        trk["duration"] = _u32be(data, mp + 16)
                elif mtype == b"hdlr":
                    trk["handler"] = data[mp + 8 : mp + 12].decode("latin1")
                elif mtype == b"minf":
                    st = _walk_stbl_independently(data, mp, q + msize)
                    if "error" in st:
                        return st
                    trk.update(st)
                q += msize
        p += size
    return trk


def _walk_stbl_independently(data: bytes, start: int, end: int) -> dict:
    """stsd's first entry fourcc, stts runs, stsc runs, stsz, stco/co64 —
    and the sample table they assemble: offset, size and duration per
    sample, exactly as ISO/IEC 14496-12 §8 puts them together."""
    st: dict = {}
    runs_t: list = []      # stts (count, delta)
    runs_c: list = []      # stsc (first_chunk, per_chunk)
    sizes: list = []
    uniform = 0
    offsets: list = []
    p = start
    while p + 8 <= end:
        size = _u32be(data, p)
        btype = data[p + 4 : p + 8]
        if size < 8 or p + size > end:
            return {"error": "stbl child past stbl"}
        payload, pend = p + 8, p + size
        if btype == b"stsd":
            n = _u32be(data, payload + 4)
            if n < 1:
                return {"error": "stsd holds no entries"}
            esize = _u32be(data, payload + 8)
            st["codec"] = data[payload + 12 : payload + 16].decode("latin1")
            if payload + 8 + esize > pend:
                return {"error": "stsd entry past stsd"}
            if st["codec"] in ("mp4a", "sowt", "twos", "raw ", "ipcm", "fpcm", "lpcm", "opus", "flac", "alac"):
                q = payload + 8 + 8 + 6 + 2      # head + reserved + dref index
                # QuickTime v0 / ISO fields: version..rate are the same bytes.
                st["channels"] = struct.unpack_from(">H", data, q + 8)[0]
                st["bits"] = struct.unpack_from(">H", data, q + 10)[0]
                st["rate"] = struct.unpack_from(">I", data, q + 16)[0] >> 16
        elif btype == b"stts":
            n = _u32be(data, payload + 4)
            q = payload + 8
            for _ in range(n):
                runs_t.append((_u32be(data, q), _u32be(data, q + 4)))
                q += 8
        elif btype == b"stsc":
            n = _u32be(data, payload + 4)
            q = payload + 8
            for _ in range(n):
                runs_c.append((_u32be(data, q), _u32be(data, q + 4)))
                q += 12
        elif btype == b"stbl":
            sub = _walk_stbl_independently(data, payload, pend)
            if "error" in sub:
                return sub
            st.update(sub)
        elif btype == b"stsz":
            uniform = _u32be(data, payload + 4)
            n = _u32be(data, payload + 8)
            if uniform == 0:
                q = payload + 12
                for _ in range(n):
                    sizes.append(_u32be(data, q))
                    q += 4
        elif btype in (b"stco", b"co64"):
            n = _u32be(data, payload + 4)
            q = payload + 8
            for _ in range(n):
                if btype == b"co64":
                    offsets.append(struct.unpack_from(">Q", data, q)[0])
                    q += 8
                else:
                    offsets.append(_u32be(data, q))
                    q += 4
        p += size
    if not offsets:
        # This walk saw no sample-table boxes of its own (it was called on a
        # parent span and a nested stbl did the work): keep what came up.
        return st
    # Assemble the sample table.
    samples: list = []
    t_run, t_left, t_delta = 0, 0, 0
    for c, off in enumerate(offsets):
        per = 0
        for first, per_run in reversed(runs_c):
            if first <= c + 1:
                per = per_run
                break
        for _ in range(per):
            sz = uniform if uniform else (sizes[len(samples)] if len(samples) < len(sizes) else 0)
            if t_left == 0:
                if t_run < len(runs_t):
                    t_left, t_delta = runs_t[t_run]
                    t_run += 1
            if t_left > 0:
                t_left -= 1
            samples.append({"offset": off, "size": sz, "duration": t_delta})
            off += sz
    st["samples"] = samples
    return st


def parse_ogg_independently(data: bytes) -> dict:
    """An RFC 3533 page walk written from the RFC: capture pattern, version,
    flags, granule, serial, sequence, the CRC the RFC's polynomial gives with
    the field zeroed, the segment table, and the first packet's codec magic."""
    if len(data) < 4 or data[:4] != b"OggS":
        return {"status": "NotOgg"}
    out: dict = {"status": "Ok", "pages": 0, "streams": []}
    pos, end = 0, len(data)
    serials: dict = {}
    table = []
    for i in range(256):
        r = i << 24
        for _ in range(8):
            r = ((r << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if r & 0x80000000 else (r << 1) & 0xFFFFFFFF
        table.append(r)

    def crc32_ogg(buf: bytes) -> int:
        crc = 0
        for byte in buf:
            crc = (crc << 8) & 0xFFFFFFFF ^ table[(crc >> 24) ^ byte]
            crc &= 0xFFFFFFFF
        return crc

    while pos + 27 <= end:
        if data[pos : pos + 4] != b"OggS":
            return {"status": "Malformed", "error": "capture pattern"}
        if data[pos + 4] != 0:
            return {"status": "Malformed", "error": "version"}
        seg_count = data[pos + 26]
        if pos + 27 + seg_count > end:
            return {"status": "Malformed", "error": "segment table past file"}
        segs = data[pos + 27 : pos + 27 + seg_count]
        payload_size = sum(segs)
        if pos + 27 + seg_count + payload_size > end:
            return {"status": "Malformed", "error": "payload past file"}
        page_len = 27 + seg_count + payload_size
        zeroed = bytearray(data[pos : pos + page_len])
        zeroed[22:26] = b"\x00\x00\x00\x00"
        if crc32_ogg(bytes(zeroed)) != struct.unpack_from("<I", data, pos + 22)[0]:
            return {"status": "Malformed", "error": "CRC"}
        serial = struct.unpack_from("<I", data, pos + 14)[0]
        flags = data[pos + 5]
        granule = struct.unpack_from("<q", data, pos + 6)[0]
        if serial not in serials:
            serials[serial] = {"serial": serial, "pages": 0, "codec": "",
                               "last_granule": 0, "first_packet": b"",
                               "packet_open": False}
        st = serials[serial]
        st["pages"] += 1
        if granule != -1:
            st["last_granule"] = granule
        p = pos + 27 + seg_count
        for s in segs:
            if len(st["first_packet"]) < 512:
                st["first_packet"] += data[p : p + min(s, 512 - len(st["first_packet"]))]
            p += s
            if s < 255:
                if not st["codec"]:
                    fp = st["first_packet"]
                    if fp[:7] == b"\x01vorbis":
                        st["codec"] = "vorbis"
                    elif fp[:8] == b"OpusHead":
                        st["codec"] = "opus"
                    elif fp[:5] == b"\x7fFLAC":
                        st["codec"] = "flac"
                    elif fp[:7] == b"\x80theora":
                        st["codec"] = "theora"
                    elif fp[:8] == b"Speex   ":
                        st["codec"] = "speex"
                st["packet_open"] = False
            else:
                st["packet_open"] = True
        out["pages"] += 1
        pos += page_len
    out["streams"] = list(serials.values())
    if not out["streams"]:
        return {"status": "Malformed", "error": "no stream"}
    return out



def parse_matroska_independently(data: bytes) -> dict:
    """An EBML/Matroska walk written from RFC 8794 and the Matroska spec:
    variable-length IDs and sizes, the DocType, Info's scale and duration,
    Tracks' entries, and Clusters' blocks with their lacing — the oracle's
    own answer, not the engine's."""
    out: dict = {"status": "Malformed", "tracks": [], "frames": []}

    def id_len(b: int) -> int:
        for bit in range(7, -1, -1):
            if b & (1 << bit):
                return 8 - bit
        return 0

    def elements(start: int, end: int):
        p = start
        while p < end:
            length = id_len(data[p]) if p < end else 0
            if length == 0 or p + length > end:
                out["error"] = "an element ID runs past its parent"
                return
            eid = int.from_bytes(data[p : p + length], "big")
            q = p + length
            if q >= end:
                out["error"] = "an element size runs past its parent"
                return
            slen = id_len(data[q])
            if slen == 0 or q + slen > end:
                out["error"] = "an element size runs past its parent"
                return
            raw = int.from_bytes(data[q : q + slen], "big")
            marker = (1 << (7 * slen)) - 1
            size = raw & marker
            unknown = size == marker
            payload = q + slen
            content = (end - payload) if unknown else size
            if payload + content > end:
                out["error"] = "an element's payload runs past its parent"
                return
            yield eid, payload, content, unknown
            if out.get("error"):
                return
            p = payload + content

    scale = 1000000
    duration = 0.0

    def walk(start: int, end: int, in_cluster: bool, cluster_ticks: int) -> None:
        nonlocal scale, duration
        for eid, payload, content, unknown in elements(start, end):
            if out.get("error"):
                return
            pend = payload + content
            if eid == 0x1A45DFA3:                       # EBML header
                for cid, cp, cc, _ in elements(payload, pend):
                    if cid == 0x4282:
                        out["doc_type"] = data[cp : cp + cc].decode("latin1")
            elif eid == 0x18538067 or eid == 0xAE or eid == 0xA0:   # Segment/TrackEntry/BlockGroup
                walk(payload, pend, in_cluster, cluster_ticks)
            elif eid == 0x1549A966:                     # Info
                for cid, cp, cc, _ in elements(payload, pend):
                    if cid == 0x2AD7B1:
                        scale = int.from_bytes(data[cp : cp + cc], "big") or 1000000
                    elif cid == 0x4489:
                        raw = data[cp : cp + cc]
                        if len(raw) == 8:
                            import struct as _s
                            duration = _s.unpack(">d", raw)[0] * scale
                        elif len(raw) == 4:
                            import struct as _s
                            duration = _s.unpack(">f", raw)[0] * scale
            elif eid == 0x1654AE6B:                     # Tracks
                for tid, tp, tc, _ in elements(payload, pend):
                    if tid == 0xAE:
                        track = {"codec": "", "kind": "other"}
                        for fid, fp, fc, _ in elements(tp, tp + tc):
                            if fid == 0xD7:
                                track["number"] = int.from_bytes(data[fp : fp + fc], "big")
                            elif fid == 0x83:
                                ttype = int.from_bytes(data[fp : fp + fc], "big")
                                track["kind"] = "video" if ttype == 1 else ("audio" if ttype == 2 else "other")
                            elif fid == 0x86:
                                track["codec"] = data[fp : fp + fc].decode("latin1")
                            elif fid == 0xE0:
                                for vid, vp, vc, _ in elements(fp, fp + fc):
                                    if vid == 0xB0:
                                        track["width"] = int.from_bytes(data[vp : vp + vc], "big")
                                    elif vid == 0xBA:
                                        track["height"] = int.from_bytes(data[vp : vp + vc], "big")
                            elif fid == 0xE1:
                                for aid, ap, ac, _ in elements(fp, fp + fc):
                                    if aid == 0xB5:
                                        import struct as _s
                                        rawf = data[ap : ap + ac]
                                        track["rate"] = (_s.unpack(">d", rawf)[0] if len(rawf) == 8
                                                         else _s.unpack(">f", rawf)[0])
                                    elif aid == 0x9F:
                                        track["channels"] = int.from_bytes(data[ap : ap + ac], "big")
                        out["tracks"].append(track)
            elif eid == 0x1F43B675:                     # Cluster
                ticks = cluster_ticks
                # The timecode element comes first in honest files; a pass to
                # find it, then a pass for the blocks, is what the spec orders.
                for cid, cp, cc, _ in elements(payload, pend):
                    if cid == 0xE7:
                        ticks = int.from_bytes(data[cp : cp + cc], "big")
                for bid, bp, bc, _ in elements(payload, pend):
                    if bid == 0xA3:                     # SimpleBlock
                        read_block_independently(bp, bc, ticks, scale)
                    elif bid == 0xA0:                   # BlockGroup
                        for gid, gp, gc, _ in elements(bp, bp + bc):
                            if gid == 0xA1:
                                read_block_independently(gp, gc, ticks, scale, keyframe=False)

    def read_block_independently(payload: int, size: int, ticks: int, scale: int,
                                 keyframe: "bool | None" = True) -> None:
        p = payload
        tlen = id_len(data[p])
        track = int.from_bytes(data[p : p + tlen], "big") & ((1 << (7 * tlen)) - 1)
        p += tlen
        rel = int.from_bytes(data[p : p + 2], "big")
        if rel >= 0x8000:
            rel -= 0x10000
        p += 2
        flags = data[p]
        p += 1
        kf = (flags & 0x80) != 0 if keyframe else False
        lacing = (flags >> 1) & 0x03
        timestamp = ticks * scale + rel * scale
        if lacing == 0:
            out["frames"].append({"track": track, "timestamp": timestamp,
                                  "offset": p, "size": size - (p - payload), "keyframe": kf})
            return
        count = data[p] + 1
        p += 1
        if lacing == 1:                                  # Xiph
            sizes = []
            acc = 0
            for _ in range(count - 1):
                s = data[p]
                sizes.append(s)
                acc += s
                p += 1
            sizes.append(size - (p - payload) - acc)
            for s in sizes:
                out["frames"].append({"track": track, "timestamp": timestamp,
                                      "offset": p, "size": s, "keyframe": kf})
                p += s
        elif lacing == 2:                                # fixed
            rest = size - (p - payload)
            each = rest // count
            for _ in range(count):
                out["frames"].append({"track": track, "timestamp": timestamp,
                                      "offset": p, "size": each, "keyframe": kf})
                p += each
        else:                                            # EBML lacing
            slen = id_len(data[p])
            first = int.from_bytes(data[p : p + slen], "big") & ((1 << (7 * slen)) - 1)
            p += slen
            sizes = [first]
            prev = first
            for _ in range(count - 2):
                dlen = id_len(data[p])
                raw = int.from_bytes(data[p : p + dlen], "big") & ((1 << (7 * dlen)) - 1)
                modulus = 1 << (7 * dlen)
                delta = raw if raw < modulus // 2 else raw - modulus
                prev += delta
                sizes.append(prev)
                p += dlen
            sizes.append(size - (p - payload) - sum(sizes))
            for s in sizes:
                out["frames"].append({"track": track, "timestamp": timestamp,
                                      "offset": p, "size": s, "keyframe": kf})
                p += s

    if len(data) < 4 or data[:4] != bytes([0x1A, 0x45, 0xDF, 0xA3]):
        out["status"] = "NotWebm"
        out["error"] = "no EBML header"
        return out
    walk(0, len(data), False, 0)
    if out.get("error"):
        out["status"] = "Malformed"
        return out
    if out.get("doc_type") != "webm":
        out["status"] = "NotWebm"
        return out
    out["duration"] = duration
    out["scale"] = scale
    for t in out["tracks"]:
        t["frames"] = sum(1 for f in out["frames"] if f["track"] == t.get("number"))
    out["status"] = "Ok"
    return out



def parse_mp3_independently(data: bytes) -> dict:
    """An independent MPEG audio frame walk, from the ISO/IEC 11172-3 tables
    and the ID3v2 tag specification, written against the specification
    rather than the engine: it is the differential answer the engine's
    Mp3Container is graded against."""
    out: dict = {"status": "Ok", "error": "", "frames": [], "has_xing": False,
                 "xing_frames": 0, "xing_bytes": 0}
    # The bitrate tables, kbps, [mpeg1_or_mpeg2][layer][index]; MPEG-2.5
    # shares MPEG-2's table.
    BR = {
        0: [[0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448],
            [0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384],
            [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320]],
        1: [[0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256],
            [0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160],
            [0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160]],
    }
    HZ = {1: [44100, 48000, 32000], 2: [22050, 24000, 16000], 25: [11025, 12000, 8000]}

    pos = 0
    if data[:3] == b"ID3" and len(data) >= 10:
        if data[3] in (2, 3, 4):
            tag = ((data[6] & 0x7F) << 21) | ((data[7] & 0x7F) << 14) | ((data[8] & 0x7F) << 7) | (data[9] & 0x7F)
            if 10 + tag > len(data):
                out["status"] = "Malformed"
                out["error"] = "the ID3 tag's size runs past the file"
                return out
            pos = 10 + tag

    first = None
    sample = 0
    n = len(data)
    while pos < n:
        if data[pos] != 0xFF or pos + 1 >= n or (data[pos + 1] & 0xE0) != 0xE0:
            pos += 1
            continue
        b1 = data[pos + 1]
        b2 = data[pos + 2] if pos + 2 < n else 0
        b3 = data[pos + 3] if pos + 3 < n else 0
        vb = (b1 >> 3) & 3
        lb = (b1 >> 1) & 3
        bri = (b2 >> 4) & 15
        sri = (b2 >> 2) & 3

        if vb == 1 or lb == 0 or bri in (0, 15) or sri == 3:
            kind = "Unsupported" if bri == 0 else "Malformed"
            why = ("the reserved MPEG version" if vb == 1 else
                   "the reserved layer" if lb == 0 else
                   "the free-format bitrate" if bri == 0 else
                   "the bad bitrate entry" if bri == 15 else
                   "the reserved samplerate")
            if first is not None:
                out["status"] = kind
                out["error"] = f"a frame names {why}"
                return out
            pos += 1
            continue
        ver = {3: 1, 2: 2, 0: 25}[vb]
        layer = {3: 1, 2: 2, 1: 3}[lb]
        kbps = BR[0 if ver == 1 else 1][layer - 1][bri]
        hz = HZ[ver][sri]
        pad = (b2 >> 1) & 1
        channels = 1 if ((b3 >> 6) & 3) == 3 else 2
        spf = 384 if layer == 1 else (1152 if (layer == 2 or ver == 1) else 576)
        size = (12 * kbps * 1000 // hz + pad) * 4 if layer == 1 else (spf // 8) * kbps * 1000 // hz + pad
        if first is None:
            first = (ver, layer, hz, channels)
            # The Xing/Info tag, behind the side info (17 bytes mono MPEG-1
            # Layer III, 32 otherwise; 9 and 17 for MPEG-2).
            crc = 2 if (b1 & 1) == 0 else 0
            side = (9 if ver != 1 else 17) if channels == 1 else (17 if ver != 1 else 32)
            at = pos + 4 + crc + side
            if layer == 3 and at + 12 <= n and data[at:at + 4] in (b"Xing", b"Info"):
                flags = int.from_bytes(data[at + 4:at + 8], "big")
                p = at + 8
                if flags & 1:
                    out["xing_frames"] = int.from_bytes(data[p:p + 4], "big")
                    p += 4
                if flags & 2:
                    out["xing_bytes"] = int.from_bytes(data[p:p + 4], "big")
                out["has_xing"] = (flags & 1) != 0
            at2 = pos + 4 + crc + 36
            if layer == 3 and at2 + 18 <= n and data[at2:at2 + 4] == b"VBRI":
                out["has_vbri"] = True
                out["vbri_frames"] = int.from_bytes(data[at2 + 14:at2 + 18], "big")
        elif first != (ver, layer, hz, channels):
            out["status"] = "Malformed"
            out["error"] = "a frame's header disagrees with the first frame"
            return out
        if pos + size > n:
            out["status"] = "Malformed"
            out["error"] = "a frame's bytes run past the file"
            return out
        out["frames"].append({"offset": pos, "size": size, "sample_index": sample})
        sample += spf
        pos += size
    if first is None:
        out["status"] = "NotMp3"
        out["error"] = "no readable MPEG audio frame"
        return out
    ver, layer, hz, channels = first
    out["frame_count"] = len(out["frames"])
    out.update(version={1: "MPEG1", 2: "MPEG2", 25: "MPEG2.5"}[ver], layer=layer,
               rate=hz, channels=channels,
               samples_per_frame=384 if layer == 1 else (1152 if (layer == 2 or ver == 1) else 576))
    out["duration_ns"] = int(out["frame_count"] * out["samples_per_frame"] * 1_000_000_000 // hz)
    return out



def parse_ts_independently(data: bytes) -> dict:
    """An independent MPEG-TS walk, from ISO/IEC 13818-1 written against the
    specification rather than the engine: 188-byte packets, PSI sections
    with their CRC-32/MPEG checked, PES packets reassembled per PID with the
    PTS stamps decoded. PSI sections that span packets are refused, as the
    engine refuses them."""
    out: dict = {"status": "Ok", "error": "", "programmes": [], "packets": len(data) // 188}

    def crc32_mpeg(buf):
        crc = 0xFFFFFFFF
        for b in buf:
            crc ^= b << 24
            for _ in range(8):
                crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if crc & 0x80000000 else (crc << 1) & 0xFFFFFFFF
        return crc

    if len(data) < 188 or len(data) % 188 != 0:
        out["status"] = "Malformed"
        out["error"] = "not a whole number of 188-byte packets"
        return out

    def payload_of(packet):
        control = (packet[3] >> 4) & 0x03
        if control in (2, 3):
            at = 5 + packet[4]
            return packet[at:] if control == 3 else b""
        return packet[4:]

    # Pass one: the PSI tables (a PAT on PID 0, PMTs on the PIDs it names),
    # each read from the one packet the section sits in.
    pat = {}          # programme number -> PMT PID
    pmts = {}         # PMT PID -> (pcr pid, [(stream_type, pid)])
    for index in range(len(data) // 188):
        packet = data[index * 188:(index + 1) * 188]
        if packet[0] != 0x47:
            out["status"] = "Malformed"
            out["error"] = f"sync lost at packet {index}"
            return out
        if ((packet[3] >> 6) & 0x03) != 0:
            out["status"] = "Unsupported"
            out["error"] = f"packet {index} on PID {((packet[1] & 0x1F) << 8) | packet[2]} is scrambled"
            return out
        pid = ((packet[1] & 0x1F) << 8) | packet[2]
        if (packet[1] & 0x40) == 0 or pid == 0x1FFF:
            continue
        if pid != 0x0000 and pid not in pmts and not pat:
            continue
        if pid != 0x0000 and pid not in pat.values():
            continue
        payload = payload_of(packet)
        if not payload or payload[0] != 0x00:
            continue
        section = payload[1:]
        length = ((section[1] & 0x0F) << 8) | section[2]
        if 3 + length > len(section):
            out["status"] = "Unsupported"
            out["error"] = "a PSI section spans TS packets"
            return out
        # The section length counts its own CRC: the bytes the CRC covers run
        # to 3 + length - 4, and the CRC itself sits right behind them.
        body = section[:3 + length - 4]
        if crc32_mpeg(body) != int.from_bytes(section[3 + length - 4:3 + length], "big"):
            out["status"] = "Malformed"
            out["error"] = "a PSI section's CRC32 does not match its bytes"
            return out
        if pid == 0x0000:
            at = 8
            while at + 4 <= 3 + length - 4:
                number = (section[at] << 8) | section[at + 1]
                if number != 0:
                    pat[number] = ((section[at + 2] & 0x1F) << 8) | section[at + 3]
                at += 4
        else:
            pcr = ((section[8] & 0x1F) << 8) | section[9]
            entries = []
            at = 12
            while at + 5 <= 3 + length - 4:
                stream_type = section[at]
                entry_pid = ((section[at + 1] & 0x1F) << 8) | section[at + 2]
                info = ((section[at + 3] & 0x0F) << 8) | section[at + 4]
                entries.append((stream_type, entry_pid))
                at += 5 + info
            pmts[pid] = (pcr, entries)

    if not pat:
        out["status"] = "Malformed"
        out["error"] = "no PAT (PID 0) packet was found in the stream"
        return out

    # Pass two: reassemble the PES units on each elementary PID, decode the
    # stamps, and build the programmes the tables describe.
    streams = {}      # pid -> {"units": [...], "current": bytearray | None}
    for index in range(len(data) // 188):
        packet = data[index * 188:(index + 1) * 188]
        pid = ((packet[1] & 0x1F) << 8) | packet[2]
        if pid == 0x1FFF or pid == 0x0000 or pid in pmts:
            continue
        if not any(pid == e[1] for (_, entries) in pmts.values() for e in entries):
            continue
        payload = payload_of(packet)
        if not payload:
            continue
        acc = streams.setdefault(pid, {"units": [], "current": None})
        if (packet[1] & 0x40) != 0:
            if acc["current"] is not None:
                acc["units"].append(bytes(acc["current"]))
            acc["current"] = bytearray(payload)
        elif acc["current"] is not None:
            acc["current"] += payload
    for acc in streams.values():
        if acc["current"] is not None:
            acc["units"].append(bytes(acc["current"]))

    for number, pmt_pid in sorted(pat.items()):
        pcr, entries = pmts.get(pmt_pid, (0, []))
        programme = {"program_number": number, "pmt_pid": pmt_pid, "pcr_pid": pcr, "tracks": []}
        for stream_type, pid in entries:
            track = {"pid": pid, "stream_type": stream_type, "samples": []}
            for unit in streams.get(pid, {"units": []})["units"]:
                if len(unit) < 9 or unit[:3] != b"\x00\x00\x01":
                    continue
                sample = {"pes_size": len(unit)}
                header = 9 + unit[8]
                sample["payload_size"] = len(unit) - header
                flags = (unit[7] >> 6) & 0x03
                if flags & 0x02:
                    v = unit[9:14]
                    sample["pts"] = (((v[0] >> 1) & 0x07) << 30) | (v[1] << 22) | \
                                    (((v[2] >> 1) & 0x7F) << 15) | (v[3] << 7) | ((v[4] >> 1) & 0x7F)
                if flags & 0x01:
                    v = unit[14:19]
                    sample["dts"] = (((v[0] >> 1) & 0x07) << 30) | (v[1] << 22) | \
                                    (((v[2] >> 1) & 0x7F) << 15) | (v[3] << 7) | ((v[4] >> 1) & 0x7F)
                track["samples"].append(sample)
            programme["tracks"].append(track)
        out["programmes"].append(programme)
    return out


def parse_ps_independently(data: bytes) -> dict:
    """An independent MPEG-PS walk, from ISO/IEC 13818-1 §2.5 and
    ISO/IEC 11172-1 §2.3/§2.4 written against the specifications
    rather than the engine: pack headers in both dialects with their
    SCR and mux rate, system headers with their bounds and per-stream
    buffer entries, the program stream map's stream types (its CRC
    read past, not checked, as ffmpeg's demuxer does), and PES
    packets located by their lengths — stuffing skipped, the MPEG-2
    header and the MPEG-1 buffer/stamp header decoded, the PTS/DTS
    stamps read. A PES packet whose length is 0 is one unbounded
    sample across the pack headers inside its span, as the engine
    reads it."""
    out: dict = {"status": "Ok", "error": "", "packs": 0, "packs_mpeg1": 0,
                 "packs_mpeg2": 0, "mux_rate": 0, "first_scr": 0, "last_scr": 0,
                 "system_headers": 0, "rate_bound": 0, "audio_bound": 0,
                 "video_bound": 0, "padding_bytes": 0, "has_psm": False,
                 "psm_version": -1, "tracks": []}
    if len(data) < 5 or data[:3] != b"\x00\x00\x01" or data[3] != 0xBA \
            or not ((data[4] & 0xC0) == 0x40 or (data[4] & 0xF0) == 0x20):
        out["status"] = "NotMpegPs"
        out["error"] = "the bytes do not open with a pack header start code"
        return out

    class Bits:
        def __init__(self, buf):
            self.buf = buf
            self.at = 0

        def get(self, nbits):
            value = 0
            for _ in range(nbits):
                if self.at // 8 >= len(self.buf):
                    return None
                value = (value << 1) | ((self.buf[self.at // 8] >> (7 - self.at % 8)) & 1)
                self.at += 1
            return value

        def marker(self):
            return self.get(1) == 1

    def stamp(v):
        if len(v) < 5 or not (v[0] & 1 and v[2] & 1 and v[4] & 1):
            return None
        return (((v[0] >> 1) & 0x07) << 30) | (v[1] << 22) | \
               (((v[2] >> 1) & 0x7F) << 15) | (v[3] << 7) | ((v[4] >> 1) & 0x7F)

    def malformed(message):
        out["status"] = "Malformed"
        out["error"] = message
        return out

    type_kind = {0x01: "video", 0x02: "video", 0x10: "video", 0x1B: "video",
                 0x24: "video", 0x03: "audio", 0x04: "audio", 0x0F: "audio",
                 0x11: "audio", 0x81: "audio"}
    tracks: dict = {}
    bounds: dict = {}

    def track_for(stream_id):
        track = tracks.get(stream_id)
        if track is None:
            kind = "video" if 0xE0 <= stream_id <= 0xEF else \
                   ("audio" if 0xC0 <= stream_id <= 0xDF else "data")
            track = {"stream_id": stream_id, "kind": kind, "stream_type": None,
                     "samples": [], "buffer": None}
            tracks[stream_id] = track
        return track

    total_len = len(data)
    pos = 0

    pack_error = [""]

    def read_pack_header(at):
        """Parses one pack header at `at`, records it in the census and
        returns its total size including stuffing; None on error (its
        reason in pack_error). Shared by the main loop and by an
        unbounded PES packet, whose payload continues across the pack
        headers inside its span."""
        pack_error[0] = ""
        if total_len - at < 5:
            pack_error[0] = f"a pack header at offset {at} is truncated"
            return None
        discriminator = data[at + 4]
        is_mpeg2 = (discriminator & 0xC0) == 0x40
        if not is_mpeg2 and (discriminator & 0xF0) != 0x20:
            pack_error[0] = (f"the pack header at offset {at} opens with neither an "
                             "MPEG-2 nor an MPEG-1 identifier")
            return None
        fixed = 14 if is_mpeg2 else 12
        if total_len - at < fixed:
            pack_error[0] = f"a pack header at offset {at} is truncated"
            return None
        bits = Bits(data[at + 4:at + fixed])
        if is_mpeg2:
            bits.get(2)
            scr_top = bits.get(3)
            ok = bits.marker()
            scr_mid = bits.get(15)
            ok = ok and bits.marker()
            scr_low = bits.get(15)
            ok = ok and bits.marker()
            bits.get(9)
            ok = ok and bits.marker()
            mux_rate = bits.get(22)
            ok = ok and bits.marker() and bits.marker()
            bits.get(5)
            stuffing = bits.get(3)
        else:
            bits.get(4)
            scr_top = bits.get(3)
            ok = bits.marker()
            scr_mid = bits.get(15)
            ok = ok and bits.marker()
            scr_low = bits.get(15)
            ok = ok and bits.marker() and bits.marker()
            mux_rate = bits.get(22)
            ok = ok and bits.marker()
            stuffing = 0
        if not ok or None in (scr_top, scr_mid, scr_low, mux_rate, stuffing):
            pack_error[0] = f"a pack header marker bit is not set at offset {at}"
            return None
        header_size = fixed + stuffing
        if at + header_size > total_len:
            pack_error[0] = f"a pack header and its stuffing at offset {at} run past the file"
            return None
        scr = (scr_top << 30) | (scr_mid << 15) | scr_low
        if out["packs"] == 0:
            out["first_scr"] = scr
            out["mux_rate"] = mux_rate
        out["last_scr"] = scr
        out["packs"] += 1
        out["packs_mpeg2" if is_mpeg2 else "packs_mpeg1"] += 1
        return header_size

    def is_top_level(code_byte):
        """A start code that opens a top-level multiplex item (a PES
        packet, a system header, the program stream map, padding,
        private stream 2, or the program end code), as opposed to a
        pack header or a start code inside coded payload."""
        return code_byte in (0xB9, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xFD) or 0xC0 <= code_byte <= 0xEF

    while pos < total_len:
        if total_len - pos < 4 or data[pos:pos + 3] != b"\x00\x00\x01":
            return malformed(f"expected a start code at offset {pos}")
        code = data[pos + 3]
        if code == 0xBA:
            header_size = read_pack_header(pos)
            if header_size is None:
                return malformed(pack_error[0])
            pos += header_size
            continue
        if code == 0xBB:
            if total_len - pos < 6:
                return malformed(f"a system header at offset {pos} is truncated")
            header_length = int.from_bytes(data[pos + 4:pos + 6], "big")
            if pos + 6 + header_length > total_len:
                return malformed(f"a system header at offset {pos} runs past the file")
            if header_length < 6 or (header_length - 6) % 3 != 0:
                return malformed(f"a system header at offset {pos} is not whole entries")
            bits = Bits(data[pos + 6:pos + 6 + header_length])
            ok = bits.marker()
            rate_bound = bits.get(22)
            ok = ok and bits.marker()
            audio_bound = bits.get(6)
            bits.get(1); bits.get(1); bits.get(1); bits.get(1)
            ok = ok and bits.marker()
            video_bound = bits.get(5)
            bits.get(1); bits.get(7)
            if not ok or None in (rate_bound, audio_bound, video_bound):
                return malformed(f"a system header marker bit is not set at offset {pos}")
            out["rate_bound"] = rate_bound
            out["audio_bound"] = audio_bound
            out["video_bound"] = video_bound
            out["system_headers"] += 1
            while bits.at < header_length * 8:
                stream_id = bits.get(8)
                entry_flags = bits.get(2)
                scale = bits.get(1)
                bound = bits.get(13)
                if None in (stream_id, entry_flags, scale, bound) or entry_flags != 3:
                    return malformed(f"a system header stream entry at offset {pos} is not whole")
                bounds[stream_id] = (scale, bound)
            pos += 6 + header_length
            continue
        if code == 0xBC:
            if total_len - pos < 6:
                return malformed(f"a program stream map at offset {pos} is truncated")
            map_length = int.from_bytes(data[pos + 4:pos + 6], "big")
            if pos + 6 + map_length > total_len:
                return malformed(f"a program stream map at offset {pos} runs past the file")
            if map_length < 10:
                return malformed(f"a program stream map at offset {pos} is shorter than its fixed part and CRC")
            current = (data[pos + 6] & 0x80) != 0
            version = data[pos + 6] & 0x1F
            if (data[pos + 7] & 0x01) == 0:
                return malformed(f"a program stream map marker bit is not set at offset {pos}")
            info_length = int.from_bytes(data[pos + 8:pos + 10], "big")
            at = pos + 10 + info_length + 2
            entries_end = pos + 6 + map_length - 4
            if at > entries_end:
                return malformed(f"a program stream map's descriptors at offset {pos} run past the map")
            while at < entries_end:
                if entries_end - at < 4:
                    return malformed(f"a program stream map entry at offset {pos} runs past the map")
                stream_type = data[at]
                stream_id = data[at + 1]
                es_info = int.from_bytes(data[at + 2:at + 4], "big")
                at += 4 + es_info
                if at > entries_end:
                    return malformed(f"a program stream map entry at offset {pos} runs past the map")
                if current:
                    track = track_for(stream_id)
                    track["stream_type"] = stream_type
                    track["kind"] = type_kind.get(stream_type, "data")
            if current:
                out["has_psm"] = True
                out["psm_version"] = version
            pos += 6 + map_length
            continue
        if code in (0xBE, 0xBF):
            if total_len - pos < 6:
                return malformed(f"a packet at offset {pos} is truncated")
            length = int.from_bytes(data[pos + 4:pos + 6], "big")
            if pos + 6 + length > total_len:
                return malformed(f"a packet at offset {pos} runs past the file")
            if code == 0xBE:
                out["padding_bytes"] += length
            pos += 6 + length
            continue
        if code == 0xB9:
            pos += 4
            continue
        if not ((0xC0 <= code <= 0xDF) or (0xE0 <= code <= 0xEF) or code in (0xBD, 0xFD)):
            return malformed(f"unexpected start code 0x{code:02x} at offset {pos}")
        if total_len - pos < 6:
            return malformed(f"a PES packet at offset {pos} is truncated")
        pes_length = int.from_bytes(data[pos + 4:pos + 6], "big")
        unbounded = pes_length == 0
        end = total_len
        if not unbounded:
            end = pos + 6 + pes_length
            if end > total_len:
                return malformed(f"a PES packet on stream 0x{code:02x} at offset {pos} runs past the file")
        p = pos + 6
        while p < end and data[p] == 0xFF:
            p += 1
        if p >= end:
            return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} is all stuffing bytes")
        sample = {"offset": pos}
        payload_begin = end
        header_byte = data[p]
        if (header_byte & 0xC0) == 0x80:
            if end - p < 3:
                return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} is truncated")
            flags = data[p + 1]
            header_data_length = data[p + 2]
            header_end = p + 3 + header_data_length
            if header_end > end:
                return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} runs past its PES packet")
            if flags & 0x80:
                if header_data_length < 5:
                    return malformed(f"a PES header on stream 0x{code:02x} flags a PTS its header cannot hold")
                value = stamp(data[p + 3:p + 8])
                if value is None:
                    return malformed(f"a PTS stamp on stream 0x{code:02x} is not a stamp")
                sample["pts"] = value
                if flags & 0x40:
                    if header_data_length < 10:
                        return malformed(f"a PES header on stream 0x{code:02x} flags a DTS its header cannot hold")
                    value = stamp(data[p + 8:p + 13])
                    if value is None:
                        return malformed(f"a DTS stamp on stream 0x{code:02x} is not a stamp")
                    sample["dts"] = value
            payload_begin = header_end
        else:
            if (header_byte & 0xC0) == 0x40:
                if end - p < 2:
                    return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} is truncated")
                p += 2
                if p >= end:
                    return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} ends inside its buffer field")
                header_byte = data[p]
            if (header_byte & 0xE0) == 0x20:
                if end - p < 5:
                    return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} is truncated")
                value = stamp(data[p:p + 5])
                if value is None:
                    return malformed(f"a PTS stamp on stream 0x{code:02x} is not a stamp")
                sample["pts"] = value
                p += 5
                if header_byte & 0x10:
                    if end - p < 5:
                        return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} is truncated")
                    value = stamp(data[p:p + 5])
                    if value is None:
                        return malformed(f"a DTS stamp on stream 0x{code:02x} is not a stamp")
                    sample["dts"] = value
                    p += 5
            elif header_byte == 0x0F:
                p += 1
            else:
                return malformed(f"a PES header on stream 0x{code:02x} at offset {pos} "
                                 "does not open with a recognised header byte")
            payload_begin = p
        if not unbounded:
            sample["pes_size"] = end - pos
            sample["payload_size"] = end - payload_begin
            track_for(code)["samples"].append(sample)
            pos = end
        else:
            # The payload continues across pack headers: each segment
            # runs to the next pack header whose identifier byte opens
            # a pack, and after that pack header the payload goes on
            # unless a new top-level item opens there, which ends
            # this PES packet at that pack header.
            payload_total = 0
            cursor = payload_begin
            pes_end = total_len
            while True:
                pack_at = total_len
                i = cursor
                while i + 4 <= total_len:
                    if data[i] == 0 and data[i + 1] == 0 and data[i + 2] == 1 and data[i + 3] == 0xBA:
                        if i + 4 >= total_len:
                            pack_at = i
                            break
                        nxt = data[i + 4]
                        if (nxt & 0xC0) == 0x40 or (nxt & 0xF0) == 0x20:
                            pack_at = i
                            break
                    i += 1
                if pack_at == total_len:
                    payload_total += total_len - cursor
                    pes_end = total_len
                    cursor = total_len
                    break
                payload_total += pack_at - cursor
                pack_size = read_pack_header(pack_at)
                if pack_size is None:
                    return malformed(pack_error[0])
                after = pack_at + pack_size
                if after >= total_len:
                    pes_end = pack_at
                    cursor = after
                    break
                if after + 3 < total_len and data[after] == 0 and data[after + 1] == 0 \
                        and data[after + 2] == 1 and is_top_level(data[after + 3]):
                    pes_end = pack_at
                    cursor = after
                    break
                cursor = after
            sample["unbounded"] = True
            sample["pes_size"] = pes_end - pos
            sample["payload_size"] = payload_total
            track_for(code)["samples"].append(sample)
            pos = cursor
    for track in tracks.values():
        if track["stream_id"] in bounds:
            track["buffer"] = bounds[track["stream_id"]]
    out["tracks"] = list(tracks.values())
    return out


def probe_media(binary: Path, media_path: str, pcm_out: "str | None" = None):
    cmd = [str(binary.parent / "media_check"), "--probe-media", media_path]
    if pcm_out is not None:
        cmd.append(pcm_out)
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
    kv: dict = {}
    for line in res.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            kv[k.strip()] = v.strip()
    return res.returncode, kv


def pyav_demux(media_path: str) -> "dict | None":
    """ffmpeg's own answer through the PyAV wheel, when it is installed."""
    try:
        import av  # noqa
    except Exception:
        return None
    import av as _av
    c = _av.open(media_path)
    streams = []
    for s in c.streams:
        if s.type == "audio":
            streams.append({"codec": s.codec_context.name, "rate": int(s.codec_context.sample_rate),
                            "duration": int(s.duration) if s.duration is not None else 0})
    # The packet count spans every stream: an audio-only container answers
    # the same as an audio-only walk, and a video-only WebM answers its
    # block count, which an audio-only walk would zero out.
    packets = sum(1 for _ in c.demux())
    # The container's duration is read before the close: after it, PyAV
    # refuses the attribute, and the MP3 demuxer's EOF lands here first.
    duration = c.duration or 0
    c.close()
    return {"packets": packets, "streams": streams, "duration": duration}



def pyav_decode_pcm(media_path: str) -> "dict | None":
    """ffmpeg's own decode of an MPEG audio file: the interleaved s16 bytes'
    md5 and the sample count, through the PyAV wheel."""
    try:
        import av  # noqa
    except Exception:
        return None
    import numpy as np
    import hashlib
    c = av.open(media_path)
    frames = list(c.decode(audio=0))
    ch = c.streams[0].codec_context.channels
    c.close()
    if ch == 2:
        arrays = [f.to_ndarray() for f in frames]
        interleaved = np.concatenate([a.T.reshape(-1) for a in arrays])
    else:
        interleaved = np.concatenate([f.to_ndarray().reshape(-1) for f in frames])
    if interleaved.dtype != np.int16:
        # The float decoder's frames are scaled to s16 the way the
        # verifier scales the engine's float decode.
        interleaved = np.clip(np.rint(interleaved.astype(np.float64) * 32768),
                              -32768, 32767).astype(np.int16)
    return {"samples": int(len(interleaved)),
            "md5": hashlib.md5(interleaved.astype(np.int16).tobytes()).hexdigest(),
            "bytes": interleaved.astype(np.int16).tobytes()}


def verify_demux(binary: Path, corpus: dict, quiet: bool = False) -> tuple[int, int]:
    """Grades the demux fixtures; returns (passed, failed)."""
    demux = corpus.get("demux_fixtures")
    if not demux:
        return 0, 0
    passed = failed = 0
    pyav = None
    try:
        import av  # noqa: F401
        pyav = True
    except Exception:
        pyav = None

    def check(label: str, ok: bool, detail: str = "") -> None:
        nonlocal passed, failed
        if ok:
            passed += 1
            if not quiet:
                print(f"PASS  [demux] {label}")
        else:
            failed += 1
            print(f"FAIL  [demux] {label}: {detail}")

    for fx in demux["fixtures"]:
        root_path = ROOT / fx["path"]
        data = root_path.read_bytes()
        exp = fx["expect"]
        rc, kv = probe_media(binary, str(root_path))
        # The engine's probe against the manifest's recorded expectations.
        check(f"{fx['name']} status", kv.get("status") == exp["status"],
              f"probe said {kv.get('status')}, manifest says {exp['status']}")
        if exp["status"] != "Ok":
            reason = kv.get("reason", "")
            check(f"{fx['name']} reason", exp.get("reason_contains", "") in reason,
                  f"probe said {reason!r}, manifest wants {exp.get('reason_contains')!r}")
            continue
        if exp["container"] == "mp4":
            ind = parse_isobmff_independently(data)
            # The k=v probe channel strips trailing spaces, and a brand's
            # padding carries no information through it.
            check(f"{fx['name']} brand", (kv.get("brand") or "").rstrip() == (exp.get("brand") or "").rstrip(),
                  f"probe {kv.get('brand')!r} vs manifest {exp.get('brand')!r}")
            trk = ind["tracks"][0] if ind.get("tracks") else {}
            check(f"{fx['name']} independent codec", trk.get("codec") == exp.get("codec"),
                  f"independent parser {trk.get('codec')!r} vs manifest {exp.get('codec')!r}")
            check(f"{fx['name']} engine codec", kv.get("track0_codec") == exp.get("codec"),
                  f"probe {kv.get('track0_codec')!r} vs manifest {exp.get('codec')!r}")
            check(f"{fx['name']} independent tracks", len(ind.get("tracks", [])) == exp.get("tracks"),
                  f"independent parser saw {len(ind.get('tracks', []))}")
            if "samples" in exp:
                check(f"{fx['name']} independent samples", len(trk.get("samples", [])) == exp["samples"],
                      f"independent parser counted {len(trk.get('samples', []))}")
                check(f"{fx['name']} engine samples", kv.get("track0_samples") == str(exp["samples"]),
                      f"probe said {kv.get('track0_samples')}, manifest says {exp['samples']}")
                if pyav is not None and fx.get("pyav_opens"):
                    pd = pyav_demux(str(root_path))
                    want = exp.get("pyav_packets", exp["samples"])
                    check(f"{fx['name']} pyav packets", pd is not None and pd["packets"] == want,
                          f"ffmpeg demuxed {pd['packets'] if pd else None}, manifest says {want}")
            if "rate" in exp:
                check(f"{fx['name']} engine rate", kv.get("track0_rate") == str(exp["rate"]),
                      f"probe said {kv.get('track0_rate')}, manifest says {exp['rate']}")
            if "pcm" in exp:
                check(f"{fx['name']} engine pcm flag", kv.get("track0_pcm") == str(exp["pcm"]),
                      f"probe said {kv.get('track0_pcm')}, manifest says {exp['pcm']}")
            if exp.get("pcm") == 1 and "pcm_frames" in exp:
                import hashlib
                import array
                # A temporary directory of our own, wherever the tree's
                # build/ exists or not: the sanitizer jobs build elsewhere.
                with tempfile.TemporaryDirectory(prefix="litebird-demux-pcm-") as pcm_dir:
                    tmp_pcm = str(Path(pcm_dir) / "demux_pcm.f32")
                    rc2, kv2 = probe_media(binary, str(root_path), pcm_out=tmp_pcm)
                    wrote = kv2.get("pcm_written") == "1"
                    check(f"{fx['name']} pcm written", wrote,
                          f"probe said pcm_written={kv2.get('pcm_written')}, "
                          f"reason {kv2.get('pcm_refused', '')!r}")
                    if not wrote:
                        continue
                    frames = exp["pcm_frames"]
                    raw = open(tmp_pcm, "rb").read()
                    vals = array.array("f")
                    vals.frombytes(raw[: frames * 4 * max(1, exp.get("channels", 1))])
                    as_int = b"".join(
                        struct.pack("<h", max(-32768, min(32767, int(round(v * 32768.0)))))
                        for v in vals
                    )
                    check(f"{fx['name']} pcm frames", kv2.get("pcm_frames") == str(frames),
                          f"probe said {kv2.get('pcm_frames')}, manifest says {frames}")
                md5 = hashlib.md5(as_int).hexdigest()
                if exp.get("pcm_md5"):
                    check(f"{fx['name']} pcm md5 vs ffmpeg's decode", md5 == exp["pcm_md5"],
                          f"engine decode md5 {md5}, ffmpeg's is {exp['pcm_md5']}")
                else:
                    # No reference decode recorded: re-derive the PCM from the
                    # independent parser's sample table and the raw file bytes.
                    expect_bytes = b"".join(
                        data[s["offset"] : s["offset"] + s["size"]] for s in trk.get("samples", [])
                    )
                    check(f"{fx['name']} pcm bytes vs the sample table", as_int == expect_bytes,
                          f"the decode's {len(as_int)} bytes differ from the sample table's {len(expect_bytes)}")
        elif exp["container"] == "ogg":
            ind = parse_ogg_independently(data)
            check(f"{fx['name']} independent status", ind.get("status") == "Ok",
                  f"independent parser said {ind.get('status')}: {ind.get('error', '')}")
            check(f"{fx['name']} independent pages", ind.get("pages") == exp.get("pages"),
                  f"independent parser counted {ind.get('pages')}, manifest says {exp.get('pages')}")
            check(f"{fx['name']} engine pages", kv.get("pages") == str(exp.get("pages")),
                  f"probe said {kv.get('pages')}, manifest says {exp.get('pages')}")
            check(f"{fx['name']} engine streams", kv.get("streams") == str(exp.get("streams")),
                  f"probe said {kv.get('streams')}, manifest says {exp.get('streams')}")
            if "codec" in exp:
                check(f"{fx['name']} engine codec", kv.get("stream0_codec") == exp["codec"],
                      f"probe said {kv.get('stream0_codec')}, manifest says {exp['codec']}")
                check(f"{fx['name']} independent codec", ind["streams"][0]["codec"] == exp["codec"],
                      f"independent parser said {ind['streams'][0]['codec']}")
            if "codec_0" in exp:
                check(f"{fx['name']} engine codecs",
                      kv.get("stream0_codec") == exp["codec_0"] and kv.get("stream1_codec") == exp["codec_1"],
                      f"probe said {kv.get('stream0_codec')},{kv.get('stream1_codec')}")
                check(f"{fx['name']} independent codecs",
                      ind["streams"][0]["codec"] == exp["codec_0"] and ind["streams"][1]["codec"] == exp["codec_1"],
                      f"independent parser said {ind['streams'][0]['codec']},{ind['streams'][1]['codec']}")
            if pyav is not None and fx.get("pyav_opens"):
                pd = pyav_demux(str(root_path))
                check(f"{fx['name']} pyav opens", pd is not None,
                      "ffmpeg refused a file the manifest says it opens")
        elif exp["container"] == "webm":
            ind = parse_matroska_independently(data)
            check(f"{fx['name']} independent status", ind.get("status") == exp["status"],
                  f"independent parser said {ind.get('status')}: {ind.get('error', '')}")
            if exp["status"] != "Ok":
                check(f"{fx['name']} probe status", kv.get("status") == exp["status"],
                      f"probe said {kv.get('status')}, manifest says {exp['status']}")
                if kv.get("container") == "webm" and exp.get("reason_contains"):
                    reason = kv.get("reason", "")
                    check(f"{fx['name']} reason", exp.get("reason_contains", "") in reason,
                          f"probe said {reason!r}, manifest wants {exp.get('reason_contains')!r}")
                continue
            check(f"{fx['name']} doc_type", kv.get("doc_type") == exp.get("doc_type"),
                  f"probe {kv.get('doc_type')!r} vs manifest {exp.get('doc_type')!r}")
            check(f"{fx['name']} independent tracks", len(ind.get("tracks", [])) == exp.get("tracks"),
                  f"independent parser saw {len(ind.get('tracks', []))}")
            check(f"{fx['name']} engine tracks", kv.get("tracks") == str(exp.get("tracks")),
                  f"probe said {kv.get('tracks')}, manifest says {exp.get('tracks')}")
            check(f"{fx['name']} engine codec", kv.get("track0_codec") == exp.get("codec"),
                  f"probe {kv.get('track0_codec')!r} vs manifest {exp.get('codec')!r}")
            check(f"{fx['name']} independent codec",
                  ind["tracks"][0]["codec"] == exp.get("codec"),
                  f"independent parser {ind['tracks'][0]['codec']!r} vs manifest {exp.get('codec')!r}")
            if "rate" in exp:
                check(f"{fx['name']} engine rate",
                      abs(float(kv.get("track0_rate") or 0) - exp["rate"]) < 0.5,
                      f"probe {kv.get('track0_rate')} vs manifest {exp['rate']}")
            if "channels" in exp:
                check(f"{fx['name']} engine channels", kv.get("track0_channels") == str(exp["channels"]),
                      f"probe {kv.get('track0_channels')} vs manifest {exp['channels']}")
            if "width" in exp:
                check(f"{fx['name']} engine width", kv.get("track0_width") == str(exp["width"]),
                      f"probe {kv.get('track0_width')} vs manifest {exp['width']}")
                check(f"{fx['name']} engine height", kv.get("track0_height") == str(exp["height"]),
                      f"probe {kv.get('track0_height')} vs manifest {exp['height']}")
            check(f"{fx['name']} engine frames", kv.get("track0_frames") == str(exp["frames"]),
                  f"probe {kv.get('track0_frames')} vs manifest {exp['frames']}")
            check(f"{fx['name']} independent frames", ind["tracks"][0].get("frames") == exp["frames"],
                  f"independent parser {ind['tracks'][0].get('frames')} vs manifest {exp['frames']}")
            if "duration_ms_at_least" in exp:
                engine_ms = float(kv.get("duration_ns") or 0) / 1e6
                check(f"{fx['name']} duration", engine_ms >= exp["duration_ms_at_least"],
                      f"engine {engine_ms} ms vs ffmpeg's {exp['duration_ms_at_least']} ms floor")
            if "frame0_ms" in exp:
                for i, ms in enumerate((exp["frame0_ms"], exp["frame1_ms"], exp["frame2_ms"])):
                    want_ns = ms * 1000000
                    check(f"{fx['name']} frame{i} timestamp",
                          kv.get(f"frame{i}_timestamp") == str(want_ns),
                          f"probe {kv.get(f'frame{i}_timestamp')} vs manifest {want_ns}")
                for i, s in enumerate(exp.get("laced_frame_sizes", [])):
                    check(f"{fx['name']} laced frame{i} size",
                          kv.get(f"frame{1 + i}_size") == str(s),
                          f"probe {kv.get(f'frame{1 + i}_size')} vs manifest {s}")
            if pyav is not None and fx.get("pyav_opens"):
                pd = pyav_demux(str(root_path))
                want = exp.get("pyav_packets", exp["frames"])
                check(f"{fx['name']} pyav packets", pd is not None and pd["packets"] == want,
                      f"ffmpeg demuxed {pd['packets'] if pd else None}, manifest says {want}")


        elif exp["container"] == "mp3":
            ind = parse_mp3_independently(data)
            check(f"{fx['name']} independent status", ind.get("status") == "Ok",
                  f"independent parser said {ind.get('status')}: {ind.get('error', '')}")
            check(f"{fx['name']} engine container", kv.get("container") == "mp3",
                  f"probe said {kv.get('container')}")
            if "version" in exp:
                check(f"{fx['name']} engine version", kv.get("version") == exp["version"],
                      f"probe {kv.get('version')!r} vs manifest {exp['version']!r}")
                check(f"{fx['name']} independent version", ind.get("version") == exp["version"],
                      f"independent parser {ind.get('version')!r} vs manifest {exp['version']!r}")
            if "layer" in exp:
                check(f"{fx['name']} engine layer", kv.get("layer") == str(exp["layer"]),
                      f"probe {kv.get('layer')} vs manifest {exp['layer']}")
                check(f"{fx['name']} independent layer", ind.get("layer") == exp["layer"],
                      f"independent parser {ind.get('layer')} vs manifest {exp['layer']}")
            if "bitrate" in exp:
                check(f"{fx['name']} engine bitrate", kv.get("bitrate") == str(exp["bitrate"]),
                      f"probe {kv.get('bitrate')} vs manifest {exp['bitrate']}")
            if "rate" in exp:
                check(f"{fx['name']} engine rate", kv.get("rate") == str(exp["rate"]),
                      f"probe {kv.get('rate')} vs manifest {exp['rate']}")
                check(f"{fx['name']} independent rate", ind.get("rate") == exp["rate"],
                      f"independent parser {ind.get('rate')} vs manifest {exp['rate']}")
            if "channels" in exp:
                check(f"{fx['name']} engine channels", kv.get("channels") == str(exp["channels"]),
                      f"probe {kv.get('channels')} vs manifest {exp['channels']}")
                check(f"{fx['name']} independent channels", ind.get("channels") == exp["channels"],
                      f"independent parser {ind.get('channels')} vs manifest {exp['channels']}")
            if "samples_per_frame" in exp:
                check(f"{fx['name']} engine samples per frame", kv.get("samples_per_frame") == str(exp["samples_per_frame"]),
                      f"probe {kv.get('samples_per_frame')} vs manifest {exp['samples_per_frame']}")
                check(f"{fx['name']} independent samples per frame", ind.get("samples_per_frame") == exp["samples_per_frame"],
                      f"independent parser {ind.get('samples_per_frame')} vs manifest {exp['samples_per_frame']}")
            check(f"{fx['name']} engine frames", kv.get("frames") == str(exp["frames"]),
                  f"probe {kv.get('frames')} vs manifest {exp['frames']}")
            check(f"{fx['name']} independent frames", ind.get("frame_count") == exp["frames"],
                  f"independent parser {ind.get('frame_count')} vs manifest {exp['frames']}")
            if "frame0_size" in exp:
                check(f"{fx['name']} frame0 size", kv.get("frame0_size") == str(exp["frame0_size"]),
                      f"probe {kv.get('frame0_size')} vs manifest {exp['frame0_size']}")
                check(f"{fx['name']} independent frame0 size", ind["frames"][0]["size"] == exp["frame0_size"],
                      f"independent parser {ind['frames'][0]['size']} vs manifest {exp['frame0_size']}")
            if "frame1_size" in exp:
                check(f"{fx['name']} frame1 size", kv.get("frame1_size") == str(exp["frame1_size"]),
                      f"probe {kv.get('frame1_size')} vs manifest {exp['frame1_size']}")
                check(f"{fx['name']} independent frame1 size", ind["frames"][1]["size"] == exp["frame1_size"],
                      f"independent parser {ind['frames'][1]['size']} vs manifest {exp['frame1_size']}")
            if "frame1_sample" in exp:
                check(f"{fx['name']} frame1 sample", kv.get("frame1_sample") == str(exp["frame1_sample"]),
                      f"probe {kv.get('frame1_sample')} vs manifest {exp['frame1_sample']}")
                check(f"{fx['name']} independent frame1 sample",
                      ind["frames"][1]["sample_index"] == exp["frame1_sample"],
                      f"independent parser {ind['frames'][1]['sample_index']} vs manifest {exp['frame1_sample']}")
            if "frameN_sample" in exp:
                check(f"{fx['name']} last frame's sample index", kv.get("frameN_sample") == str(exp["frameN_sample"]),
                      f"probe {kv.get('frameN_sample')} vs manifest {exp['frameN_sample']}")
                check(f"{fx['name']} independent last frame's sample index",
                      ind["frames"][-1]["sample_index"] == exp["frameN_sample"],
                      f"independent parser {ind['frames'][-1]['sample_index']} vs manifest {exp['frameN_sample']}")
            check(f"{fx['name']} engine xing presence",
                  (kv.get("xing_frames", "0") != "0") == bool(exp.get("has_xing")),
                  f"probe xing_frames={kv.get('xing_frames')} vs manifest has_xing={exp.get('has_xing')}")
            if "xing_frames" in exp:
                check(f"{fx['name']} engine xing frames", kv.get("xing_frames") == str(exp["xing_frames"]),
                      f"probe {kv.get('xing_frames')} vs manifest {exp['xing_frames']}")
                check(f"{fx['name']} independent xing frames", ind.get("xing_frames") == exp["xing_frames"],
                      f"independent parser {ind.get('xing_frames')} vs manifest {exp['xing_frames']}")
            if "xing_bytes" in exp:
                check(f"{fx['name']} engine xing bytes", kv.get("xing_bytes") == str(exp["xing_bytes"]),
                      f"probe {kv.get('xing_bytes')} vs manifest {exp['xing_bytes']}")
                check(f"{fx['name']} independent xing bytes", ind.get("xing_bytes") == exp["xing_bytes"],
                      f"independent parser {ind.get('xing_bytes')} vs manifest {exp['xing_bytes']}")
            if "duration_ns" in exp:
                check(f"{fx['name']} engine duration", kv.get("duration_ns") == str(exp["duration_ns"]),
                      f"probe {kv.get('duration_ns')} vs manifest {exp['duration_ns']}")
                check(f"{fx['name']} independent duration", ind.get("duration_ns") == exp["duration_ns"],
                      f"independent parser {ind.get('duration_ns')} vs manifest {exp['duration_ns']}")
            if "duration_ns_at_least" in exp:
                check(f"{fx['name']} engine duration floor",
                      int(kv.get("duration_ns") or 0) >= exp["duration_ns_at_least"],
                      f"probe {kv.get('duration_ns')} vs manifest floor {exp['duration_ns_at_least']}")
            # Without an output path the probe writes nothing and says so;
            # the decode itself is graded just below.
            check(f"{fx['name']} pcm refused", kv.get("pcm_written") == "0" and bool(kv.get("pcm_refused")),
                  f"probe said pcm_written={kv.get('pcm_written')}, pcm_refused={kv.get('pcm_refused')!r}")
            # The decode: every layer decodes to planar float PCM through
            # the WAVE path's contract (Layer III in the low-sampling
            # extension stays refused with its recorded reason). The
            # manifest records ffmpeg's own decode (the
            # sample count and the interleaved s16 md5, from the generator's
            # PyAV run at build time); where the wheel exists, the engine's
            # PCM is converted to s16 and compared sample against sample,
            # with the recorded difference bound covering the two float
            # orderings' last steps.
            if "decode" in exp:
                dec = exp["decode"]
                dec_bytes = None
                with tempfile.TemporaryDirectory(prefix="litebird-demux-dec-") as dec_dir:
                    dec_pcm = str(Path(dec_dir) / "dec_pcm.f32")
                    rc3, kv3 = probe_media(binary, str(root_path), pcm_out=dec_pcm)
                    if Path(dec_pcm).exists():
                        dec_bytes = Path(dec_pcm).read_bytes()
                check(f"{fx['name']} decode layer", kv3.get("decode_layer") == str(dec["layer"]),
                      f"probe {kv3.get('decode_layer')} vs manifest {dec['layer']}")
                wrote = kv3.get("pcm_written") == ("1" if dec["pcm_written"] else "0")
                check(f"{fx['name']} decode written", wrote,
                      f"probe pcm_written={kv3.get('pcm_written')}, "
                      f"reason {kv3.get('pcm_refused', '')!r}")
                if dec.get("reason_contains"):
                    check(f"{fx['name']} decode refusal reason",
                          dec["reason_contains"] in kv3.get("pcm_refused", ""),
                          f"probe {kv3.get('pcm_refused', '')!r} vs manifest "
                          f"{dec['reason_contains']!r}")
                if dec["pcm_written"] and wrote and dec_bytes is not None:
                    import array as _array
                    import hashlib as _hashlib
                    vals = _array.array("f")
                    vals.frombytes(dec_bytes)
                    chans = int(kv3.get("pcm_channels") or 1)
                    frames = len(vals) // chans
                    check(f"{fx['name']} decode frames", str(frames) == str(dec["pcm_frames"]),
                          f"probe {frames} vs manifest {dec['pcm_frames']}")
                    if chans == 2:
                        half = frames
                        interleaved = _array.array("f", [0.0] * 2 * half)
                        interleaved[0::2] = vals[:half]
                        interleaved[1::2] = vals[half:]
                    else:
                        interleaved = vals
                    engine_s16 = b"".join(
                        struct.pack("<h", max(-32768, min(32767, int(round(v * 32768.0)))))
                        for v in interleaved)
                    engine_md5 = _hashlib.md5(engine_s16).hexdigest()
                    if pyav is not None:
                        pd = pyav_decode_pcm(str(root_path))
                        if pd is not None:
                            diff = 0
                            n = min(len(engine_s16), len(pd["bytes"])) // 2
                            a = struct.unpack("<%dh" % n, engine_s16[:2 * n])
                            b = struct.unpack("<%dh" % n, pd["bytes"][:2 * n])
                            diff = max((abs(x - y) for x, y in zip(a, b)), default=0)
                            # pcm_frames counts frames per channel (the engine's
                            # num_frames); ffmpeg's interleaved count spans channels.
                            check(f"{fx['name']} decode frames vs ffmpeg",
                                  pd["samples"] // chans == dec["pcm_frames"],
                                  f"ffmpeg {pd['samples'] // chans} per channel vs manifest {dec['pcm_frames']}")
                            check(f"{fx['name']} decode difference bound",
                                  diff <= dec["max_diff_bound"],
                                  f"engine vs ffmpeg max |s16 diff| {diff}, bound {dec['max_diff_bound']}")
                            if not quiet:
                                print(f"PASS  [demux] {fx['name']} decode md5s "
                                      f"(engine {engine_md5[:8]}, ffmpeg {pd['md5'][:8]}, "
                                      f"difference <= {diff})")

            if pyav is not None and fx.get("pyav_opens") and "pyav_packets" in exp:
                pd = pyav_demux(str(root_path))
                want = exp["pyav_packets"]
                check(f"{fx['name']} pyav packets", pd is not None and pd["packets"] == want,
                      f"ffmpeg demuxed {pd['packets'] if pd else None}, manifest says {want}")
                if pd is not None and "duration_ns_at_least" in exp:
                    # The engine's duration counts every frame it walked;
                    # ffmpeg's is the muxer's estimate, shorter by the
                    # encoder's delay on these files. Both recorded, their
                    # relation checked as the manifest states it.
                    check(f"{fx['name']} engine duration covers ffmpeg's",
                          int(kv.get("duration_ns") or 0) >= pd["duration"] * 1000,
                          f"engine {kv.get('duration_ns')} ns vs ffmpeg's {pd['duration']} us")
            if pyav is not None and not fx.get("pyav_opens") and exp["status"] == "Ok":
                pd = pyav_demux(str(root_path))
                check(f"{fx['name']} pyav packet floor",
                      pd is None or pd["packets"] <= exp["frames"],
                      f"ffmpeg demuxed {pd['packets'] if pd else None}, the file holds {exp['frames']} frames")

        elif exp["container"] == "mpegts":
            ind = parse_ts_independently(data)
            check(f"{fx['name']} independent status", ind.get("status") == exp["status"],
                  f"independent parser said {ind.get('status')}: {ind.get('error', '')}")
            check(f"{fx['name']} engine packets", kv.get("packets") == str(exp["packets"]),
                  f"probe {kv.get('packets')} vs manifest {exp['packets']}")
            if exp["status"] != "Ok":
                reason = kv.get("reason", "")
                check(f"{fx['name']} reason", exp.get("reason_contains", "") in reason,
                      f"probe said {reason!r}, manifest wants {exp.get('reason_contains')!r}")
                if exp["status"] == "Unsupported" and ind.get("status") == "Ok":
                    # The engine refuses with its reason where the independent
                    # walk would go on: the refusal is the engine's recorded
                    # rule (a scrambled packet, a PSI section that spans
                    # packets), not a disagreement about the packets before it.
                    pass
                continue
            check(f"{fx['name']} independent packets", ind.get("packets") == exp["packets"],
                  f"independent parser {ind.get('packets')} vs manifest {exp['packets']}")
            check(f"{fx['name']} engine programmes", kv.get("programmes") == str(exp["programmes"]),
                  f"probe {kv.get('programmes')} vs manifest {exp['programmes']}")
            check(f"{fx['name']} independent programmes",
                  len(ind.get("programmes", [])) == exp["programmes"],
                  f"independent parser saw {len(ind.get('programmes', []))}")
            prog = ind["programmes"][0]
            check(f"{fx['name']} engine programme number",
                  kv.get("program0_number") == str(exp["program0_number"]),
                  f"probe {kv.get('program0_number')} vs manifest {exp['program0_number']}")
            check(f"{fx['name']} engine pmt pid", kv.get("program0_pmt_pid") == str(exp["program0_pmt_pid"]),
                  f"probe {kv.get('program0_pmt_pid')} vs manifest {exp['program0_pmt_pid']}")
            check(f"{fx['name']} independent pmt pid", prog["pmt_pid"] == exp["program0_pmt_pid"],
                  f"independent parser {prog['pmt_pid']} vs manifest {exp['program0_pmt_pid']}")
            check(f"{fx['name']} engine pcr pid", kv.get("program0_pcr_pid") == str(exp["program0_pcr_pid"]),
                  f"probe {kv.get('program0_pcr_pid')} vs manifest {exp['program0_pcr_pid']}")
            check(f"{fx['name']} independent pcr pid", prog["pcr_pid"] == exp["program0_pcr_pid"],
                  f"independent parser {prog['pcr_pid']} vs manifest {exp['program0_pcr_pid']}")
            check(f"{fx['name']} engine tracks", kv.get("program0_tracks") == str(exp["program0_tracks"]),
                  f"probe {kv.get('program0_tracks')} vs manifest {exp['program0_tracks']}")
            check(f"{fx['name']} independent tracks", len(prog["tracks"]) == exp["program0_tracks"],
                  f"independent parser saw {len(prog['tracks'])}")
            trk = prog["tracks"][0]
            check(f"{fx['name']} engine track pid", kv.get("track0_pid") == str(exp["track0_pid"]),
                  f"probe {kv.get('track0_pid')} vs manifest {exp['track0_pid']}")
            check(f"{fx['name']} independent track pid", trk["pid"] == exp["track0_pid"],
                  f"independent parser {trk['pid']} vs manifest {exp['track0_pid']}")
            check(f"{fx['name']} engine stream type",
                  kv.get("track0_stream_type") == str(exp["track0_stream_type"]),
                  f"probe {kv.get('track0_stream_type')} vs manifest {exp['track0_stream_type']}")
            check(f"{fx['name']} independent stream type",
                  trk["stream_type"] == exp["track0_stream_type"],
                  f"independent parser {trk['stream_type']} vs manifest {exp['track0_stream_type']}")
            check(f"{fx['name']} engine codec", kv.get("track0_codec") == exp["track0_codec"],
                  f"probe {kv.get('track0_codec')!r} vs manifest {exp['track0_codec']!r}")
            check(f"{fx['name']} engine samples", kv.get("track0_samples") == str(exp["track0_samples"]),
                  f"probe {kv.get('track0_samples')} vs manifest {exp['track0_samples']}")
            check(f"{fx['name']} independent samples", len(trk["samples"]) == exp["track0_samples"],
                  f"independent parser counted {len(trk['samples'])}")
            if "sample0_offset" in exp:
                check(f"{fx['name']} engine sample0 offset",
                      kv.get("track0_sample0_offset") == str(exp["sample0_offset"]),
                      f"probe {kv.get('track0_sample0_offset')} vs manifest {exp['sample0_offset']}")
                check(f"{fx['name']} engine sample0 pes size",
                      kv.get("track0_sample0_pes_size") == str(exp["sample0_pes_size"]),
                      f"probe {kv.get('track0_sample0_pes_size')} vs manifest {exp['sample0_pes_size']}")
                check(f"{fx['name']} independent sample0 pes size",
                      trk["samples"][0]["pes_size"] == exp["sample0_pes_size"],
                      f"independent parser {trk['samples'][0]['pes_size']} vs manifest {exp['sample0_pes_size']}")
                check(f"{fx['name']} engine sample0 payload size",
                      kv.get("track0_sample0_payload_size") == str(exp["sample0_payload_size"]),
                      f"probe {kv.get('track0_sample0_payload_size')} vs manifest {exp['sample0_payload_size']}")
                check(f"{fx['name']} independent sample0 payload size",
                      trk["samples"][0]["payload_size"] == exp["sample0_payload_size"],
                      f"independent parser {trk['samples'][0]['payload_size']} vs manifest {exp['sample0_payload_size']}")
            if "sample0_unbounded" in exp:
                check(f"{fx['name']} engine sample0 unbounded",
                      kv.get("track0_sample0_unbounded") == str(exp["sample0_unbounded"]),
                      f"probe {kv.get('track0_sample0_unbounded')} vs manifest {exp['sample0_unbounded']}")
                check(f"{fx['name']} independent sample0 unbounded",
                      (1 if trk["samples"][0].get("unbounded") else 0) == exp["sample0_unbounded"],
                      f"independent parser {trk['samples'][0].get('unbounded')} vs manifest {exp['sample0_unbounded']}")
            if "sample0_pts" in exp:
                check(f"{fx['name']} engine sample0 has pts",
                      kv.get("track0_sample0_has_pts") == str(exp["sample0_has_pts"]),
                      f"probe {kv.get('track0_sample0_has_pts')} vs manifest {exp['sample0_has_pts']}")
                check(f"{fx['name']} engine sample0 pts",
                      kv.get("track0_sample0_pts") == str(exp["sample0_pts"]),
                      f"probe {kv.get('track0_sample0_pts')} vs manifest {exp['sample0_pts']}")
                check(f"{fx['name']} independent sample0 pts",
                      trk["samples"][0].get("pts") == exp["sample0_pts"],
                      f"independent parser {trk['samples'][0].get('pts')} vs manifest {exp['sample0_pts']}")
                check(f"{fx['name']} engine sampleN pts",
                      kv.get("track0_sampleN_pts_value") == str(exp["sampleN_pts_value"]),
                      f"probe {kv.get('track0_sampleN_pts_value')} vs manifest {exp['sampleN_pts_value']}")
                check(f"{fx['name']} independent sampleN pts",
                      trk["samples"][-1].get("pts") == exp["sampleN_pts_value"],
                      f"independent parser {trk['samples'][-1].get('pts')} vs manifest {exp['sampleN_pts_value']}")
            if "decode" in exp:
                dec = exp["decode"]
                check(f"{fx['name']} decode written",
                      kv.get("pcm_written") == ("1" if dec["pcm_written"] else "0"),
                      f"probe pcm_written={kv.get('pcm_written')}, reason {kv.get('pcm_refused', '')!r}")
                check(f"{fx['name']} decode refusal reason",
                      dec["reason_contains"] in kv.get("pcm_refused", ""),
                      f"probe {kv.get('pcm_refused', '')!r} vs manifest {dec['reason_contains']!r}")
            if pyav is not None and fx.get("pyav_opens"):
                pd = pyav_demux(str(root_path))
                want = exp.get("pyav_packets", exp["track0_samples"])
                check(f"{fx['name']} pyav packets", pd is not None and pd["packets"] == want,
                      f"ffmpeg demuxed {pd['packets'] if pd else None}, manifest says {want}")

        elif exp["container"] == "mpegps":
            ind = parse_ps_independently(data)
            check(f"{fx['name']} independent status", ind.get("status") == exp["status"],
                  f"independent parser said {ind.get('status')}: {ind.get('error', '')}")
            if exp["status"] != "Ok":
                reason = kv.get("reason", "")
                check(f"{fx['name']} reason", exp.get("reason_contains", "") in reason,
                      f"probe said {reason!r}, manifest wants {exp.get('reason_contains')!r}")
                continue
            for field in ("packs", "packs_mpeg1", "packs_mpeg2", "mux_rate", "first_scr",
                          "last_scr", "system_headers", "rate_bound", "audio_bound",
                          "video_bound", "padding_bytes"):
                if field in exp:
                    check(f"{fx['name']} engine {field}", kv.get(field) == str(exp[field]),
                          f"probe {kv.get(field)} vs manifest {exp[field]}")
                    check(f"{fx['name']} independent {field}", ind.get(field) == exp[field],
                          f"independent parser {ind.get(field)} vs manifest {exp[field]}")
            if "has_psm" in exp:
                check(f"{fx['name']} engine has psm", kv.get("has_psm") == str(exp["has_psm"]),
                      f"probe {kv.get('has_psm')} vs manifest {exp['has_psm']}")
                check(f"{fx['name']} independent has psm",
                      (1 if ind.get("has_psm") else 0) == exp["has_psm"],
                      f"independent parser {ind.get('has_psm')} vs manifest {exp['has_psm']}")
            if "psm_version" in exp:
                check(f"{fx['name']} engine psm version", kv.get("psm_version") == str(exp["psm_version"]),
                      f"probe {kv.get('psm_version')} vs manifest {exp['psm_version']}")
                check(f"{fx['name']} independent psm version", ind.get("psm_version") == exp["psm_version"],
                      f"independent parser {ind.get('psm_version')} vs manifest {exp['psm_version']}")
            check(f"{fx['name']} engine tracks", kv.get("tracks") == str(exp["tracks"]),
                  f"probe {kv.get('tracks')} vs manifest {exp['tracks']}")
            check(f"{fx['name']} independent tracks", len(ind.get("tracks", [])) == exp["tracks"],
                  f"independent parser saw {len(ind.get('tracks', []))}")
            trk = ind["tracks"][0]
            check(f"{fx['name']} engine track stream id",
                  kv.get("track0_stream_id") == str(exp["track0_stream_id"]),
                  f"probe {kv.get('track0_stream_id')} vs manifest {exp['track0_stream_id']}")
            check(f"{fx['name']} independent track stream id", trk["stream_id"] == exp["track0_stream_id"],
                  f"independent parser {trk['stream_id']} vs manifest {exp['track0_stream_id']}")
            check(f"{fx['name']} engine track kind", kv.get("track0_kind") == exp["track0_kind"],
                  f"probe {kv.get('track0_kind')!r} vs manifest {exp['track0_kind']!r}")
            check(f"{fx['name']} independent track kind", trk["kind"] == exp["track0_kind"],
                  f"independent parser {trk['kind']!r} vs manifest {exp['track0_kind']!r}")
            check(f"{fx['name']} engine codec", kv.get("track0_codec") == exp["track0_codec"],
                  f"probe {kv.get('track0_codec')!r} vs manifest {exp['track0_codec']!r}")
            check(f"{fx['name']} engine samples", kv.get("track0_samples") == str(exp["track0_samples"]),
                  f"probe {kv.get('track0_samples')} vs manifest {exp['track0_samples']}")
            check(f"{fx['name']} independent samples", len(trk["samples"]) == exp["track0_samples"],
                  f"independent parser counted {len(trk['samples'])}")
            if "track0_buffer_bound" in exp:
                check(f"{fx['name']} engine buffer bound",
                      kv.get("track0_buffer_bound") == str(exp["track0_buffer_bound"]),
                      f"probe {kv.get('track0_buffer_bound')} vs manifest {exp['track0_buffer_bound']}")
                check(f"{fx['name']} independent buffer bound",
                      (trk.get("buffer") is not None) == bool(exp["track0_buffer_bound"]),
                      f"independent parser buffer {trk.get('buffer')} vs manifest {exp['track0_buffer_bound']}")
                if exp["track0_buffer_bound"] == 1 and "track0_buffer_scale" in exp:
                    check(f"{fx['name']} engine buffer scale",
                          kv.get("track0_buffer_scale") == str(exp["track0_buffer_scale"]),
                          f"probe {kv.get('track0_buffer_scale')} vs manifest {exp['track0_buffer_scale']}")
                    check(f"{fx['name']} independent buffer scale",
                          trk["buffer"][0] == exp["track0_buffer_scale"],
                          f"independent parser {trk['buffer'][0]} vs manifest {exp['track0_buffer_scale']}")
                    check(f"{fx['name']} engine buffer size",
                          kv.get("track0_buffer_size") == str(exp["track0_buffer_size"]),
                          f"probe {kv.get('track0_buffer_size')} vs manifest {exp['track0_buffer_size']}")
                    check(f"{fx['name']} independent buffer size",
                          trk["buffer"][1] == exp["track0_buffer_size"],
                          f"independent parser {trk['buffer'][1]} vs manifest {exp['track0_buffer_size']}")
            if "sample0_offset" in exp:
                check(f"{fx['name']} engine sample0 offset",
                      kv.get("track0_sample0_offset") == str(exp["sample0_offset"]),
                      f"probe {kv.get('track0_sample0_offset')} vs manifest {exp['sample0_offset']}")
                check(f"{fx['name']} independent sample0 offset",
                      trk["samples"][0]["offset"] == exp["sample0_offset"],
                      f"independent parser {trk['samples'][0]['offset']} vs manifest {exp['sample0_offset']}")
                check(f"{fx['name']} engine sample0 pes size",
                      kv.get("track0_sample0_pes_size") == str(exp["sample0_pes_size"]),
                      f"probe {kv.get('track0_sample0_pes_size')} vs manifest {exp['sample0_pes_size']}")
                check(f"{fx['name']} independent sample0 pes size",
                      trk["samples"][0]["pes_size"] == exp["sample0_pes_size"],
                      f"independent parser {trk['samples'][0]['pes_size']} vs manifest {exp['sample0_pes_size']}")
                check(f"{fx['name']} engine sample0 payload size",
                      kv.get("track0_sample0_payload_size") == str(exp["sample0_payload_size"]),
                      f"probe {kv.get('track0_sample0_payload_size')} vs manifest {exp['sample0_payload_size']}")
                check(f"{fx['name']} independent sample0 payload size",
                      trk["samples"][0]["payload_size"] == exp["sample0_payload_size"],
                      f"independent parser {trk['samples'][0]['payload_size']} vs manifest {exp['sample0_payload_size']}")
            if "sample0_has_pts" in exp:
                check(f"{fx['name']} engine sample0 has pts",
                      kv.get("track0_sample0_has_pts") == str(exp["sample0_has_pts"]),
                      f"probe {kv.get('track0_sample0_has_pts')} vs manifest {exp['sample0_has_pts']}")
                check(f"{fx['name']} independent sample0 has pts",
                      ("pts" in trk["samples"][0]) == bool(exp["sample0_has_pts"]),
                      f"independent parser sample {trk['samples'][0]} vs manifest {exp['sample0_has_pts']}")
            if "sample0_pts" in exp:
                check(f"{fx['name']} engine sample0 pts",
                      kv.get("track0_sample0_pts") == str(exp["sample0_pts"]),
                      f"probe {kv.get('track0_sample0_pts')} vs manifest {exp['sample0_pts']}")
                check(f"{fx['name']} independent sample0 pts",
                      trk["samples"][0].get("pts") == exp["sample0_pts"],
                      f"independent parser {trk['samples'][0].get('pts')} vs manifest {exp['sample0_pts']}")
            if "sample0_has_dts" in exp:
                check(f"{fx['name']} engine sample0 has dts",
                      kv.get("track0_sample0_has_dts") == str(exp["sample0_has_dts"]),
                      f"probe {kv.get('track0_sample0_has_dts')} vs manifest {exp['sample0_has_dts']}")
                check(f"{fx['name']} independent sample0 has dts",
                      ("dts" in trk["samples"][0]) == bool(exp["sample0_has_dts"]),
                      f"independent parser sample {trk['samples'][0]} vs manifest {exp['sample0_has_dts']}")
            if "sample0_dts" in exp:
                check(f"{fx['name']} engine sample0 dts",
                      kv.get("track0_sample0_dts") == str(exp["sample0_dts"]),
                      f"probe {kv.get('track0_sample0_dts')} vs manifest {exp['sample0_dts']}")
                check(f"{fx['name']} independent sample0 dts",
                      trk["samples"][0].get("dts") == exp["sample0_dts"],
                      f"independent parser {trk['samples'][0].get('dts')} vs manifest {exp['sample0_dts']}")
            if "sampleN_pts" in exp:
                check(f"{fx['name']} engine sampleN has pts",
                      kv.get("track0_sampleN_pts") == str(exp["sampleN_pts"]),
                      f"probe {kv.get('track0_sampleN_pts')} vs manifest {exp['sampleN_pts']}")
            if "sampleN_pts_value" in exp:
                check(f"{fx['name']} engine sampleN pts",
                      kv.get("track0_sampleN_pts_value") == str(exp["sampleN_pts_value"]),
                      f"probe {kv.get('track0_sampleN_pts_value')} vs manifest {exp['sampleN_pts_value']}")
                check(f"{fx['name']} independent sampleN pts",
                      trk["samples"][-1].get("pts") == exp["sampleN_pts_value"],
                      f"independent parser {trk['samples'][-1].get('pts')} vs manifest {exp['sampleN_pts_value']}")
            if "decode" in exp:
                dec = exp["decode"]
                check(f"{fx['name']} decode written",
                      kv.get("pcm_written") == ("1" if dec["pcm_written"] else "0"),
                      f"probe pcm_written={kv.get('pcm_written')}, reason {kv.get('pcm_refused', '')!r}")
                check(f"{fx['name']} decode refusal reason",
                      dec["reason_contains"] in kv.get("pcm_refused", ""),
                      f"probe {kv.get('pcm_refused', '')!r} vs manifest {dec['reason_contains']!r}")
            if pyav is not None and fx.get("pyav_opens"):
                pd = pyav_demux(str(root_path))
                want = exp.get("pyav_packets", exp["track0_samples"])
                check(f"{fx['name']} pyav packets", pd is not None and pd["packets"] == want,
                      f"ffmpeg demuxed {pd['packets'] if pd else None}, manifest says {want}")

    # The fuzz half: deterministic byte flips must never crash the parsers.
    import random
    rng = random.Random(1464)
    ok_fixtures = [f for f in demux["fixtures"] if f["expect"]["status"] == "Ok"]
    if ok_fixtures:
        crashes = 0
        flips = 200
        with tempfile.TemporaryDirectory(prefix="litebird-demux-fuzz-") as fuzz_dir:
            fuzz_dir = Path(fuzz_dir)
            for i in range(flips):
                fx = ok_fixtures[i % len(ok_fixtures)]
                data = bytearray((ROOT / fx["path"]).read_bytes())
                for _ in range(1 + i % 3):
                    data[rng.randrange(len(data))] ^= 1 << rng.randrange(8)
                p = fuzz_dir / f"m{i}.bin"
                p.write_bytes(bytes(data))
                kind = fx["kind"]
                res = subprocess.run(
                    [str(binary.parent / "media_check"), "--fuzz-batch", kind, str(p)],
                    capture_output=True, timeout=30,
                )
                if res.returncode not in (0, 1):
                    crashes += 1
        check("fuzz crash-free", crashes == 0, f"{crashes} of {flips} mutations crashed")
    return passed, failed


def run_corpus(binary: Path, corpus_path: Path, strict: bool = False, quiet: bool = False) -> int:
    if not run_self_tests():
        return 1

    corpus = json.loads(corpus_path.read_text(encoding="utf-8"))
    # The MP3 demux fixtures live in their own manifest, written by the
    # same generator's --only mp3 run; the engine's demux half grades
    # every family from this one pass.
    mp3_manifest = ROOT / "tests" / "conformance" / "media_demux_mp3.json"
    if mp3_manifest.exists():
        corpus.setdefault("demux_fixtures", {"fixtures": []})["fixtures"].extend(
            json.loads(mp3_manifest.read_text(encoding="utf-8"))["fixtures"])
    ts_manifest = ROOT / "tests" / "conformance" / "media_demux_ts.json"
    if ts_manifest.exists():
        corpus.setdefault("demux_fixtures", {"fixtures": []})["fixtures"].extend(
            json.loads(ts_manifest.read_text(encoding="utf-8"))["fixtures"])
    ps_manifest = ROOT / "tests" / "conformance" / "media_demux_ps.json"
    if ps_manifest.exists():
        corpus.setdefault("demux_fixtures", {"fixtures": []})["fixtures"].extend(
            json.loads(ps_manifest.read_text(encoding="utf-8"))["fixtures"])
    cases = corpus["cases"]
    wav_uri = make_pcm_wav_data_uri()
    script_src = build_probe_script(cases, wav_uri)
    html_src = "<!doctype html><html><head><meta charset=\"utf-8\"></head><body></body></html>\n"

    with tempfile.TemporaryDirectory(prefix="litebird-mwc-") as tmp:
        page = Path(tmp) / "probe.html"
        script = Path(tmp) / "probe.js"
        page.write_text(html_src, encoding="utf-8")
        script.write_text(script_src, encoding="utf-8")
        proc = subprocess.run(
            [str(binary), "--run-script", str(script), str(page)],
            cwd=ROOT,
            capture_output=True,
            text=True,
            timeout=60,
        )

    if proc.returncode != 0:
        print(f"FAIL binary exited {proc.returncode}:\n{proc.stderr}", file=sys.stderr)
        return 1

    observed = parse_probe_output(proc.stdout)
    rows, counts = grade_cases(cases, observed, strict=strict)

    domain_stats: dict[str, dict[str, int]] = {}
    for row in rows:
        d = domain_stats.setdefault(row["domain"], {"pass": 0, "known": 0, "fixed": 0, "fail": 0})
        d[row["verdict"].lower()] += 1
        if not quiet or row["verdict"] in ("FAIL", "FIXED"):
            if row["verdict"] == "PASS":
                print(f"PASS  [{row['domain']}] {row['name']}")
            elif row["verdict"] == "KNOWN":
                print(
                    f"KNOWN [{row['domain']}] {row['name']}: {row['known_failure']} "
                    f"(expected {row['expected']}, got {row['actual']})"
                )
            elif row["verdict"] == "FIXED":
                print(
                    f"FIXED [{row['domain']}] {row['name']}: now matches {row['expected']}; "
                    f"remove known_failure from {corpus_path.relative_to(ROOT)}"
                )
            else:
                print(
                    f"FAIL  [{row['domain']}] {row['name']}: "
                    f"expected {row['expected']}, got {row['actual']}"
                )

    parts = ", ".join(
        f"{dom}={st['pass']}/{sum(st.values())} pass ({st['known']} known)"
        for dom, st in domain_stats.items()
    )
    if parts:
        print(f"domains: [{parts}]")
    demux_passed, demux_failed = verify_demux(binary, corpus, quiet=quiet)
    total = len(cases)
    print(
        f"media/webgl/codecs conformance: {counts['pass']}/{total} pass, "
        f"{counts['known']} known, {counts['fixed']} fixed, {counts['fail']} fail, "
        f"demux {demux_passed}/{demux_passed + demux_failed}"
    )
    return 1 if (counts["fail"] > 0 or counts["fixed"] > 0 or demux_failed > 0) else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=DEFAULT_BINARY)
    parser.add_argument("--corpus", type=Path, default=DEFAULT_CORPUS)
    parser.add_argument("--self-test", action="store_true", help="Run built-in negative controls only")
    parser.add_argument("--strict", action="store_true", help="Fail on known_failure entries too")
    parser.add_argument("--quiet", action="store_true", help="Only print failures, fixes, and summary")
    args = parser.parse_args()

    if args.self_test:
        return 0 if run_self_tests() else 1

    binary = args.binary if args.binary.is_absolute() else (ROOT / args.binary)
    corpus = args.corpus if args.corpus.is_absolute() else (ROOT / args.corpus)
    if not binary.exists():
        print(f"FAIL binary not found: {binary}", file=sys.stderr)
        return 1
    return run_corpus(binary, corpus, strict=args.strict, quiet=args.quiet)


if __name__ == "__main__":
    raise SystemExit(main())
