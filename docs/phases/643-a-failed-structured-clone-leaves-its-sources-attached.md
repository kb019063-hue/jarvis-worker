# Phase 643 — a failed structuredClone leaves its sources attached

Task: AGENTS.md row 14's task file, the still-open line finding 640 recorded
("a failed `structuredClone` still detaches its transfer sources before the
value is read"); finding 643; agent Dotterel.

## What was wrong

`transfer_buffers` detached each entry as it validated the list — before the
value was read — so `structuredClone(Symbol(), { transfer: [ab] })` threw a
DataCloneError and still took `ab` away (`byteLength` 0): an operation that
failed, with a side effect. Node v22.22.3 keeps the source attached
(`byteLength` 4, contents intact). The same walk had two more shapes in the
family: a duplicate entry detached the first copy before the duplicate was
seen, then misreported the twin as "not an ArrayBuffer" — the detached buffer
fails the kind test — and the kind check conflated kind with liveness exactly
as the message path's did before Phase 640.

## What changed

1. **The list is validated whole before anything moves** (`src/js/
   BuiltinsObject.cpp`): `validate_transfer_list` asks the kind question
   first (`value_is_array_buffer`, detached included), the duplicate second,
   and liveness third (`array_buffer_is_transferable`), and returns the
   sources. Nothing has detached, so every refusal — bad value, bad list,
   failing getter, duplicate — leaves the sources whole.
2. **The detach waits for the clone**: the `structuredClone` global
   serializes first and detaches the sources only after the clone is whole,
   which is #640's ordering rule on this path's twin. A getter that ran
   during serialization may have detached one itself (both engines answer ok
   there); that transfer is the getter's own doing, so a refused re-transfer
   is not an error.
3. **The `transferred` identity map goes with the old ordering**: a listed
   buffer serializes as the live buffer it still is, so the clone is a copy
   of its bytes either way — Node's answer is a new buffer with those bytes
   too. A listed buffer reachable twice in the graph clones once, through
   the ordinary `seen` map.

## What was measured

- `tests/suites/643-structured-clone-detaches-on-success.cpp` (666 suites):
  the failed-value rollback (source attached, contents intact), a failing
  getter, success detaching (clone live, source detached, views refusing),
  the duplicate refusing whole with its source attached, the kind/liveness
  messages ("a detached ArrayBuffer" where the old walk said "not an
  ArrayBuffer"), the §2.7.5 order, the view riding the one cloned buffer,
  one buffer one clone, and the getter-detaches-its-own shape. Red on the
  old tree: "failed value: the source attached with its contents: wrong
  result".
- Node v22.22.3, probed shape by shape — every answer above is its.
- `make test` 666; js-conformance 1153/1158, dom-conformance 678/678, WPT
  9570/9824 — unchanged.

## Still open

- The refusal wording is the engine's; Node's names its own
  ("Found invalid value in transferList.", "Transfer list contains duplicate
  ArrayBuffer") and the non-iterable list differs in message too (both
  TypeError).
- A `Symbol` is still a `TypeError` here where Node answers DataCloneError
  (this engine cannot carry one at all) — the row's own remaining item.
