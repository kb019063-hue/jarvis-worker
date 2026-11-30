# Finding 645 — the `MappedArguments` cycle was already collected

Status: **resolved** (the leak was not present on `main`). Phase 645,
`docs/phases/645-mapped-arguments-environment.md`.

## The finding

Row 19 described a leak that no longer happens. Under the collector as it stands,
a sloppy direct-`eval` function's `arguments` object and its environment are
reclaimed together. `MappedArguments::trace` counts the environment edge, so the
strong `shared_ptr` is an internal reference and not a root.

## Why the row was still open

The row's note tied its closing to a condition: the 586 suite had worked around the
cycle with `is_method`, and the note said to keep that until `MappedArguments`
took part in GC tracing. The tracing landed, and the workaround was removed, but
nothing wrote down that the condition had been met. The row was left open with its
original measurement, which was taken before the tracing existed.

## Why nothing noticed

The churn test in `tests/test_suite.cpp` only checks that some collection runs,
and it passes whether or not the cycle is collected. No test counted cells after a
collection for the `arguments` shape.

## The fix

None to the engine. The regression suite (645) now counts cells for eight shapes,
and it fails when `MappedArguments::trace` stops counting its environment edge.
