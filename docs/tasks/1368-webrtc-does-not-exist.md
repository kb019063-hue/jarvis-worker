# WebRTC does not exist

`RTCPeerConnection`, `RTCDataChannel`, `MediaStream`, `MediaStreamTrack` and
`navigator.mediaDevices` are `undefined`, and nothing in `src/` opens a UDP
socket. A page for calls says the browser is not supported, or throws. (Read on
23 December 2026, with `main` at `16932b77f`.) ROADMAP.md listed this as a
deliberate non-goal until that day, when the person made it a goal (Wave 8).

**Still open:** all of it. Data channels first: they need no camera, no codec
and no clock, and they need everything below the media.

1. **Offers and answers without a network**: `RTCPeerConnection`, its signalling
   states, `createOffer`, `createAnswer`, `setLocalDescription`,
   `setRemoteDescription`, `RTCSessionDescription`, `RTCIceCandidate`, and SDP
   read and written (JSEP). Testable alone.
2. **ICE**: UDP, host candidates, STUN, the connectivity checks, trickling; TURN
   after that. A page must not learn the machine's private addresses: they go
   out as mDNS names.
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
