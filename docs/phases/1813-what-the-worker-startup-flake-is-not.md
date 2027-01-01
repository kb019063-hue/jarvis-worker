# Phase 1813: what the worker-startup flake is not

The row is
[task 1638](../../docs/tasks/1638-worker-startup-fails-after-the-full-suite.md):
`worker_concurrent_startup_nested_and_clean_shutdown` stops at
`wait_for(js, "done === 8")` in a whole `make test` run, passes alone, and no
cause was found. This phase does not find one either — it takes the row's
ground away from three explanations and pins the part that holds, and it says
plainly that the row is still open.

## What was measured

In an exclusive 2-core, 3.9 GiB sandbox on 1 January 2027, on `main`
`01681e5`:

| trial | result |
| :--- | :--- |
| the suite alone, 20 times, each a process of its own (`tools/ci/one_suite.py`) | 20 of 20 passed, about 0.1 s each |
| the same, with four spinners saturating both cores | 15 of 15 passed |
| eight workers started, posting and closing, round after round in **one** process (the new suite; 40 rounds in the probe, 8 in the suite) | 40 of 40 rounds reached `done === 8`, `sum === 36` |
| the whole `build/test_suite`, three attempts | never reached the suite: two stopped at suite 1,033 of 1,434 on the container-rule timing assertion, one died of memory at suite 422 |

The timing assertion is the row beside this one,
[task 1638-container-rule-timing](../../docs/tasks/1638-container-rule-timing-exceeds-budget-late-in-unit-ci.md):

```
container rules: 32 calls with 2 rules took 221.429 ms of 200 allowed (scale 1, control 2.27801 ms)
tests/suites/906-getcomputedstyle-with-many-container-rules.cpp:433: Assertion `taken <= allowed' failed.
```

and on a second full run 259.111 ms of the same 200 (control 2.36841 ms). That
suite sits at place 1,033 of the 1,434 the binary runs, and the worker suite
this row is about is 24 places further on, in the list `main()` runs after the
suites that are files of their own. A run that stops there cannot say anything
about the suite behind it. The third attempt reached suite 422 and was killed
by the kernel (`EXIT 137`) inside `json_parses_a_million_levels_of_nesting`,
which is the same memory ceiling this sandbox has met before.

## What the three trials rule out

- **Repetition.** Forty rounds of the exact pattern in one process, each with a
  fresh `JsInterpreter` and the same eight data-URL workers, lost no message and
  finished in 5.6 s in all. So the pattern does not decay by being run again:
  a stale owner-loop state, a worker slot left occupied by the round before, or
  a heap outliving its interpreter would have shown up here.
- **CPU starvation.** Five seconds is not what goes missing when the two cores
  are busy: four spinners on two cores left the suite passing 15 of 15. The
  row's failure is not "the machine was slow for five seconds".
- **The suite's own timeout being near its work.** The whole first section
  takes about 0.1 s alone; the limit is 50 times that.

## What it does not rule out, and why the row stays open

Everything that is a property of the *process's history* rather than of the
pattern: a global that some earlier suite leaves changed — the default
`EventLoop`'s pending work, the JS heap's growth, a static registry, a
`thread_local`, or the `std::atexit` path — cannot be excluded by trials that
all start from a process which has run nothing. That is exactly what the whole
run would test, and the whole run could not be taken past suite 1,033 here.

The reproduction therefore remains unavailable *in this sandbox* rather than
disproved: with 1,434 suites and two rows of CI's own that fail here
(the container-rule timing assertion, and the memory a deep-JSON suite asks
for), the harness never gets to the suite in question. Whoever takes the row
next needs either a machine where the whole run survives — the row's own
measurements came from two `make -j2 test` attempts that did reach it — or the
counted work of a stretch that excludes the container-rule suite, which the
harness has no way to say today.

## What the tree gains

`tests/suites/1813-eight-workers-start-and-close-repeatedly.cpp`: eight rounds
of eight workers started at once, each posting its number and closing itself,
each round in a fresh interpreter, `done === 8` and `sum === 36` every time, in
0.4 s. It is the pin the row did not have — a worker-startup regression that
loses one message now fails a suite that costs a fraction of a second.

No engine source changed. Nothing here makes the row's failure less likely; it
makes three of its possible causes measurable and one part of its behaviour
guarded.
