# Phase 970 — `transition-behavior` in CSSOM

Phase 962 found that `transition: all 1s` exposed four longhands here and
five in Chromium 158 and jsdom 31. The missing one was `transition-behavior`;
`transition: all 1s allow-discrete` was rejected.

## Change and boundaries

CSSOM recognizes the longhand, validates its comma-separated `normal` and
`allow-discrete` keywords, supplies the `normal` initial value and expands a
single transition shorthand into five longhands. It serializes a non-default
behavior last, recognizes both orders, resets it on a later shorthand, and
handles CSS-wide keywords through the existing cascade. Negative delay and
zero-duration serialization were measured too. Existing CSSOM behavior for
`var()` and the execution of transitions are not changed.

The keyword ambiguity matters: Chromium says `allow-discrete normal` is
property `normal` with behavior `allow-discrete`, while `normal allow-discrete`
is property `allow-discrete` with behavior `normal`. They are not two behavior
keywords. A CSS-wide keyword mixed with other tokens is refused. Obvious bad
property tokens and bad `steps()`/`cubic-bezier()` functions are also refused
instead of setting the new longhand on a malformed shorthand. This is not a
complete transition grammar or math-expression validator.

Multi-layer transition shorthands are still refused; lists of longhands cannot
be recomposed to a shorthand. The task remains open. This change does not
implement animation of discrete properties or alter the layout resolver.

## Verification

* `make suite SUITE=tests/suites/970-transition-behavior.cpp`: one suite,
  including stylesheet and inline values, global keywords, reset, invalid
  inputs, longhand lists and inheritance.
* `make diff-declarations`: 200 cases, 5,937 graded, 188 excluded, zero
  unanswered or refusals. The ledger falls from 19 to 7: exactly twelve
  `length` answers healed, none newly disagree. Its mutation control passes.
* `make diff-style-api`, `make diff-computed`, `make diff-rules`, and
  `make diff-refusals` retain their exact ledgers.
* A separate 614-line Cartesian trial of single-token pairs, valid and invalid
  longhands, stylesheet rules and inheritance is in
  `tests/computed/970-transition-behavior.{html,js}`. In Chromium 158 it went
  from 268 differences to zero, **zero lost**. The jsdom comparison went from
  348/614 lines matching to 599/614; the remaining 15 are differences between
  jsdom and Chromium, including ambiguous `normal` serialization. Reproduce
  with `tools/conformance/compare_with_jsdom.py` and with `tools/watch/try.sh`
  using a fresh main binary at `$WATCH_STATE/pm/litebird`.
* A further 297-line browser trial of timing functions, identifiers and invalid
  inputs went from 184 differences to 24, **zero lost**; the remaining cases
  include `linear()` and timing-function formatting. A 54-line trial of
  keyword ambiguity and list overrides had 43 healed, none lost; its two
  remaining differences are multi-layer shorthand serialization.
