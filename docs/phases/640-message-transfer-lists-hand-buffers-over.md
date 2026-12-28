# Phase 640 — the message path hands ArrayBuffers over

Task: AGENTS.md row 5's transfer clause — "transferable ownership handoff …
non-empty transfer lists reject with `DataCloneError`"; finding 640; agent
Dotterel.

## What was wrong

`Worker`, `MessagePort` and window `postMessage` refused every non-empty
transfer list with `DataCloneError: transfer lists are not supported.` — the
clause Phase 605 left out of scope when it brought the packet to the full
clone set. `structuredClone` had taken a transfer list since Phase 252; the
message path took none.

## What changed

1. **`js_write_structured_clone` takes a transfer list** (`src/js/JsOps.cpp`,
   `include/litebird/js/JsOps.hpp`): HTML §2.7.5's order — the list is
   validated **before** the value is read (Node v22.22.3 answers
   `postMessage(Symbol(), [{}])` with the transfer-list error, not the Symbol
   error), every entry must be a live `ArrayBuffer` and no buffer twice, the
   packet serializes as usual, and **the sources detach only once the packet
   is whole** — a failed write leaves them attached, which is what Node
   answers (`ab.byteLength` still 4 after the throw). The wording is
   structuredClone's Phase 252 vocabulary; the message-wording clause stays
   its own open item.
2. **The kind question and the liveness question are separate**
   (`src/js/TypedArray.cpp`, `include/litebird/js/TypedArray.hpp`):
   `buffer_view_info` says nothing about a detached buffer, so
   `value_is_array_buffer` (the buffer-holder test, detached included) asks
   the kind first and `array_buffer_is_transferable` (not detached, not
   immutable) asks the liveness second — a detached buffer's refusal says
   "a detached ArrayBuffer" instead of "not an ArrayBuffer".
3. **The four postMessage sites** (`src/js/Worker.cpp`,
   `src/js/DomWindowBindings.cpp`): the Web IDL sequence read stays
   (`undefined` is an empty list, a non-iterable value fails as TypeError),
   and the refusals are gone. A `MessagePort` in the list is refused: the
   engine cannot carry a port's identity across agents yet — transferred and
   cross-agent ports are the row's own separate item.
4. **The reader is untouched**: the packet is byte-identical to a non-transfer
   clone's, so the received buffer is live with its contents and a view over
   a transferred buffer arrives over the one moved buffer — no wire change.

## What was measured

- `tests/suites/640-message-transfer-lists-hand-buffers-over.cpp` (655
  suites): the same-agent port round-trip (buffer live with its contents,
  the view riding the one moved buffer, the source detached with its views
  refusing), every refusal (duplicate, non-ArrayBuffer, typed array, detached,
  port, non-iterable TypeError), the §2.7.5 order, the failed-postMessage
  rollback, the empty list, and the worker path across the thread boundary
  (owner→worker, worker→owner, self.postMessage, the owner-side refusal
  caught in-script — `worker.onerror` does not see the owner's own throw).
  Red on the old tree: "unexpected DataCloneError: … transfer lists are not
  supported.", asserted at line 125's `failures.length`.
- `tests/suites/605-message-packets-carry-the-clone-set.cpp`'s pin of the old
  refusal is updated to the new answer (`handed over`): it pinned a
  limitation this phase removes.
- Node v22.22.3, probed through a worker_threads MessageChannel: the
  round-trip, the rollback, the order, the duplicate/detached/non-ArrayBuffer
  refusals.
- `make test` 655; js-conformance 1153/1158, dom-conformance 678/678, WPT
  9570/9824 — unchanged.

## Still open

- **A failed `structuredClone` detaches its sources anyway** (the engine's;
  Node keeps them attached, `ab.byteLength` 4 after the throw): the clone's
  `transfer_buffers` runs before the value is read, so
  `structuredClone(Symbol(), { transfer: [ab] })` fails with a DataCloneError
  and leaves `ab` detached — an operation that failed, with a side effect.
  The fix is the same detach-after-success ordering this phase gives the
  message path, in `src/js/BuiltinsObject.cpp` — that file is open pull
  request #639's, so the defect is recorded here and in the row, not fixed
  here.
- The refusals' wording is the engine's; Node's names its own
  ("Found invalid value in transferList.", "Transfer list contains duplicate
  ArrayBuffer").
- Transferred and cross-agent ports, and `messageerror`, stay the row's open
  items.
