# WebRTC does not exist

`MediaStream`, `MediaStreamTrack` and `navigator.mediaDevices` are
`undefined`. Since Phases 1617, 1709, and 1742 the signalling, error, and ICE
host/STUN layer exists — `RTCPeerConnection`, `RTCSessionDescription`,
`RTCIceCandidate`, `RTCDataChannel`, `RTCError`, `RTCErrorEvent`,
`RTCPeerConnectionIceEvent`, and `RTCPeerConnectionIceErrorEvent`, with
mDNS-obfuscated UDP host gathering and RFC 8489 STUN connectivity checks —
aligned against Chromium 158, while DTLS, SCTP data-channel payloads, and media
remain open. (Read on
23 December 2026, with `main` at `16932b77f`; steps 1 and 2's state is written
under them.) ROADMAP.md listed this as a
deliberate non-goal until that day, when the person made it a goal (Wave 8).

**Still open:** External STUN/TURN (`iceServers`) in step 2, steps 3 to 5, and
task-queued settlement of the four signalling promises. Data channels
first: they need no camera, no codec and no clock, and they need everything
below the media.

1. **Offers and answers without a network**: `RTCPeerConnection`, its signalling
   states, `createOffer`, `createAnswer`, `setLocalDescription`,
   `setRemoteDescription`, `RTCSessionDescription`, `RTCIceCandidate`,
   `RTCError`, `RTCErrorEvent`, and SDP
   read and written (JSEP). Testable alone. **Done in Phases 1617 and 1709**
   ([phase 1617](../phases/1617-webrtc-offers-and-answers-without-a-network.md),
   [finding 1617](../findings/1617-webrtc-did-not-exist.md),
   [phase 1709](../phases/1709-webrtc-signalling-descriptions-and-rtcerror.md),
   [finding 1709](../findings/1709-webrtc-signalling-descriptions-and-rtcerror.md)):
   the six interfaces on `Window` (and `RTCDataChannel` alone in
   `DedicatedWorkerGlobalScope`), `EventTarget` inheritance and standard event
   handler attributes on `RTCPeerConnection` and `RTCDataChannel`, the
   `pending*` / `current*` description split across renegotiation and
   `rollback`, `canTrickleIceCandidates`, one `o=` `sess-id` and DTLS
   fingerprint per connection with monotonically advancing `sess-version`,
   `InvalidModificationError` on foreign or fingerprint-tampered local SDPs,
   `OperationError` / `InvalidAccessError` remote SDP validation, `RTCError`
   and `RTCErrorEvent`, and every pinned answer verified against Chromium 158
   (`tests/computed/1709-webrtc-signaling-and-rtcerror`, 31/31 mended). The
   promises still settle synchronously in the call rather than on a queued
   task, and `a=fingerprint` carries random per-connection bytes until step 3
   mints an X.509 certificate.
2. **ICE**: UDP, host candidates, STUN, the connectivity checks, trickling; TURN
   after that. A page must not learn the machine's private addresses: they go
   out as mDNS names. **Host UDP, mDNS, trickling, and RFC 8489 STUN done in
   Phase 1742** ([phase 1742](../phases/1742-webrtc-ice-candidates-and-stun.md),
   [finding 1742](../findings/1742-webrtc-ice-candidates-and-stun.md)): full
   18-member `RTCIceCandidate` with RFC 8839 parsing, `RTCPeerConnectionIceEvent`
   and `RTCPeerConnectionIceErrorEvent` on `Window`, `addIceCandidate`,
   `<uuidv4>.local` mDNS host gathering over non-blocking UDP sockets, RFC 8489
   STUN Binding Request / Success Response (`MESSAGE-INTEGRITY` HMAC-SHA1 +
   `FINGERPRINT` CRC-32) driving `iceGatheringState` and `iceConnectionState`
   to `"complete"` and `"connected"`, wire/UDP fuzzing
   (`tools/fuzz/fuzz_webrtc_ice.py`), and 33/33 `try.sh` parity with Chromium
   158 (`tests/computed/1742-webrtc-ice-candidates-and-stun`). External
   `iceServers` STUN/TURN (`srflx`/`relay`) gathering remains open.
3. **DTLS** with a certificate of the connection's own, checked against the
   fingerprint in the SDP. OpenSSL is loaded at run time for TLS
   (`src/net/ResourceLoader.cpp`); its DTLS functions are not bound.
4. **SCTP and data channels**: `RTCDataChannel`, ordered and not, reliable and
   not, text and binary. A library is the sensible way (ROADMAP.md allows one).
5. **Media**: `MediaStream`, tracks, `getUserMedia` with a permission that
   somebody is asked for, RTP and SRTP, codecs, a jitter buffer, echo
   cancellation. A project of its own, after row 36 of ROADMAP.md (media).

Everything here reads packets from strangers, with the user's own rights until
the sandbox exists
([task](1368-a-page-is-parsed-and-run-with-the-users-own-rights.md)): each parser
goes into the fuzzers with the step that brings it.

## Files

New ones for the connection, SDP, ICE, DTLS and SCTP; `src/js/EventLoop.cpp` for
the results of a network thread; `src/net/WebSocket.cpp` is the model for a
connection with a thread

## Described in

WebRTC (W3C); RFC 8829 (JSEP), 8866 (SDP), 8445 (ICE), 8489 (STUN), 8656 (TURN),
9147 and 6347 (DTLS), 8831 and 8832 (data channels), 9260 (SCTP)

## Note

web-platform-tests has `webrtc/`: most of its files connect two peers in one
page and need no server. That shows that Litebird speaks to Litebird; a second
implementation at the other end (`aiortc` from PyPI, or Chromium) has to show
the rest.
