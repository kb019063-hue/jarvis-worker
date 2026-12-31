# Phase 1688: A detached frame's `AbortSignal.timeout()` stops when the frame is gone

The second half of
[task 1616](../tasks/1616-what-the-dom-abort-family-reveals.md), the row
`dom/abort` left open when Phase 1616 vendored the family —
[finding 1688](../findings/1688-a-detached-frames-timeout-still-aborted.md).
The other half, `AbortSignal.any()` linked to the composite rather than to the
signals it was handed, is #1681's and is untouched here; the two rules are
independent and either one alone leaves its subtest red, which is what makes
them two rows of work rather than one.

## What was wrong

`AbortSignal.timeout(delay)` starts a one-shot timer on the calling realm's
event loop, and the callback it runs began with one question:

```cpp
EventLoop::default_loop().set_timeout([realm, signal]() {
    if (!realm->alive) return;
    signal_abort(*realm, signal, make_dom_exception(*realm, "TimeoutError", "signal timed out"));
}, …);
```

`realm->alive` is true of a document a frame has let go of: removing an
`<iframe>` from the tree leaves its realm standing. HTML's rule is about the
*document* and not the realm — a document that is no longer fully active runs
none of its tasks — so the signal aborted after its frame was gone. On the
vendored copy of web-platform-tests that is one subtest,
`dom/abort/abort-signal-timeout.html`'s `detached-frame-timer-runs`:

```js
const signal = iframe.contentWindow.AbortSignal.timeout(5);
iframe.remove();
// 10 ms later the browser's signal is still not aborted; this engine's was
```

Reproduced without the harness, on the tree before the change:

```bash
build/litebird --run-script /tmp/detach.js /tmp/detach.html   # aborted=true event=true
```

## The mend

Phase 1498 wrote the predicate this boundary needed and did not have a caller
for: `document_is_detached_frame(document)` is true of a document whose realm
stands and is alive but which `browsing_realm_of` answers null for — a removed
frame's retained document, and nothing else. The timer asks it before it
aborts:

```cpp
if (!realm->alive) return;
if (realm->document && document_is_detached_frame(*realm->document)) return;
signal_abort(*realm, signal, make_dom_exception(*realm, "TimeoutError", "signal timed out"));
```

One timer is what this phase stops. The rest of the boundary — every other
task a detached document's loop still runs, which the two "a removed frame's …"
rows want — is left where it was, and this change neither closes nor claims it.

## Measured

**The family.** 29 December 2026, `python3 tools/conformance/run_wpt.py
--filter dom/abort --binary build/litebird`:

| | before | after |
| :--- | :--- | :--- |
| `dom/abort` subtests | 35 / 37 | **36 / 37** |
| `abort-signal-timeout.html` | 0 / 1 | **1 / 1** |
| listed failures in the family | 2 | **1** (`abort-any-not-flattened`, #1681's) |

The runner now prints nothing under "listed as failing and passes" for the
family, and the row is off `tests/wpt/expected-failures.txt` in the same
commit, which is what that file asks for: 910 lines → 909.

**The whole suite.** `make wpt` on this tree reads **19,864 of 20,837 subtests
in 513 files, 973 listed, 0 fail and are not listed** (19,863 and 974 before),
and `WPT_FLOOR` moved with it (19863 → 19864) by `make metrics`, not by hand.

**The engine's own level.** `tests/suites/1688-a-detached-frames-timeout-does-not-abort.cpp`
holds three signals: one made in a frame that is then removed, one made in a
frame that stays, and one made in the page. It asserts
`false|true|true|true|stays,top` — the detached frame's signal un-aborted, with
no reason and no `abort` event, and the other two doing what they did — so the
guard is the frame's detachment and not the timer. The suite fails on the tree
without the two lines above.

```bash
make -j2 suite SUITE=tests/suites/1688-a-detached-frames-timeout-does-not-abort.cpp
make test
```

**What the full run found in the suite itself.** The first cut of
`tests/suites/1688-…` drove its timers with
`EventLoop::default_loop().run_until_idle(5s)`, which is how
`tests/suites/285-aggregate-error.cpp` does it. `run_until_idle` *skips* the
time it waits — `skip_time` moves `m_clock_skew`, and `set_timeout` schedules
against `steady_clock::now() + m_clock_skew + delay` — and nothing puts the
skew back. That leaves the loop 50 ms ahead of the wall for every suite after
it, and `make test` then fails in `event_loop_and_timers`, the one suite with
no margin: it schedules a 10 ms timer and ticks at the wall's `now + 20 ms`.
The suite drives the loop with one `tick(now + 60 ms)` instead, which runs
every due timer and moves no clock, and the whole run is green. A skew of a few
milliseconds — what `285` leaves — is inside that margin, which is why this had
not shown before.

**Why this is the browser's answer and not a convenience.** HTML's "fully
active" is the boundary the test names, and the same boundary is already
written down twice in this repository: Phase 1182's `browsing_realm_of` answers
null for a detached document, and Phase 1498's predicate names it. Chromium
158.0.8127.0 passes the subtest; the vendored harness compares the engine to
the test, not to a hand-written expectation.

**Sent back, and what the mend was.** The watch of 30 December 03:36 sent this
pull request back at head `1f237fb` for an *in-lot* conflict: the four ledger
files it writes — `Makefile`'s `WPT_FLOOR`, `README.md`'s `web-platform-tests`
row, `docs/metrics.json` and `tests/wpt/README.md` — are the four every
`dom/*` phase writes, and the lot's earlier members write them too. The mend
was `main`, not the numbers: `main` had moved to `ffb8c8f10` (139 commits,
`README.md`'s unit-suite count 1421 → 1430), the merge was clean, and every
figure was measured again on the merged tree rather than carried over —
`dom/abort` 36 of 37, `abort-signal-timeout.html` passing, `make wpt`
19,864 / 20,837 with 973 listed and 0 unlisted, so `WPT_FLOOR` stays 19864
and `docs/metrics.json` did not move. `check_numbers`, `check_docs`,
`check_suites` and `check_rows` pass on the merged tree.
