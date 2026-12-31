# Phase 1709 — WebRTC signalling pending/current split, session versions, EventTarget, and RTCError

## What was wrong

Phase 1617 ([phase](1617-webrtc-offers-and-answers-without-a-network.md))
landed the first WebRTC signalling slice without a Chromium binary in the
sandbox, and left five explicit step-1 gaps open in
`docs/tasks/1368-webrtc-does-not-exist.md`:

1. **Collapsed `pending*` and `current*` descriptions.** `PeerConnectionState`
   stored one string pair per side, so `pendingLocalDescription` and
   `currentLocalDescription` returned the same object in `have-local-offer`,
   renegotiation overwrote the established description, and `rollback`
   discarded it instead of restoring the previous stable pair.
   `canTrickleIceCandidates` did not exist.
2. **Hardcoded `o=` origin and per-call random fingerprints.** `generate_sdp`
   minted a fresh random `sess-id`, hardcoded `sess-version` to `2`, and
   generated a fresh DTLS fingerprint on every offer or answer instead of
   keeping one `sess-id` and certificate fingerprint per `RTCPeerConnection`
   with a monotonically advancing `sess-version`.
3. **State-machine, description-ownership, and SDP validation gaps.**
   `setLocalDescription` accepted foreign or fingerprint-tampered SDPs without
   checking the connection's generated descriptions (`InvalidModificationError`),
   rejected `{}` synchronously with `TypeError` (`RTCLocalSessionDescriptionInit.type`
   is optional), allowed local `pranswer` in `have-local-offer` where RFC 8829
   §5.6 forbids it, and allowed `rollback` outside `have-local-offer` /
   `have-remote-offer`. `createAnswer` rejected `have-local-pranswer`;
   `setRemoteDescription` rejected valid session-only SDPs (zero `m=` lines),
   accepted active `m=application` sections missing `a=ice-ufrag`/`a=ice-pwd`
   or `a=fingerprint` instead of rejecting with `InvalidAccessError`, and
   rejected empty/malformed SDPs with `InvalidStateError`/`SyntaxError` instead
   of `OperationError`; `createDataChannel` on a closed connection threw
   `TypeError` instead of `DOMException("InvalidStateError")`.
4. **Missing `EventTarget` inheritance, `RTCError`/`RTCErrorEvent`, and Worker
   exposure filtering.** `RTCPeerConnection.prototype` and
   `RTCDataChannel.prototype` inherited from `Object.prototype` rather than
   `EventTarget.prototype`, so `addEventListener`, `removeEventListener`, and
   `dispatchEvent` were missing; `RTCError` and `RTCErrorEvent` were
   `undefined`; and `JsInterpreter` / `VM` installed all WebRTC constructors
   into Worker realms even though WebRTC 1.0 and Chromium 158 expose only
   `RTCDataChannel` in `DedicatedWorkerGlobalScope`.

## What changed

- **`include/litebird/js/DomWebrtcBindings.hpp`,
  `src/js/DomWebrtcBindings.cpp`:**
  - Wired `RTCPeerConnection` and `RTCDataChannel` prototypes and constructors
    to `EventTarget`, added the standard IDL event handler attributes on both
    prototypes (`onsignalingstatechange`, `onicecandidate`,
    `onicecandidateerror`, `oniceconnectionstatechange`,
    `onicegatheringstatechange`, `onconnectionstatechange`,
    `onnegotiationneeded`, `ondatachannel`, `ontrack`; `onopen`,
    `onbufferedamountlow`, `onerror`, `onclosing`, `onclose`, `onmessage`),
    and fixed constructor/prototype setup order before `set_payload_captured`
    so `.prototype.constructor === Ctor` holds on all six interfaces.
  - Split `PeerConnectionState` into `pending_local`, `current_local`,
    `pending_remote`, and `current_remote`, with `localDescription` and
    `remoteDescription` reading `pending ?? current`, and added
    `canTrickleIceCandidates` (`null` until a remote description carries ICE
    sections or `a=ice-options:trickle`, `true`/`false` from the active remote
    description, and restored across `rollback`).
  - Kept one `session_id` and one `fingerprint` per `RTCPeerConnection` with a
    monotonic `next_session_version` starting at `2` across every
    `createOffer()` and `createAnswer()` (explicit or implicit).
  - Aligned `setLocalDescription`, `setRemoteDescription`, `createAnswer`,
    `createDataChannel`, and `RTCSessionDescription` with WebRTC 1.0 and
    Chromium 158: optional `RTCLocalSessionDescriptionInit` (`{}` and omitted
    argument), `InvalidModificationError` on foreign or fingerprint-tampered
    local SDPs, `createAnswer` in `have-remote-offer` and
    `have-local-pranswer`, strict `rollback` state checks, re-entrancy check
    after glare's implicit rollback `signalingstatechange`, session-only SDP
    support, `OperationError` on malformed/empty remote SDP,
    `InvalidAccessError` on active `m=application` sections missing ICE
    credentials or fingerprint, `InvalidStateError` on closed
    `createDataChannel`, and `null` default `type` on `new RTCSessionDescription()`.
  - Added `RTCError` (inheriting `DOMException`, `name === "OperationError"`,
    `code === 0`, all 15 `RTCErrorDetailType` values, and WebIDL `long` /
    `unsigned long` optional member conversions) and `RTCErrorEvent`
    (inheriting `Event`, unforgeably branded with GC-traced `error`).
- **`src/js/JsInterpreter.cpp`, `src/js/VM.cpp`, `src/js/Worker.cpp`:**
  - Exposed all six WebRTC constructors on `Window` (`m_document != nullptr`)
    and exposed only `RTCDataChannel` (both bare and on `self`) in worker
    realms.
- **`tests/suites/1617-webrtc-offers-and-answers-without-a-network.cpp`,
  `tests/suites/1709-webrtc-signalling-descriptions-and-rtcerror.cpp`,
  `tests/computed/1709-webrtc-signaling-and-rtcerror.{html,js}`:**
  - Updated the five unprobed step-1 assertions in `1617` to Chromium 158's
    measured answers, added the 31-question `try.sh` trial page, and added C++
    suite `1709` covering Window/DedicatedWorker exposure, `EventTarget`
    dispatch, `RTCError`/`RTCErrorEvent` GC tracing, renegotiation and glare
    state transitions, and SDP validation.

## How it was verified

- Browser oracle (`Chromium 158.0.0`, `tools/watch/try.sh`):
  `WATCH_STATE=/tmp/watch-1709 TRY_LOT=build/litebird bash tools/watch/try.sh tests/computed/1709-webrtc-signaling-and-rtcerror`
  -> **31 lines; differ from the browser: `main` 31, with it 0; mended 31, LOST 0.**
- GC stress on the trial page:
  `./build/litebird --gc-stress=42:8 --run-script tests/computed/1709-webrtc-signaling-and-rtcerror.js tests/computed/1709-webrtc-signaling-and-rtcerror.html`
  -> all 31 lines match across 80 garbage collections.
- Unit suites (`make -j2 suite` and `make -j2 asan-suite` after push):
  `tests/suites/1617-webrtc-offers-and-answers-without-a-network.cpp` and
  `tests/suites/1709-webrtc-signalling-descriptions-and-rtcerror.cpp` pass in
  both standard and ASan+UBSan builds.
- Regression suites: `make dom-conformance` (678/678, 100.0%), `make wpt`
  (19,863/20,837, 0 unlisted), `make js-conformance` (1,202/1,203),
  `make security-worker` (17/17), and `./build/cross_origin_test` (114/114).

## Still open

- Promises from `createOffer`, `createAnswer`, `setLocalDescription`, and
  `setRemoteDescription` still settle synchronously rather than on a queued
  task, and steps 2–5 of `docs/tasks/1368-webrtc-does-not-exist.md` (ICE, DTLS
  with real X.509 certificates, SCTP data-channel transport, and media) remain
  open.
