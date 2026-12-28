# Finding 640 — the detach waits for the packet

Phase 640. Status: **fixed for the message path here; the structuredClone twin
was recorded and is fixed in Phase 670 (finding 670) — #639 merged for the
array graph and left this open.**

## 1. An operation that fails must not have side effects

`structuredClone(value, { transfer: [ab] })` and `postMessage(value, [ab])`
are the same operation — SerializeWithTransfer with two different sinks — and
Node v22.22.3 answers both the same way when they fail: the DataCloneError
propagates and **the source stays attached** (`ab.byteLength` is still 4).
This engine's structuredClone detached first (its `transfer_buffers` runs
before the value is read), so a failed clone left the source detached: an
operation that failed, with a side effect — the caller's buffer gone and the
error saying nothing about it. The message path inherited the same shape by
refusing whole.

The fix is an ordering rule: **validate the list, serialize the value, and
detach only when the packet is whole.** Validation errors come before value
errors (§2.7.5's order, and Node confirms: `postMessage(Symbol(), [{}])`
names the transfer list, not the Symbol); the detach comes after everything
that can fail. Nothing rolls back, because nothing has happened yet.

## 2. Two questions a list entry answers in order

`buffer_view_info` — the writer's kind discriminator — says nothing about a
detached buffer, so validating "is this an ArrayBuffer" with it made a
detached buffer's refusal read "a transferable that is not an ArrayBuffer",
the same message a plain object gets. The kind question (is this an
ArrayBuffer at all — detached included, the buffer-holder test) comes first;
the liveness question (not detached, not immutable) comes second. Two
predicates, two messages, and the caller's error names what is actually
wrong.

## 3. The wire owes the transfer nothing

The packet a transfer produces is byte-identical to the packet without one —
the bytes are read from the live source and the reader materializes a live
buffer — so the reader needed no change and a view over a transferred buffer
arrives over the one moved buffer for free. The whole feature is an order on
the writer's side: ask the list, write the packet, detach the sources. The
transfer is not a new kind of record; it is a permission to stop sharing.
