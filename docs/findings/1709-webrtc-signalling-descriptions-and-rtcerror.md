# Finding 1709 — one description slot per side and unprobed refusals diverged from Chromium's JSEP machine

**Severity:** WebRTC signalling conformance, DOM prototype chain, and Worker
global exposure. Renegotiation overwrote the established description,
`rollback` lost it, `RTCPeerConnection` and `RTCDataChannel` lacked
`addEventListener`, `RTCError` and `RTCErrorEvent` did not exist, and
DedicatedWorkers exposed `RTCPeerConnection` where browsers expose only
`RTCDataChannel`.

[Phase 1617](../phases/1617-webrtc-offers-and-answers-without-a-network.md)
built the first signalling slice of
[task 1368](../tasks/1368-webrtc-does-not-exist.md) from a direct reading of
RFC 8829 and RFC 8866 without a Chromium oracle in its sandbox, and wrote down
its open remainders: a single stored description per side instead of JSEP's
`pending` and `current` pair, a hardcoded `o=` session version of `2`, a
minimal SDP parser, no `RTCError` interface, and unprobed refusal names.

Measuring Chromium 158.0.0 directly through `tools/watch/chrome.sh` and
`tools/watch/try.sh` pinned every place where the unprobed step-1 answers
diverged from a real browser:

1. **Pending vs. current descriptions and `canTrickleIceCandidates`.** An
   applied offer or `pranswer` lives in `pendingLocalDescription` /
   `pendingRemoteDescription` while `current*` keeps the previous stable pair
   (`null` during initial negotiation, and the prior offer/answer during
   renegotiation). Only a final `answer` promotes both pending descriptions to
   `current*` and clears `pending*`; `rollback` clears the pending offer and
   leaves `current*` (and `canTrickleIceCandidates` when `currentRemote`
   exists) intact. For a session-only remote SDP with zero `m=` sections and no
   `a=ice-options:trickle`, `canTrickleIceCandidates` stays `null`.
2. **Per-connection identity and monotonic `sess-version`.** One
   `RTCPeerConnection` keeps one `o=` `sess-id` and one certificate
   `a=fingerprint`, while `sess-version` starts at `2` and increments by `+1`
   on every `createOffer()` and `createAnswer()` call on that connection.
   `setLocalDescription` rejects foreign or fingerprint-tampered SDPs with
   `InvalidModificationError`, while accepting `{}` (because
   `RTCLocalSessionDescriptionInit.type` is optional in WebRTC 1.0, unlike
   `RTCSessionDescriptionInit.type` on `setRemoteDescription`).
3. **Exact exception classes and `RTCError` / `RTCErrorEvent`.**
   `RTCError` inherits from `DOMException` (`name === "OperationError"`,
   `code === 0`) with 15 `RTCErrorDetailType` values and optional non-nullable
   WebIDL integer dictionary members (`undefined` -> `null`, `null` -> `0`);
   `RTCErrorEvent` inherits from `Event` with a required `RTCError` member.
   Meanwhile, `setRemoteDescription` on an empty or syntactically invalid SDP
   rejects with a plain `DOMException("OperationError")` (not `SyntaxError`,
   `InvalidStateError`, or `RTCError`), active `m=` sections missing ICE
   credentials or `a=fingerprint` reject with `InvalidAccessError`, and
   `createDataChannel` on a closed connection throws `DOMException("InvalidStateError")`.
4. **`EventTarget` inheritance, `set_payload_captured` copy-on-write, and
   Worker exposure.** Wiring `RTCPeerConnection` and `RTCDataChannel` to
   `EventTarget` enables `addEventListener` / `dispatchEvent` without touching
   `DomEventBindings.cpp`. Calling `JsValue::set_payload_captured` after
   writing `proto.constructor = ctor` triggered `mutable_extra()`'s
   copy-on-write split and broke `Ctor.prototype.constructor === Ctor`;
   attaching captures and constructor prototypes before populating
   `proto.constructor` keeps constructor identity intact. Finally, guarding the
   window-only WebRTC globals on `m_document` and mirroring `RTCDataChannel` onto
   worker `self` matches Chromium 158's `DedicatedWorkerGlobalScope`.

Verified against Chromium 158.0.0 (`tests/computed/1709-webrtc-signaling-and-rtcerror`:
31 questions, `main` differs on 31, fixed differs on 0, 31 mended, 0 lost) and
in C++ suite `tests/suites/1709-webrtc-signalling-descriptions-and-rtcerror.cpp`.
