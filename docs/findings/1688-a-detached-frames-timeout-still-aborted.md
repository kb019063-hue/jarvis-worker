# Finding 1688: The timeout asked whether the realm lived, not whether the document did

`AbortSignal.timeout()` guards its timer on `realm->alive`, which answers a
question about the JavaScript realm and not about the document behind it. A
frame removed from the window's tree keeps its realm standing — deliberately,
so that a script holding one of its objects does not see it torn out from
under it — so the timer ran, the signal aborted, and an `abort` event reached
listeners in a document the page had already let go of.

Browsers do not do this. HTML stops a document's tasks when the document stops
being fully active, and `dom/abort`'s own test says so in ten lines: make the
signal in the iframe, remove the iframe, and ten milliseconds later the signal
is still un-aborted. The engine answered `aborted=true` and fired the event.

**Why it lasted.** The predicate was already in the tree: Phase 1498 added
`document_is_detached_frame()` for the "a removed frame's document" rows and
it had no caller on the timer path. The two questions — "is the realm alive?"
and "is the document still in the window?" — read as the same question in the
code, and the vendored suite listed the subtest with a reason that named the
difference rather than a defect: *"the timer guards on `realm->alive` and a
detached document is not a dead realm."*

**What the fix is not.** It is not "stop every timer of a detached document",
which is the larger rule the same family's neighbours want, and it is not the
`AbortSignal.any()` half of the same row (#1681). It is the one timer
`abort-signal-timeout.html` asks about, and the measurement is one subtest:
`dom/abort` 35 → 36 of 37, the suite 19,863 → 19,864 of 20,837.

Phase [1688](../phases/1688-a-detached-frames-timeout-does-not-abort.md)
closes it.
