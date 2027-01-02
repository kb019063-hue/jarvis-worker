# Finding 1813 — the worker-startup flake is not repetition, not CPU starvation, and not reachable here

Status: **open**. The row it belongs to is
[task 1638-worker-startup-fails-after-the-full-suite](../../docs/tasks/1638-worker-startup-fails-after-the-full-suite.md):
`worker_concurrent_startup_nested_and_clean_shutdown` fails at
`wait_for(js, "done === 8")` in a whole `make test` run and passes alone. Phase
1813 (`docs/phases/1813-what-the-worker-startup-flake-is-not.md`) does not
diagnose it. It excludes three explanations and pins the behaviour that must
keep holding while the real cause is found.

## What was measured, on `main` `01681e5`, 1 January 2027

| trial | result |
| :--- | :--- |
| the suite alone, 20 processes | 20 passed |
| the suite alone with four spinners on the two cores | 15 passed |
| the suite's eight-worker pattern repeated in one process, 40 rounds | 40 passed, 5.6 s in all |
| the whole binary, three attempts | stopped at suite 1,033 (twice, container-rule timing) and suite 422 (once, out of memory) |

## What it means

- **Not repetition.** Forty rounds in one process, each with a fresh
  `JsInterpreter`, is the natural first suspect — a `thread_local`, a static
  registry, a worker slot or an owner-loop state that the previous round leaves
  changed. None of them lost a message. Either the leak that the full run
  triggers is not in the worker path this pattern exercises, or it needs the
  other 1,000 suites to reach it.
- **Not CPU starvation.** Four spinners on two cores left the suite passing.
  The row's `done === 8` is not a five-second budget being eaten by a busy
  machine; the section takes 0.1 s alone against a 5 s limit.
- **Not reachable in this sandbox.** The whole run stops first at the suite
  [the container-rule timing row](../../docs/tasks/1638-container-rule-timing-exceeds-budget-late-in-unit-ci.md)
  records — `taken <= allowed`, 221 ms and 259 ms against 200 at a scale of 1,
  whose control reads 2.3 ms and so cannot absorb the load of the 1,032 suites
  before it — and a third attempt was killed by the kernel at suite 422. The
  worker suite is 24 places past that assertion, so no whole run here ever ran
  it. That is a fact about the environment, not about the bug: the row's own
  measurements came from two `make -j2 test` attempts that did reach it.

## What would settle it

A machine where the whole run survives, or a harness that can say "run these
suites and not those" — today the only lever is `LITEBIRD_SUITE_CUTS`, which
runs from a named suite *to the end*, so every stretch that starts early enough
to carry the load also carries the container-rule assertion. Counting the
suites a run has done, and letting a run skip one by name, is harness work in
`tests/test_suite.cpp` — free of any claim on 1 January 2027 — and it is the
piece of this row that is worth doing before the next attempt at the cause.

## What is now guarded

`tests/suites/1813-eight-workers-start-and-close-repeatedly.cpp`: eight rounds,
eight workers each, `done === 8` and `sum === 36` in every round, 0.4 s. If a
change to worker startup, teardown or the owner loop ever loses a message, this
fails in a tenth of the time the row's own suite takes.
