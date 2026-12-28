# Finding 1111: connectivity alone did not imply a browsing context

The computed style's live `StyleState::load` returned an empty block only if
its element was disconnected. An element under a `Document` made without a
window is connected, but that document has no browsing realm; the cascade ran
against its style sheets anyway. `value_of` also supplied computed defaults
even if an empty block was supplied, so both entry points must use the same
predicate. For declarations created in a still-live realm, checking the owner
document on every read preserves live adoption and catches a document left by
its frame. A declaration made by the frame's own now-dead realm retains stale
values; that case remains open in the original task.

Chromium 158's 89-line independent trial moved from 51 differences to 9,
42 repaired and zero lost (`WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird
bash tools/watch/try.sh tests/dom/1111-windowless`, with baseline in
`/tmp/watch/pm/litebird`). The focused `make -j2 suite
SUITE=tests/suites/1111-windowless-computed-style.cpp` passed one suite.
The old frame wrapper's accessors and active computed `cssText` are separate
open tasks, linked from the [phase](../phases/1111-windowless-computed-style.md).
