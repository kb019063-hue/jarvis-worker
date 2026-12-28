# Finding 642 — transfers detached before the graph was safe

## What was wrong

Same-agent `structuredClone` moved each transfer-list ArrayBuffer before
validating the rest of the list and before serializing its value graph.
Errors left sources detached, graph getters observed premature detachment,
and views of transferred buffers could not be cloned. ArrayBuffer transfer
also discarded resizability, and the clone read a shadowable view `buffer`
property rather than its native backing-buffer identity.

## What changed

Phase 642 reserves destination buffer identities after Web IDL list
conversion and HTML kind/duplicate validation, serializes the graph, then
moves the sources' final storage in list order. Native bridge filling keeps
existing destination aliases/views and preserves transferred resize slots.
DataView auto length and native backing identity are restored. No message
packet format/transfer implementation or public buffer transfer method was
changed.

This is not a blanket atomicity guarantee: if a graph getter detaches a later
source, HTML's post-serialization sequential transfer phase can fail after
an earlier transfer completed. Getter/iterator side effects remain visible.

## How it was verified

The standalone
`tests/suites/642-structured-clone-delayed-transfers.cpp` has **64 checks**
agreeing with independent Node v22.22.3, plus **four checks** following pinned
HTML where that Node version disagrees. The saved base fails **50/64** of
the Node group; the repaired engine passes **64/64 and 4/4**. Both the pinned
contract and the disagreements, exact focused commands and broader results
are documented in
[Phase 642](../phases/642-structured-clone-delayed-transfers.md).

**Since 642:** Phase 670 moved the three late-validation pins (detached unused
entry, later detached entry, getter detaching its own source) to Node v22.22.3's
early preflight, on the person's word and the open clause of the row this task
came from; the fixed-view-slots check stays pinned. See
`docs/findings/670-a-failed-clone-left-its-transfer-sources-detached.md`.

## Still open

[Non-transfer clone resizability](../tasks/642-non-transferred-clone-buffers-lose-resizability.md)
is a separate pre-existing defect: this repair restores transferred-buffer
slots, not the other buffer-copy path. Unsupported transferable types,
message ports/realms, general clone types and exception wording are separate.
