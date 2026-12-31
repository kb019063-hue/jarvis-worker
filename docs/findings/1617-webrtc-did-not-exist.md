# 1617. WebRTC did not exist

**`RTCPeerConnection` was not there to be broken.** No page could make a
connection, an offer or a data channel: every one of the interface names was
`undefined`, and the task that ordered the way in
(`docs/tasks/1368-webrtc-does-not-exist.md`) was written on the day the
person made WebRTC a goal, 23 December 2026, against `main` at `16932b77f`.

The absence was total, which is what makes it one finding and not several:
nothing in `src/` opened a UDP socket, and the signalling layer the whole
specification stands on — JSEP's offer/answer machine (RFC 8829 §5.6's
table), the SDP an offer and an answer are written in (RFC 8866), the state
names a page reads — had no beginning to build on.

Phase 1617 built that beginning: the four interfaces a page holds
(`RTCPeerConnection`, `RTCSessionDescription`, `RTCIceCandidate`,
`RTCDataChannel`), the state machine applied per the table, SDP written and
read far enough for a data-channel-only session, two peers in one page able
to offer, answer and come back to `stable`. What the phase wrote down as its
honest boundary: the promises settle in the call (a browser's settle on a
task); the `a=fingerprint` is random bytes, for no certificate exists to
back it until DTLS comes; `createAnswer` is refused outside
`have-remote-offer`; the refusals the newer specification names `RTCError`
for are `SyntaxError`/`InvalidStateError` DOMExceptions, because the
interface is not built; and Chromium was not probed, so the suite pins the
engine's reading of the RFCs, with each choice marked. Each of these is its
own row in the task file, and the steps of the task — ICE, DTLS, SCTP, media
— are the real measure of how far this is from a page that works.

How it was verified, and what it left open:
[Phase 1617](../phases/1617-webrtc-offers-and-answers-without-a-network.md).
