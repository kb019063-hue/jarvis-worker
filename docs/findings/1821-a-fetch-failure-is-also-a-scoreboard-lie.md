# Finding 1821 — a fetch failure is also a scoreboard lie

**Finding 1821, Phase 1821.** For several landscape scans the
largest single cluster in `language` was `dynamic-import`, 436
failures, and it was read as weather: dynamic import was
"done" (Phase 765) and the cluster's message said so only if
you read it — `Failed to fetch dynamically imported module:
file:///tmp/module-code_FIXTURE.js`. The path in the message
was the runner's own temporary directory. Phase 1777 had moved
each test's script into that directory (rightly: argv could
not hold the corpus), and the blank page it sits beside became
the base every `./x_FIXTURE.js` resolved against. The fixtures
were never copied there, so 270 tests failed before the engine
was asked anything, and the count was filed as an engine gap
in phase after phase.

Two dishonesties rode along. First, misattribution hides its
opposite: among the 437 were real engine defects — module
instantiation errors rejecting with the wrong shape, a
namespace exotic answering `undefined` after `await` — that
could not be seen while every test in the directory failed at
the same fetch. Second, a failure can impersonate a pass:
`module-code/source-phase-import/import-source.js` passed for
spans of scans because the fetch refusal *was* the
non-`SyntaxError` rejection it asserts. Staging the fixtures
beside the test (script, page and modules in one temporary
directory, as test262-harness stages them) makes every one of
those tests reach the engine, and the scoreboard starts
telling the truth in both directions at once: +231 gained,
one false pass lost, net +230, and the residuals named by
their real causes.

The general rule, after finding 1777's: a failure message that
names the harness's own paths, files or limits is the harness
until proved otherwise — read the message before the
cluster, and stage what the harness's own contract (a test
directory, with its fixtures) says a test runs beside.
