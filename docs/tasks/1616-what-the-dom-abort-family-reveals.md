# The `dom/abort` family lists two defects now that it is vendored

Phase 1616 vendored `dom/abort` — 6 tests and the resource they load, at the pin
the copy stands on — and 35 of its 37 subtests pass at first run. Two do not, and
each is one rule the engine does not have rather than a rule it gets wrong. Take
either half alone; the other stays listed.

**1. `AbortSignal.any()` links to the composite, not to its origin** — one
subtest, listed as `abort-any-not-flattened`. DOM builds a **native signal list**
first (a dependent source is replaced by the signals it depends on) and the
engine adds its algorithm to the signal it was handed; separately, `signal_abort`
runs a signal's abort algorithms before it fires the signal's own `abort` event,
where the standard's steps fire first and run after. The five listeners answer
`41230` where the standard answers `01234`, and **either rule alone still fails**
— [finding 1616](../findings/1616-a-composite-signal-was-linked-to-the-composite.md)
walks the order and gives the two wrong answers (`01423`, `12340`).

**2. A detached frame's `AbortSignal.timeout()` still aborts** — ~~one subtest~~
**done in Phase 1688**: the timer asks `document_is_detached_frame()` before it aborts, so a
signal made in a frame that is then removed never fires
([phase](../phases/1688-a-detached-frames-timeout-does-not-abort.md),
[finding](../findings/1688-a-detached-frames-timeout-still-aborted.md)); the family is 36 of 37
and the listing is one row shorter. As it stood: one subtest,
listed as `detached-frame-timer-runs`. `timeout` guards its timer on
`realm->alive`, and a document removed from the window's tree is not a dead realm.
The boundary the two "a removed frame's …" rows want is the same one: stop running
a detached document's tasks.

**Still open:** the `AbortSignal.any()` half only (Phase 1688 mended the other; #1681 has it).
`python3 tools/conformance/run_wpt.py --filter dom/abort`
prints them in seconds; each unlists its row when fixed, and `tests/wpt/README.md`
retires the word with it.

## Files

`src/js/DomEventBindings.cpp` (`signal_abort`, `setup_abort_signal`'s `any` and
`timeout`), `src/js/EventLoop.cpp`, `include/litebird/js/EventLoop.hpp`,
`tests/wpt/expected-failures.txt`, `tests/wpt/README.md`.

## Described in

[phase 1616](../phases/1616-the-dom-abort-family-is-vendored-run-and-measured.md),
[finding 1616](../findings/1616-a-composite-signal-was-linked-to-the-composite.md),
[task 1440](1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md).

## Note

#1515 (Redstart) names `src/js/DomEventBindings.cpp` for the fully-active rule:
different functions of one file, so whoever lands second merges `main`.
