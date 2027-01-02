# Dynamic-import test262 tests fail on a fixture the runner never stages

**The test262 runner never stages a test's `*_FIXTURE.js` modules
beside the test, so every `language/expressions/dynamic-import`
test that imports one fails on the fetch, not on the language.**
`run_one` writes the assembled script to a temporary file and runs
it under `--run-script` against one shared blank page, also in the
temporary directory (Phase 1777's delivery). A test's
`import('./module-code_FIXTURE.js')` therefore resolves against
`file:///tmp/` and is refused — `Failed to fetch dynamically
imported module: file:///tmp/module-code_FIXTURE.js` — where the
fixture sits in the corpus beside the test that names it. Measured
on the pinned suite (2e58f87d8350) at this base: 270 of the 437
dynamic-import failures are that fetch refusal, and the rest are
mostly the `import.defer`/`import source` proposals this engine
does not parse, plus module-instantiation wordings the missing
fetch turns into the wrong error kind. The engine's own dynamic
import is not in question — Phase 765's suites pass against real
pages; the runner (Phase 1777) moved the script into a temporary
directory and left the test's directory behind. The fix stages
the test: the assembled script, the blank page and copies of the
test directory's `*_FIXTURE.js` files in one temporary directory
per test that has fixtures, so `./x_FIXTURE.js` resolves where
test262-harness resolves it.

**Done in Phase 1821** ([phase](../phases/1821-the-test262-runner-stages-a-tests-fixtures-beside-it.md),
[finding](../findings/1821-a-fetch-failure-is-also-a-scoreboard-lie.md)):
`run_one` stages script, blank page and the test directory's
`*_FIXTURE.js` copies in one temporary directory
(`fixtures_beside`). Measured: the directory 530 → 761 of 967,
`language` +231 with none lost (one false pass unmasked, net
+230), `built-ins` identical.

**Still open:** the `import.defer` and `import source` proposal
tests (their SyntaxErrors stay until the proposals land, another
task); the engine shapes the staging unmasked —
instantiation-error rejections, the namespace exotic after
`await`/`then`, import attributes — rowed in
[1821-dynamic-import-shapes-the-staging-unmasked.md](1821-dynamic-import-shapes-the-staging-unmasked.md).

## Files

`tools/conformance/run_test262.py` (the staging in `run_one`),
`docs/metrics.json` (the whole-suite figure re-measured)

## Described in

Phase 1777 (the file delivery this staging completes),
Phase 765 (dynamic import), ECMA-262 §15.2 ImportCall (the
referrer is the running script's realm's document — here, the
staged page).

## Note

Phase and finding are this pull request's number (1821), as
Phase 1777's runner delivery was a phase with a finding and no
engine suite. Tests whose directory holds no fixture keep the
present one-page fast path; staging is per test directory,
cached, and cleaned up with the script file.
