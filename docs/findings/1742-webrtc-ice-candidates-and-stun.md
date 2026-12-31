# Finding 1742 — WebRTC ICE candidate parsing, `addIceCandidate` precedence, and UDP STUN flood handling

**Severity:** WebRTC ICE conformance, private-address privacy, and network
parser resilience. Without step 2 of
[task 1368](../tasks/1368-webrtc-does-not-exist.md), `RTCPeerConnection` opened
no UDP socket, gathered no candidates, lacked `addIceCandidate`,
`RTCPeerConnectionIceEvent`, and `RTCPeerConnectionIceErrorEvent`, and missed
12 of the 18 properties on `RTCIceCandidate.prototype`.

Probing Chromium 158.0.0 directly (`tools/watch/chrome.sh` and
`tools/watch/try.sh`) and fuzzing the live UDP STUN listener (`tools/fuzz/fuzz_webrtc_ice.py`)
surfaced five non-obvious behaviours documented in
[Phase 1742](../phases/1742-webrtc-ice-candidates-and-stun.md):

1. **`RTCIceCandidate` constructor vs. `addIceCandidate` validation, IPv6
   bracketing, and `toJSON()`.**
   - `new RTCIceCandidate(init)` defaults `init.candidate` to `""` and throws
     `TypeError` whenever both `sdpMid` and `sdpMLineIndex` are nullish (even
     when `candidate` is non-empty). By contrast, invalid candidate syntax in
     `new RTCIceCandidate({candidate: "bad", sdpMid: "0"})` does **not** throw:
     `.candidate` keeps the input string while all 12 parsed getters return
     `null`, whereas `pc.addIceCandidate({candidate: "bad", sdpMid: "0"})`
     rejects with `DOMException("OperationError")`.
   - Both `new RTCIceCandidate` and `addIceCandidate` accept a leading
     `"a=candidate:..."` prefix, stripping `"a="` when appending to
     `remoteDescription.sdp`; IPv6 literals in `address` and `relatedAddress`
     are returned bracketed (`"[2001:db8::1]"`), and `component` IDs other than
     `1`/`2` leave `.component === null` while still populating the remaining
     parsed fields.
   - `RTCIceCandidate.prototype.toJSON()` coerces `null` `sdpMid` and
     `usernameFragment` to `""` while omitting `sdpMLineIndex` from the
     returned object when `sdpMLineIndex === null`.
2. **`RTCPeerConnectionIceEvent` vs. `RTCPeerConnectionIceErrorEvent` surface.**
   In Chromium 158, `RTCPeerConnectionIceEvent.prototype` exposes only
   `candidate` and `constructor` (no `url` getter), while
   `RTCPeerConnectionIceErrorEvent.prototype` exposes `address`, `port`, `url`,
   `errorCode`, `errorText`, and `hostCandidate` (`""` default, required
   `uint16` `errorCode`). Registering both via `dom::register_interface` exposes
   them on `Window` without polluting `DedicatedWorkerGlobalScope`.
3. **Exact `addIceCandidate` rejection order.** Chromium 158 checks receiver
   brand and object conversion first (`TypeError`), then `signalingState ===
   "closed"` (`InvalidStateError`, even for `null` or `{}`), then resolves
   immediately on `null`/`undefined`/empty `candidate` (even before
   `setRemoteDescription`), then checks `sdpMid === null && sdpMLineIndex ===
   null` (`TypeError`, before checking `remoteDescription === null`), then
   `remoteDescription === null` (`InvalidStateError`), and finally `sdpMid` /
   `sdpMLineIndex` lookup and RFC 8839 syntax (`OperationError`).
4. **Two-step gathering task order and `.local` mDNS privacy.** Immediately
   after `await pc.setLocalDescription(offer)`, `pc.localDescription.sdp ===
   offer.sdp` and `pc.iceGatheringState === "new"`. Gathering then fires
   `icegatheringstatechange` (`"gathering"`), `icecandidate` with a UUIDv4
   `.local` host candidate (appending `a=candidate:` to `localDescription.sdp`
   without leaking private IPs), `icegatheringstatechange` (`"complete"`), and
   the final `icecandidate` with `candidate === null`.
5. **Candidate-table stuffing and UDP flood head-of-line blocking.** Live
   loopback fuzzing with 500 mutated candidates and 500 hostile UDP packets
   showed two DoS hazards: a fixed remote-endpoint table that drops new
   candidates once full lets dead trickle candidates starve a later valid one,
   and a small per-tick `recvfrom` cap lets a junk UDP burst delay a valid STUN
   Binding Response past virtual-time budgets while overflowing `SO_RCVBUF`
   requires RFC 8445 retransmission recovery. Evicting the oldest endpoint at
   64 entries, draining up to 1,024 non-blocking datagrams per pump step, and
   retransmitting STUN checks resolved both cleanly.
