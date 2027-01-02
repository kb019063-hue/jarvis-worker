# Test262 scripts run from files, not argv

**Phase 1777, finding 1777.** `run_one` in
`tools/conformance/run_test262.py` now writes the assembled
script (harness + test, exactly as `script()` built it, NULs and
surrogate-escaped bytes round-tripped with
`errors="surrogateescape"`) to a per-test temporary file and
spawns `[binary, blank_page, "--run-script", script_path]`. The
blank page is one shared temp file made lazily under a lock
(`blank_page()`), removed at exit; the per-test script is removed
in a `finally`. The classification below the spawn — timeout,
crash by exit code, negative-test error naming, async completion
— is untouched, as is `script()`'s assembly, including its
`$262`-only-when-asked condition for the host hooks, which is no
longer load-bearing for size but keeps `$262` undefined in tests
that never ask for it.

Measured at the pinned commit `2e58f87d8350`: `annexB` +
`built-ins/RegExp` (2,965 tests) 2,951 pass / 10 fail / **4 skip**
→ **2,955 pass / 10 fail / 0 skip** — the three embedded-NUL
modifier tests and `RGI_Emoji.js` now run and pass. The graded
set is identical at 15,669 of 15,686, no gained, none lost. The
module tests remain the only skips, by design, in the runner's
own count.
