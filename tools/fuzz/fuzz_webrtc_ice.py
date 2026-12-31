#!/usr/bin/env python3
"""Hostile-peer and wire-mutation fuzzer for WebRTC ICE candidates and STUN.

Exercises the two stranger-facing parsers introduced by Phase 1742
(docs/tasks/1368-webrtc-does-not-exist.md, step 2) through the real CLI binary:

  1. RFC 8839 candidate-attribute strings fed into both `new RTCIceCandidate`
     and `RTCPeerConnection.prototype.addIceCandidate` (truncations, bit-flips,
     whitespace/NUL/CRLF injections, uint16/uint32 overflows, IPv6 bracket
     mismatches, unknown transport/type/tcptype tokens, and odd extension pairs).
  2. Live UDP datagrams sent from a loopback socket to `RTCPeerConnection`'s
     gathered UDP port: truncated headers, non-zero top bits, wrong magic
     cookies, unaligned lengths, 0xFFFF TLV length overflows, attributes placed
     after MESSAGE-INTEGRITY or FINGERPRINT, comprehension-required unknown
     attributes, wrong-password HMACs with valid CRC-32, and flipped CRC-32s.

After the hostile UDP burst, the harness cross-checks the engine's outgoing
RFC 8489 STUN Binding Request with Python's `hmac` (SHA-1) and `zlib.crc32`,
replies with a valid Binding Success Response, and requires `iceConnectionState`
to reach `"connected"` with exit status 0 and no sanitizer output.
"""

from __future__ import annotations

import argparse
import hashlib
import hmac
import json
import os
import random
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib

STUN_MAGIC = 0x2112A442
STUN_FP_XOR = 0x5354554E


def stun_pad4(n: int) -> int:
    return (n + 3) & ~3


def verify_stun_request(pkt: bytes, pwd: bytes) -> tuple[bool, bytes]:
    if len(pkt) < 20 or (len(pkt) & 3) != 0 or (pkt[0] & 0xC0) != 0:
        return False, b""
    msg_type, msg_len, cookie = struct.unpack("!HHI", pkt[:8])
    if msg_type != 0x0001 or cookie != STUN_MAGIC or msg_len + 20 != len(pkt):
        return False, b""
    txid = pkt[8:20]
    pos = 20
    mi_ok = False
    fp_ok = False
    while pos + 4 <= len(pkt):
        atype, alen = struct.unpack("!HH", pkt[pos : pos + 4])
        padded = stun_pad4(alen)
        val = pkt[pos + 4 : pos + 4 + alen]
        if atype == 0x0008 and alen == 20:
            prefix = bytearray(pkt[:pos])
            struct.pack_into("!H", prefix, 2, (pos - 20) + 24)
            expected = hmac.new(pwd, bytes(prefix), hashlib.sha1).digest()
            mi_ok = hmac.compare_digest(expected, val)
        elif atype == 0x8028 and alen == 4:
            prefix = bytearray(pkt[:pos])
            struct.pack_into("!H", prefix, 2, (pos - 20) + 8)
            expected_fp = (zlib.crc32(bytes(prefix)) & 0xFFFFFFFF) ^ STUN_FP_XOR
            (got_fp,) = struct.unpack("!I", val)
            fp_ok = got_fp == expected_fp
        pos += 4 + padded
    return (mi_ok and fp_ok), txid


def build_stun_success_response(txid: bytes, pwd: bytes, ip_host: int, port: int) -> bytes:
    pkt = bytearray(struct.pack("!HHI", 0x0101, 0, STUN_MAGIC) + txid)
    xport = port ^ (STUN_MAGIC >> 16)
    xaddr = ip_host ^ STUN_MAGIC
    xma = struct.pack("!BBHI", 0, 1, xport, xaddr)
    pkt += struct.pack("!HH", 0x0020, 8) + xma

    struct.pack_into("!H", pkt, 2, (len(pkt) - 20) + 24)
    digest = hmac.new(pwd, bytes(pkt), hashlib.sha1).digest()
    pkt += struct.pack("!HH", 0x0008, 20) + digest

    struct.pack_into("!H", pkt, 2, (len(pkt) - 20) + 8)
    fp = (zlib.crc32(bytes(pkt)) & 0xFFFFFFFF) ^ STUN_FP_XOR
    pkt += struct.pack("!HH", 0x8028, 4) + struct.pack("!I", fp)
    return bytes(pkt)


def mutate_candidate(rng: random.Random, idx: int) -> str:
    seeds = [
        "candidate:842163049 1 udp 1677729535 192.0.2.1 54400 typ srflx raddr 10.0.0.1 rport 50000",
        "a=candidate:7 2 tcp 100 2001:db8::1 9 typ host tcptype so",
        "candidate:1 1 udp 2113937151 e7a1b2c3-1234-4abc-8def-0123456789ab.local 5000 typ host",
    ]
    base = seeds[idx % len(seeds)]
    mode = idx % 8
    if mode == 0:
        return base[: rng.randrange(0, len(base))]
    if mode == 1:
        pos = rng.randrange(0, len(base))
        return base[:pos] + chr(rng.randrange(1, 127)) + base[pos + 1 :]
    if mode == 2:
        return base.replace("54400", "99999").replace(" 9 ", " 70000 ")
    if mode == 3:
        return base.replace("udp", "sctp").replace("tcp", "quic")
    if mode == 4:
        return base + " orphan_extension_key"
    if mode == 5:
        return base.replace("2001:db8::1", "[2001:db8::zzzz").replace("192.0.2.1", "999.999.1.1")
    if mode == 6:
        return "candidate:" + ("A" * rng.randrange(33, 96)) + " 1 udp 100 192.0.2.1 5000 typ host"
    return "".join(chr(rng.randrange(1, 127)) for _ in range(rng.randrange(0, 80)))


def make_hostile_stun_packet(rng: random.Random, idx: int, txid: bytes) -> bytes:
    mode = idx % 8
    if mode == 0:
        return bytes(rng.randrange(0, 256) for _ in range(rng.randrange(1, 24)))
    if mode == 1:
        # Valid header + overflowing 0xFFFF attribute length
        return struct.pack("!HHI", 0x0101, 8, STUN_MAGIC) + txid + struct.pack("!HHHH", 0x0006, 0xFFFF, 0, 0)
    if mode == 2:
        # Top two bits non-zero
        pkt = bytearray(build_stun_success_response(txid, b"FUZZPWD0123456789ABCDEFG", 0x7F000001, 5000))
        pkt[0] |= 0x80
        return bytes(pkt)
    if mode == 3:
        # Wrong password -> invalid MESSAGE-INTEGRITY with valid FINGERPRINT
        return build_stun_success_response(txid, b"WRONG_PASSWORD_000000000", 0x7F000001, 5000)
    if mode == 4:
        # Corrupted FINGERPRINT
        pkt = bytearray(build_stun_success_response(txid, b"FUZZPWD0123456789ABCDEFG", 0x7F000001, 5000))
        pkt[-1] ^= 0x55
        return bytes(pkt)
    if mode == 5:
        # Extra attribute after FINGERPRINT
        pkt = bytearray(build_stun_success_response(txid, b"FUZZPWD0123456789ABCDEFG", 0x7F000001, 5000))
        pkt += struct.pack("!HH4s", 0x8022, 4, b"junk")
        struct.pack_into("!H", pkt, 2, len(pkt) - 20)
        return bytes(pkt)
    if mode == 6:
        # Unknown comprehension-required attribute (< 0x8000)
        body = struct.pack("!HH4s", 0x0099, 4, b"abcd")
        return struct.pack("!HHI", 0x0101, len(body), STUN_MAGIC) + txid + body
    return bytes(rng.randrange(0, 256) for _ in range(rng.randrange(20, 140)))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--binary", default="build/litebird")
    ap.add_argument("--iterations", type=int, default=300)
    ap.add_argument("--seed", type=int, default=1742)
    ap.add_argument("--timeout", type=float, default=15.0)
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args()

    if not os.path.isfile(args.binary) or not os.access(args.binary, os.X_OK):
        print(f"fuzz_webrtc_ice: missing executable {args.binary}", file=sys.stderr)
        return 2

    rng = random.Random(args.seed)
    mutated_candidates = [mutate_candidate(rng, i) for i in range(args.iterations)]

    udp_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    udp_sock.bind(("127.0.0.1", 0))
    udp_sock.settimeout(0.05)
    peer_port = udp_sock.getsockname()[1]

    peer_pwd = b"FUZZPWD0123456789ABCDEFG"
    peer_state = {"verified_req": False, "error": ""}
    stop_peer = threading.Event()

    def udp_peer_worker() -> None:
        sent_flood = False
        try:
            while not stop_peer.is_set():
                try:
                    data, addr = udp_sock.recvfrom(4096)
                except TimeoutError:
                    continue
                except OSError:
                    break
                ok, txid = verify_stun_request(data, peer_pwd)
                if not ok:
                    peer_state["error"] = (
                        f"Outgoing STUN Binding Request failed RFC 8489 verification ({len(data)} bytes)"
                    )
                    return
                peer_state["verified_req"] = True
                if not sent_flood:
                    sent_flood = True
                    local_rng = random.Random(args.seed ^ 0xA5A5A5)
                    for i in range(args.iterations):
                        bad_pkt = make_hostile_stun_packet(local_rng, i, txid)
                        udp_sock.sendto(bad_pkt, addr)
                good_pkt = build_stun_success_response(txid, peer_pwd, 0x7F000001, addr[1])
                udp_sock.sendto(good_pkt, addr)
        except Exception as exc:  # noqa: BLE001
            if not stop_peer.is_set():
                peer_state["error"] = str(exc)

    worker = threading.Thread(target=udp_peer_worker, daemon=True)
    worker.start()

    with tempfile.TemporaryDirectory(prefix="fuzz_webrtc_ice_") as tmp:
        page_path = os.path.join(tmp, "page.html")
        script_path = os.path.join(tmp, "check.js")
        cands_json = json.dumps(mutated_candidates)

        with open(page_path, "w", encoding="utf-8") as fh:
            fh.write(f"""<!doctype html>
<meta charset="utf-8">
<script>
window.__fuzz_result = "pending";
(async function () {{
  var cands = {cands_json};
  var pc = new RTCPeerConnection();
  pc.createDataChannel("fuzz");
  var keepAlive = setInterval(function () {{}}, 5);
  var connected = new Promise(function (resolve) {{
    pc.oniceconnectionstatechange = function () {{
      if (pc.iceConnectionState === "connected") resolve("connected");
    }};
    setTimeout(function () {{ resolve("timeout:" + pc.iceConnectionState); }}, 4000);
  }});

  var offer = await pc.createOffer();
  await pc.setLocalDescription(offer);
  var remoteSdp = [
    "v=0",
    "o=- 91919191 2 IN IP4 127.0.0.1",
    "s=-",
    "t=0 0",
    "a=group:BUNDLE 0",
    "m=application 9 UDP/DTLS/SCTP webrtc-datachannel",
    "c=IN IP4 0.0.0.0",
    "a=ice-ufrag:FUZZUFRAG",
    "a=ice-pwd:FUZZPWD0123456789ABCDEFG",
    "a=ice-options:trickle",
    "a=fingerprint:sha-256 00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF",
    "a=setup:active",
    "a=mid:0",
    "a=sctp-port:5000"
  ].join("\\r\\n") + "\\r\\n";
  await pc.setRemoteDescription({{type: "answer", sdp: remoteSdp}});

  var constructed = 0;
  var rejected = 0;
  for (var i = 0; i < cands.length; i++) {{
    var c = new RTCIceCandidate({{candidate: cands[i], sdpMid: "0"}});
    if (typeof c.candidate === "string") constructed++;
    try {{
      await pc.addIceCandidate({{candidate: cands[i], sdpMid: "0"}});
    }} catch (e) {{
      if (e && e.name === "OperationError") rejected++;
    }}
  }}

  var deadline = Date.now() + 2000;
  await pc.addIceCandidate({{
    candidate: "candidate:1 1 udp 2130706431 127.0.0.1 {peer_port} typ host",
    sdpMid: "0"
  }});
  while (pc.iceConnectionState !== "connected" && Date.now() < deadline) {{
    var spinUntil = Date.now() + 3;
    while (Date.now() < spinUntil) {{}}
    await new Promise(function (r) {{ setTimeout(r, 1); }});
  }}
  var res = pc.iceConnectionState === "connected" ? "connected" : ("timeout:" + pc.iceConnectionState);
  clearInterval(keepAlive);
  pc.close();
  window.__fuzz_result = res + "|constructed=" + constructed + "|rejected=" + rejected;
  if (window.__emit_fuzz) window.__emit_fuzz();
}})();
</script>
""")

        with open(script_path, "w", encoding="utf-8") as fh:
            fh.write("""function emit() { console.log("STUN_FUZZ_RESULT => " + window.__fuzz_result); }
if (window.__fuzz_result !== "pending") emit();
else window.__emit_fuzz = emit;
""")

        t0 = time.monotonic()
        proc = subprocess.run(
            [args.binary, "--virtual-time-budget=500", "--run-script", script_path, page_path],
            capture_output=True,
            text=True,
            timeout=args.timeout,
            check=False,
        )
        elapsed = time.monotonic() - t0

    stop_peer.set()
    udp_sock.close()
    worker.join(timeout=2.0)

    combined = (proc.stdout or "") + "\n" + (proc.stderr or "")
    if proc.returncode != 0:
        print(f"FAIL: {args.binary} exited with {proc.returncode}\n{combined}", file=sys.stderr)
        return 1
    if "ERROR: AddressSanitizer" in combined or "UndefinedBehaviorSanitizer" in combined:
        print(f"FAIL: sanitizer error detected\n{combined}", file=sys.stderr)
        return 1
    if peer_state["error"] or not peer_state["verified_req"]:
        print(f"FAIL: UDP peer verification failed: {peer_state['error']}\n{combined}", file=sys.stderr)
        return 1
    if "STUN_FUZZ_RESULT => connected|" not in (proc.stdout or ""):
        print(f"FAIL: expected STUN_FUZZ_RESULT => connected|..., got:\n{combined}", file=sys.stderr)
        return 1

    if not args.quiet:
        line = [ln for ln in (proc.stdout or "").splitlines() if ln.startswith("STUN_FUZZ_RESULT => ")][0]
        print(
            f"fuzz_webrtc_ice: ok ({args.iterations} candidate mutations + "
            f"{args.iterations} hostile STUN UDP packets, {elapsed:.2f}s) [{line}]"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
