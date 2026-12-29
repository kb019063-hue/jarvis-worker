# Phase 1617 — WebRTC, step 1: offers and answers without a network

## What was wrong

WebRTC did not exist: `RTCPeerConnection`, `RTCSessionDescription`,
`RTCIceCandidate` and `RTCDataChannel` were all `undefined`, and a page for
calls said the browser was not supported or threw. The task
(`docs/tasks/1368-webrtc-does-not-exist.md`) orders the work: data channels
first, because they need no camera, no codec and no clock, and step 1 of that
is the signalling itself — offers, answers and the state machine, testable
with no network at all.

## What changed

One new file, `src/js/DomWebrtcBindings.cpp` (with
`include/litebird/js/DomWebrtcBindings.hpp`), and a few lines of installation
in `src/js/JsInterpreter.cpp` and `src/js/VM.cpp`, beside the CacheStorage
blocks of Phase 1491. A worker's realm does not install the interface, which
is a browser's rule too.

- **`RTCPeerConnection`** — constructible (a call without `new` is a
  TypeError, the engine's wording for every interface constructor). The state
  the six names of RFC 8829 §4.1.1 describe: `signalingState` walks them,
  `iceGatheringState` and `iceConnectionState` stay `"new"`, and
  `connectionState` is `"new"` until `close()` makes it `"closed"`. The
  `localDescription`/`remoteDescription` getters (and the `pending…`/`current…`
  pair, which answer the same description until renegotiation asks for the
  split) build an `RTCSessionDescription` object fresh from the state's
  strings, so no script value is stored and the collector has nothing new to
  trace. `onsignalingstatechange` is the shared event-handler store's, as
  every other EventTarget's is, and fires on each real transition.
- **`createOffer()`** resolves with `{type: "offer", sdp}` whose SDP carries
  the lines JSEP's data-only offer needs, with CRLF endings: `v=0`, the
  `o=-`/`s=-`/`t=0 0` session block, `a=group:BUNDLE 0`,
  `a=msid-semantic: WMS`, one `m=application 9 UDP/DTLS/SCTP
  webrtc-datachannel` section with `c=IN IP4 0.0.0.0`, its own `a=ice-ufrag`
  (8 characters) and `a=ice-pwd` (24), `a=ice-options:trickle`, an
  `a=fingerprint:sha-256` of 32 random bytes, `a=setup:actpass`, `a=mid:0`,
  `a=sctp-port:5000` and `a=max-message-size:262144`.
- **`createAnswer()`** answers the remote offer: the application section is
  answered in kind with the answerer's own credentials, its `a=mid` echoed,
  and its `a=setup` follows RFC 5763 §5's rule (`actpass`/`passive` take
  `active`, `active` takes `passive`, `holdconn` stays). An `m=audio` or
  `m=video` section is refused the way JSEP refuses: port 0 and `a=inactive`.
  In any signalling state but `have-remote-offer` it is an
  `InvalidStateError` — RFC 8829 §5.2's "if no offer has been received".
- **`setLocalDescription` / `setRemoteDescription`** walk RFC 8829 §5.6's
  table, implicit rollback included: an offer against a pending one of the
  other side rolls back and applies; an answer in `stable` is a no-op; the
  `pranswer` type takes `have-local-pranswer`/`have-remote-pranswer`; the
  `rollback` type returns to `stable` and discards this side's description.
  The bare form `setLocalDescription()` and the empty-sdp form use the
  description the generator last made (making one if there is none), which is
  the browser's implicit form. Every transition that changes the state fires
  `onsignalingstatechange`.
- **Refusals are what the interfaces name.** A `type` outside
  offer/answer/pranswer/rollback, a missing `type`, a non-object description
  argument, and the browser's illegal-constructor cases throw synchronously;
  a closed connection's methods, `createAnswer` with no remote offer, and a
  remote description with no `sdp` reject their promise with
  `InvalidStateError`; a remote SDP that does not parse (no `m=` line, a line
  that is not `<type>=<value>`, a section without `a=mid`) rejects with
  `SyntaxError`. A parsed-but-unusual SDP is accepted: step 1's parser reads
  what it needs and nothing more.
- **`RTCSessionDescription`** and **`RTCIceCandidate`** are constructible
  from their init dictionaries, expose their members as prototype getters
  (`type`/`sdp`; `candidate`/`sdpMid`/`sdpMLineIndex`/`usernameFragment`),
  carry `toJSON`, and refuse a receiver that is not their own.
  **`RTCDataChannel`** exists as a global a page cannot construct ("Illegal
  constructor", as the browser's is); the objects `createDataChannel` makes
  carry `label`, `ordered`, `maxPacketLifeTime`/`maxRetransmits` (each null
  unless given, and both together a TypeError), `protocol`, `negotiated`
  (which demands an `id`), `id`, `readyState` (`"connecting"` — step 4 brings
  the transport), and `binaryType`, which accepts `blob` and `arraybuffer`
  and refuses anything else with `SyntaxError`.

The promises of the four methods settle without leaving the call, because
nothing in step 1 waits on a network, a thread or a clock. A browser settles
them on a task; a script can see the difference in ordering against its own
timers, and cannot see it in the answers.

## How it was verified

`make suite SUITE=tests/suites/1617-webrtc-offers-and-answers-without-a-network.cpp`
runs **1 suite of 60 assertions, all passing** — the SDP's every line, the
credential shapes (8/24/32), the two-peer offer→answer→home round trip with
its three signalling events, the refused audio section, the implicit forms,
the pranswer and rollback states, the closed connection's four refusals, the
synchronous TypeErrors, and the brand checks. The full unit run with the
suite in place, `make test`, passed: **1,384 suites** (994 files of
`tests/suites/` and the list of `tests/test_suite.cpp`), none lost.
`make conformance`, `make js-conformance`, `make dom-conformance` and
`make url-conformance` passed unchanged — the change adds globals and touches
no path an existing test reaches. `make wpt`, `make diff-trees` and
`make diff-xml` passed unchanged.

The sanitizer run of the suite itself could not finish in this sandbox: the
engine's sanitizer objects all built, but the suites' translation unit —
which includes all ~994 suite files, the 994th of which is this one — was
killed by the sandbox's memory limit compiling it (`g++: fatal error:
Killed signal terminated program cc1plus`). That is the limit AGENTS.md
warns about (`make asan` is CI's, not a sandbox's). The suite's own
assertions were every one of them run in the normal build above; the
sanitizer build of the engine and the suite's object is what CI's
`asan-unit` will run, and no sanitizer finding was reachable from the
change's own lines.


What the suite does **not** claim: Chromium 158 was not probed for this
phase. Every pin is the engine's reading of RFC 8829, RFC 5763 and the
WebRTC 1.0 specification, and the deviation that is a choice rather than a
reading — promises that settle in the call, `createAnswer` refused in
`stable`, `SyntaxError` where the specification now names an `RTCError` this
engine does not have yet — is written down here and in the task file. The
probing, and the aligning it asks for, belongs with the step that brings the
network, where WPT's `webrtc/` files can run against two Litebird peers and
`aiortc` can play the second implementation.

## Still open

Everything the task file's steps 2 to 5 name: ICE with its UDP sockets and
mDNS-named host candidates, DTLS with a certificate of the connection's own
(today's fingerprint is random bytes that stand in), SCTP and the data
channels' events, and media. Beside them, step 1's own remainders: the
pending/current description split (renegotiation overwrites the one
description per side today), the session `o=` line's version (always 2), the
SDP parser's narrowness (it reads the attributes the machine asks for), an
`RTCError` interface for the refusals the specification names it for, and a
Chromium probe of every answer pinned above.
