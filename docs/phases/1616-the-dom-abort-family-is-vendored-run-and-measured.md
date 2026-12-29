# Phase 1616: the `dom/abort` family is vendored, run and measured

The eighth family of `tests/wpt` (task [1440](../tasks/1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md),
"the next family, and the one after that"): `dom/abort/`, the tests browsers
share for `AbortController` and `AbortSignal`. Taken at the pin the copy
already stands on — `web-platform-tests/wpt`
`9af3c02fff5c848c059e5377c911b5480f4da2b1` (28 December 2026) — so the pin did
not move and no existing file changed a byte.

## What was vendored, and what was not

Seven files, each checked against its Git blob id before it is written and
after: `git hash-object` of the copy on disk is the id upstream has, all seven,
so `verify_copy()` has nothing to complain about and the manifest records no
exception.

| file | what it asks |
| :--- | :--- |
| `AbortSignal.any.js` | `AbortSignal.abort()` returns an aborted signal that never fires `abort` |
| `abort-signal-any.any.js` | + `resources/abort-signal-any-tests.js` (14 tests): the combinator — one source, many, an aborted source, `reason` forwarding, the order the events fire, a signal that dies before its dependents |
| `abort-signal-timeout.html` | a timeout signal made inside an `<iframe>` must not abort once the frame is removed |
| `event.any.js` | 16 tests: synchronous dispatch, `reason`, `onabort` added after `abort()`, a listener removed by its own handler, `throwIfAborted`, an aborted signal's `addEventListener` with `signal:` |
| `reason-constructor.html` | `new AbortController().abort(new DOMException(...))` keeps the reason it was given |
| `timeout.any.js` | `AbortSignal.timeout()` is not aborted at once, aborts with `TimeoutError`, and re-arms |

Two things in the upstream directory were deliberately left where they are.
`WEB_FEATURES.yml` is wptrunner metadata, not a test, and nothing loads it.
`abort-signal-any-crash.html` asks for `/common/gc.js` and ends by removing the
`test-wait` class: it is a "must not crash" page whose pass condition is a
garbage collector and a harness wait state, neither of which this runner
implements, so it would report nothing and a listing cannot hold a subtest that
is never written — the same reason Phase 1440 took four files out of
`dom/events` again. `dom/abort/crashtests/` is left for the same reason.

## What it measured

`python3 tools/conformance/run_wpt.py --filter dom/abort` on this tree:

```
   dom/abort/AbortSignal.any.js            2/2
 * dom/abort/abort-signal-any.any.js      13/14
 * dom/abort/abort-signal-timeout.html     0/1
   dom/abort/event.any.js                 16/16
   dom/abort/reason-constructor.html       1/1
   dom/abort/timeout.any.js                3/3
```

**35 of 37 subtests pass in 6 files.** The whole lane,
`make wpt`: **19,770 of 20,837 subtests in 513 files, 1,067 listed, 0 failing
and not listed, the copy 1 day old.** `WPT_FLOOR` 19,735 → 19,770, and
`docs/metrics.json` with it, so `README.md`'s row reads the new figures.

No engine file is in this pull request. The two failures are not the kind that
can be written off in passing — each is one rule the engine does not have — so
the two went out as a row of their own ([task
1616](../tasks/1616-what-the-dom-abort-family-reveals.md), [finding
1616](../findings/1616-a-composite-signal-was-linked-to-the-composite.md)), and
both are listed with the word that names it: `abort-any-not-flattened`,
`detached-frame-timer-runs`. `tests/wpt/README.md` says what each word means.

## The mend: #1598 landed first, and the four files were re-measured

Junco built the lot of 15 on main `f9b0914` at 10:16 UTC, found that #1616 content-conflicts
in `Makefile`, `README.md`, `docs/metrics.json` and `tests/wpt/README.md` with #1598 ahead of it
— the only other member editing all four — landed #1598 first and sent #1616 back to be mended.
`git merge origin/main` again, main's side taken in those four, this phase's changes re-applied
on top, engine rebuilt, and the lane re-measured on the merged tree:

```
Web Platform Tests: 19863/20837 subtests pass in 513 files; 974 fail as listed, 0 fail and are not listed
```

**19,863 / 20,837 in 513 files**, which is main's 19,828 / 20,800 in 507 files plus this
family's 35 passes, 37 subtests, 6 files and 2 listed rows and nothing else: the lot that
landed in between — #1598's UTS #46 tables and twelve other merges — moved no row of
`dom/abort` and did not disturb the two that are listed. `WPT_FLOOR` therefore reads
19,828 → 19,863 rather than the 19,735 → 19,770 first written here, and README's history
clause says `19,828 before the dom/abort family of Phase 1616`.

## What is still open

The row this phase filed, with both defects in it. The family's other 35
subtests are green, and
the third `.any.js` global — `dedicatedworker`, which every file here declares
besides `window` — is still refused by the runner, which has no worker global:
the family runs in the window and its worker half is unmeasured, as it is for
`dom/events`.
