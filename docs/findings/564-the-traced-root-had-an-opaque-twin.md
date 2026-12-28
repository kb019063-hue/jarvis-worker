# Finding 564 — the traced root had an opaque twin

The collector determines whether a JavaScript cell has an outside owner by
comparing its handle count with references found while tracing the heap.
`js_make_iterator` broke that accounting contract: a caller captured a
`JsValue` inside an opaque `std::function`, then supplied another copy in a
vector that `trace_extra` could enumerate.

For an unreachable array iterator, the receiver had two handles but only one
counted heap reference. It was consequently marked as an external root for one
collection. The iterator itself was reclaimed and released the hidden handle;
only a later collection could reclaim the receiver. Repeated-GC tests therefore
missed the defect.

The repair gives `IteratorState` one root vector and passes that vector to the
step when `next()` runs. Tracing and execution now refer to the same handles.
A weak trace hook enumerates them without extending the state's lifetime.

The general rule is: when native executable state is opaque to the collector,
do not shadow its JavaScript references in a second traceable structure. Store
them once in collector-visible state and let the executable borrow them.
