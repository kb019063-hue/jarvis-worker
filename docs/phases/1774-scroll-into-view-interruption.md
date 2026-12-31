# Phase 1774 — scrollIntoView interruption and scrollend

## What was wrong

Phase 1373 made `scrollIntoView` align ancestor scrollports and return a
Promise, but its smooth path had one deferred move and one Promise for the
whole request. A later smooth request, an offset setter, or `scrollTo` could
not interrupt that request with `{interrupted:true}`, and no `scrollend` event
was emitted. A single request-wide cancellation also had the wrong nested
behavior: interrupting an inner port cancelled the outer port's move even
though Chromium lets that outer move finish.

## What changed

`src/js/DomElementBindings.cpp` now tracks one pending operation per scrolling
element. Superseding a request or writing an offset cancels only the operation
on that element; queued callbacks observe cancellation and do not perform the
old move. Each ancestor operation has its own result, and the `scrollIntoView`
Promise waits for all of them, resolving `{interrupted:true}` if any was
interrupted while allowing the other ports to finish.

The bounded smooth path still performs one queued jump, not interpolated
frames, and adds no animation clock. Element instant completion resolves before
the queued scroll events; normal element smooth completion resolves after the
scroll events but before `scrollend`. Changed element offset writes and completed
`scrollIntoView` operations emit `scrollend`; an alignment that changes no
position does not emit it. Operation and realm lifetime checks cover queued
moves, completion, and event delivery. For the document viewport, the event
is dispatched at `document` with bubbling, so a window listener sees the
document as its target rather than a separate event targeted at `window`.

The independent fixture `tests/computed/1774-scroll-into-view-interruption.{html,js}`
covers basic, instant, superseded, directly interrupted, unchanged, nested
inner/outer interruption, nearest-container supersession, and same-position
interruption cases. The focused suite pins the Chromium 158 results while
collapsing only consecutive `scroll` events; it does not assert interpolated
frame sequences. A second focused suite,
`tests/suites/1774-scroll-into-view-viewport-events.cpp`, pins the viewport's
stable `document`/`window` event path and result without asserting the
timings of Chromium's viewport Promise reaction.

## Verification

```
make -j2 build/litebird
make -j2 suite SUITE=tests/suites/1774-scroll-into-view-interruption.cpp
make -j2 suite SUITE=tests/suites/1373-scroll-into-view.cpp
make -j2 suite SUITE=tests/suites/1355-a-scroll-offset-moves-what-the-box-holds.cpp
make -j2 suite SUITE=tests/suites/1774-scroll-into-view-viewport-events.cpp
```

Each focused command prints `one_suite: 1 suite(s) passed`. The other scroll
suites for scroll area, sticky positioning, RTL offsets, root scroll area, and
painting also pass. The viewport suite checks
`document:scroll:document,window:scroll:document,document:scrollend:document,window:scrollend:document`
and the non-interrupted result. The independent fixture was run in Litebird and Chromium
`158.0.8127.0`; all eleven reported lines matched after the fixture's stated
consecutive-scroll normalization. GC-stress runs of the fixture and nested
interruption probe also completed without changing their answers.

Two full `make -j2 test` attempts stopped at the unrelated
`getcomputedstyle_with_many_container_rules` wall-clock assertion (262.521 ms
and 264.140 ms against 200 ms); that suite passes alone. A base-engine control
with 1774 excluded failed the same assertion at 309.052 ms, so this is not
claimed as a Phase 1774 regression or as a full-suite pass.

## Still open

This is a bounded asynchronous-boundaries slice, not the whole follow-up task.
Interpolated smooth frames and a shared animation clock remain separate, as do
the older synchronous-smooth and return-value limitations of `scrollTo` and
`scrollBy`. General coalescing of multiple same-task offset writes remains the
existing one-event-per-write behavior rather than a new event-queue rewrite.
Transformed geometry, logical/negative ranges, scroll snap, cross-document
frames, quirks-body propagation, flattened slot ancestry, and the other
geometry boundaries remain in [the follow-up task](../tasks/1373-scroll-into-view-boundaries.md).
Coordinated visual-viewport scrolling and viewport-specific Promise/event
timing remain separate; this slice adds no visual-viewport implementation.
