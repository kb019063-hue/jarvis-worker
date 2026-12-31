# Phase 1742 — WebRTC ICE candidates, ICE events, mDNS UDP gathering, and STUN connectivity

## What was wrong

After Phases 1617 ([phase](1617-webrtc-offers-and-answers-without-a-network.md))
and 1709 ([phase](1709-webrtc-signalling-descriptions-and-rtcerror.md)), step 2
of [task 1368](../tasks/1368-webrtc-does-not-exist.md) remained open:

1. **Incomplete `RTCIceCandidate` interface and unprobed constructor/serializer
   rules.** `RTCIceCandidate.prototype` exposed only `candidate`, `sdpMid`,
   `sdpMLineIndex`, `usernameFragment`, and `toJSON` (missing the 12 RFC 8839 /
   WebRTC 1.0 parsed attributes `foundation`, `component`, `priority`,
   `address`, `protocol`, `port`, `type`, `tcpType`, `relatedAddress`,
   `relatedPort`, `relayProtocol`, and `url`). Its constructor required a
   `candidate` member instead of defaulting `candidate` to `""` and requiring
   at least one of `sdpMid` or `sdpMLineIndex`, and `toJSON()` serialized
   `null` members instead of matching Chromium 158's shape (`sdpMid` and
   `usernameFragment` coerced to `""` when `null`, `sdpMLineIndex` omitted when
   `null`).
2. **Missing ICE event interfaces and `addIceCandidate`.**
   `RTCPeerConnectionIceEvent`, `RTCPeerConnectionIceErrorEvent`, and
   `RTCPeerConnection.prototype.addIceCandidate` were `undefined`.
3. **No UDP socket, no mDNS address privacy, and no STUN connectivity checks.**
   `iceGatheringState` and `iceConnectionState` remained `"new"` forever, no
   UDP socket was bound on `setLocalDescription`, no `icecandidate` or
   `icegatheringstatechange` / `iceconnectionstatechange` events fired, and two
   `RTCPeerConnection`s could not gather host candidates or complete RFC 8489
   STUN connectivity checks.

## What changed

- **`include/litebird/js/DomWebrtcBindings.hpp`,
  `src/js/DomWebrtcBindings.cpp`:**
  - Implemented the RFC 8839 §5.1 candidate-attribute wire parser
    (`parse_webrtc_ice_candidate`), handling `candidate:` and `a=candidate:`
    prefixes, `component` (`1` -> `"rtp"`, `2` -> `"rtcp"`, other positive
    component IDs -> `null` while keeping the remaining parsed fields),
    case-insensitive `"udp"`/`"tcp"` transport lowercasing, IPv4, bracketed
    `[ipv6]` formatting on `.address` and `.relatedAddress`, `<uuidv4>.local`
    mDNS hostnames, `host`/`srflx`/`prflx`/`relay` candidate types, `tcptype`
    (`active`/`passive`/`so`), `raddr`/`rport`, and `ufrag`.
  - Expanded `RTCIceCandidate.prototype` to all 18 own properties matching
    Chromium 158, aligned `new RTCIceCandidate(init)` (`candidate` defaults to
    `""`, `TypeError` when both `sdpMid` and `sdpMLineIndex` are nullish,
    `uint16` conversion on `sdpMLineIndex`, non-throwing `null` parsed getters
    when syntax does not parse), and aligned `toJSON()`.
  - Registered `RTCPeerConnectionIceEvent` (`candidate`, inheriting `Event`
    with GC-traced `RTCIceCandidate` and `derived` subclass support) and
    `RTCPeerConnectionIceErrorEvent` (`address`, `port`, `url`, `errorCode`,
    `errorText`, `hostCandidate`, inheriting `Event` with `uint16` `errorCode`
    and `port`) via `dom::register_interface`, exposing both on `Window` while
    leaving DedicatedWorkers untouched (`undefined`).
  - Implemented `RTCPeerConnection.prototype.addIceCandidate` (`length === 0`)
    with Chromium 158's exact promise rejection precedence (`TypeError` on bad
    receiver or primitive argument, `InvalidStateError` on closed connections,
    `undefined` resolution on `null`/`undefined`/omitted/empty-`candidate`
    end-of-candidates signals, `TypeError` when both `sdpMid` and
    `sdpMLineIndex` are nullish, `InvalidStateError` when `remoteDescription`
    is `null`, `OperationError` on unknown `sdpMid`, out-of-range
    `sdpMLineIndex`, or malformed candidate syntax), appending canonical
    `a=candidate:...` lines into the target `m=` section of the stored remote
    description.
  - Added non-blocking loopback UDP host socket binding on `setLocalDescription`
    paired with an ephemeral RFC 4122 UUIDv4 `.local` mDNS hostname table so
    raw private IP addresses are never exposed to page script, plus the
    two-step task pipeline matching Chromium 158 (`new` synchronously after
    `setLocalDescription`, then `gathering` -> `icecandidate(host)` ->
    `complete` -> `icecandidate(null)` with `a=candidate:` appended to
    `localDescription.sdp`).
  - Implemented self-contained RFC 8489 / RFC 8445 STUN Binding Request and
    Binding Success Response builders and verifiers (`USERNAME`, `PRIORITY`,
    `ICE-CONTROLLING`/`ICE-CONTROLLED`, `USE-CANDIDATE`, `XOR-MAPPED-ADDRESS`,
    constant-time `MESSAGE-INTEGRITY` HMAC-SHA1, and `FINGERPRINT` IEEE 802.3
    CRC-32 XOR `0x5354554e`) over UDP, driving `iceConnectionState` (`new` ->
    `checking` -> `connected`, `closed` on `close()`) and `connectionState`
    (`new` -> `connecting`, `closed` on `close()`) for both trickle ICE and
    embedded-SDP candidates, with bounded 64-entry endpoint ring eviction and
    1,024-packet non-blocking socket drains against flood starvation.
- **`tests/suites/1617-webrtc-offers-and-answers-without-a-network.cpp`,
  `tests/suites/1742-webrtc-ice-candidates-and-stun.cpp`,
  `tests/computed/1742-webrtc-ice-candidates-and-stun.{html,js}`,
  `tools/fuzz/fuzz_webrtc_ice.py`:**
  - Updated the one unprobed `new RTCIceCandidate` assertion in `1617` to
    Chromium 158's measured `sdpMid`/`sdpMLineIndex` requirement, added the
    33-question `try.sh` browser-oracle page, added C++ suite `1742` (including
    an independent raw OS UDP socket speaking RFC 8489 STUN and 4,000+
    in-memory wire-parser mutations), and added standalone fuzzer
    `tools/fuzz/fuzz_webrtc_ice.py`.

## How it was verified

- Browser oracle (`Chromium 158.0.0`, `tools/watch/try.sh`):
  `TRY_LOT=build/litebird bash tools/watch/try.sh tests/computed/1742-webrtc-ice-candidates-and-stun`
  -> **33 lines; differ from the browser: `main` 33, with it 0; mended 33, LOST 0.**
- GC stress on the trial page:
  `./build/litebird --gc-stress=42:8 --run-script tests/computed/1742-webrtc-ice-candidates-and-stun.js tests/computed/1742-webrtc-ice-candidates-and-stun.html`
  -> all 33 lines emitted across 91 garbage collections.
- Wire & hostile-UDP fuzzer:
  `python3 tools/fuzz/fuzz_webrtc_ice.py --binary build/litebird --iterations 500`
  -> passes (`500` candidate mutations + `500` hostile STUN UDP datagrams +
  cross-verified Python `hmac`/`zlib.crc32` handshake).
- Unit suites (`make -j2 test` and `make -j1 asan-suite` after push):
  `1617`, `1709`, and `1742` pass cleanly.

## Still open

- External STUN/TURN server (`iceServers` `srflx`/`relay`) gathering, step 3
  (DTLS with connection-generated certificates advancing `connectionState` from
  `"connecting"` to `"connected"`), step 4 (SCTP data channels), and step 5
  (media) in [task 1368](../tasks/1368-webrtc-does-not-exist.md).
