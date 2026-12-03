# Phase 670 — structuredClone validates before it reads, and a failed clone keeps its sources

`structuredClone(value, { transfer: [...] })` refused its list in the wrong
place and, when a call failed, left part of it done. The list was validated for
kind and duplicates but not for liveness; liveness was answered only at detach
time, after the value had been read; and the detach ran one source at a time,
so a list whose second entry died left the first one detached — an operation
that failed, with a side effect. Node v22.22.3 answers every failure with every
source still attached, and answers the three list refusals in its own words.

The fix is finding 640's ordering rule applied to the twin: **validate the list
— kind first, liveness second, duplicate third — serialize the value, and
detach only when the clone is whole.** Nothing rolls back, because nothing has
happened yet.

## What changed

- `src/js/BuiltinsObject.cpp`
  - `reserve_transfer_buffers` now asks `array_buffer_is_transferable` after
    the kind question and before the duplicate question, so a detached entry is
    refused before the graph is read; the three refusals answer in Node's words
    — `Found invalid value in transferList.`, `Cannot transfer object of
    unsupported type.`, `Transfer list contains duplicate ArrayBuffer` — through
    a new `throw_data_clone_plain` that carries no " could not be cloned."
    suffix, because they name the list, not the value.
  - `finish_transfer_buffers` became `detach_transfer_buffers`: the clone is
    whole and the list validated, so nothing there can fail on a live source,
    and a failed call has left every source attached. A getter in the graph may
    have detached its own source mid-clone; Node answers that a no-op and
    nothing else (measured: the outer clone succeeds), so a detached source is
    skipped rather than refused.
- `tests/suites/640-message-transfer-lists-hand-buffers-over.cpp`: its wording
  assertions pinned the engine's words on the message path; they follow Node's
  now, as the oracle has them. Nothing else in the tree pinned them, and
  642's attach-on-failure checks already held the shape this change keeps.
- `src/js/JsOps.cpp`: the message path's three reasons were structuredClone's
  own words by Phase 640's hand, "whose message-wording clause stays its own
  open item" — the comment said so. They are now Node's words too, so both
  paths answer alike, as Node's two sinks do.

## Measured, not remembered

Every expectation is Node v22.22.3's, probed in the sandbox:

| case | Node v22.22.3 | before | after |
| --- | --- | --- | --- |
| `{}` in the list, getter in the graph | `Found invalid value in transferList.`, getter never ran | engine's words, suffix and all | Node's words, getter never ran |
| detached second entry, getter in the graph | `Cannot transfer object of unsupported type.`, first source attached, getter never ran | liveness answered only at detach, engine's words | as Node, before the read |
| `[ab, ab]` attached | `Transfer list contains duplicate ArrayBuffer`, attached | engine's words | Node's words |
| `[b, b]` detached | the liveness refusal, not the duplicate's | — | as Node |
| invalid list and unsupported value together | the list refusal, getter never ran | as Node already (§2.7.5's order) | unchanged |
| function in the graph | `function(){} could not be cloned.`, source attached | `a function could not be cloned.`, attached | unchanged — rowed below |
| Symbol in the graph | `Symbol() could not be cloned.`, source attached | as Node already | unchanged |
| getter detaches its own source mid-clone | the clone succeeds | threw | as Node |
| whole clone | sources detached, bytes moved | as it is | unchanged |

The suite is `tests/suites/670-failed-structured-clone-keeps-its-sources-attached.cpp`,
11 checks: eight fail on `main` at `fbbad18`, and the three that pass there
record what was already right (the whole clone, the Symbol, the list-beats-graph
order).

## The fork 642 pinned, and the person's word

Suite 642's last four checks follow pinned HTML 30f7046075a1 where Node
v22.22.3 differs: late detached-entry validation, no rollback of a completed
transfer, and a sequential failure when a getter detaches a listed source. Row
13's open clause sides with Node and finding 640 ("Node keeps them attached"),
so this change flips those three edges to the early preflight. The person,
asked which of the two documents governs, said to take the recommendation:
Node's — because it is V8's, and therefore the real browsers', and because an
operation that fails with a source detached is the side effect §1 of finding
640 rules out. The three checks in `tests/suites/642-structured-clone-delayed-transfers.cpp`
are updated with the reasoning in their comment, and finding 642's doc says so.
The fourth pinned check — fixed views made out of bounds by a later getter — is
not in the fork and stays.

## Left open, and rowed

`postMessage`'s serialization refusal is wrapped — `Failed to execute
'postMessage' on 'MessagePort': …` — where Node's is the plain string (the
wrapping is right for the DOM-level refusals like a bad target origin, wrong
for the serializer's). Phase 670 swapped the reasons inside the wrap and left
the wrap itself: a row of its own, `docs/tasks/670-a-postmessage-serialization-refusal-is-wrapped-where-nodes-is-plain.md`.

The clone's description of a function is the second row: the engine answers
`a function could not be cloned.` where Node answers `function(){} could not be
cloned.` — Node's is V8's description of the function, and the engine's
`Function.prototype.toString` formats differently (`function () {}`) and
synthesises without the body, so matching it needs retained source or a
V8-shaped description, which is its own piece of work
(`docs/tasks/670-a-clone-refusal-quotes-the-engine-s-description-of-a-function.md`).
The Symbol already matches (`Symbol()` both). The per-entry check order in
`JsOps.cpp` (duplicate before liveness) cannot differ from Node's in any
reachable case — a dead entry is refused at its own position before a later
duplicate of it can be seen — so it stays.