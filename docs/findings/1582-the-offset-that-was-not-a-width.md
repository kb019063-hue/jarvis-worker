# Finding 1582 — the offset that was not a width

## What was asked

Phase 1552's own landing, and Virel's trial of that pull request against `main`,
asked it: `mended 25, LOST 1` — one line of the trial went from *agreed with the
browser* to *refused*, and the phase's write-up named a second fault beside it.
Both were lines of the same two functions.

## What the oracle said

Chromium 158.0.0, 29 December 2026, through `tools/watch/chrome.sh`, the page and
script that `tests/suites/1582-object-position-keeps-a-negative-offset.cpp`
holds:

    -10px -20%                         ->  `-10px -20%`   and  `-10px -20%`
    -10px                              ->  `-10px center` and  `-10px 50%`
    right -10px bottom -20px           ->  as written     and  `calc(100% + 10px) calc(100% + 20px)`
    right 0 bottom -20%                ->  `right 0px bottom -20%` and `100% 120%`
    right calc(10px + 5%) bottom 4px   ->  `right calc(5% + 10px) bottom 4px`
                                           and `calc(95% - 10px) calc(100% - 4px)`
    right calc(50% - 10px) top 0       ->  as written     and  `calc(50% + 10px) 0px`
    right calc(-10px) bottom 0         ->  as written     and  `calc(100% + 10px) 100%`

The engine before the phase answered nothing at all for the negative values and,
for the calcs, `calc(100% - calc(5% + 10px))` and `calc(100% - calc(-10px))`.

## What the oracle found

That a `<position>`'s **offset is not a width** and its **fold is a
calculation**, not a string:

- a component is a `<length-percentage>` (CSS Values 3 §8.1), and the grammar puts
  no floor under it: `-10px -20%` is a position, `-10px` is the horizontal one
  and `50%` the other, and a far edge of a negative offset is *more* than the
  whole width — `right -10px bottom -20px` is `calc(100% + 10px)
  calc(100% + 20px)`;
- the computed value of a far edge is 100% minus the offset, computed: a
  percentage inside a `calc()` is reached and folded with it, and a subtracted
  term is negated term by term (`calc(50% - 10px)` is `calc(50% + 10px)`), which
  no concatenation of text can do.

## Why it happened

Phase 1552 needed to write a component the way the engine writes a length
anywhere (`0` is `0px`, `5.0px` is `5px`) and reached for the nearest canonical
door, `normalize_value("width", …)`, which also carries *width's* range: a width
is never negative, so a negative offset was refused by a rule about a different
property. And the fold was built by concatenation because, for the values the
phase's table held (`10px`, `50%`, `0px`), concatenation and arithmetic agree —
a `calc()` in the offset is where they part, and no row of that table had one.

## What it cost

Two expressions in `src/js/DomStyleBindings.cpp`: the `canonical` lambda of
`object_position_one`, which now calls `normalize_length`, and the body of
`position_far`, which now folds `calc(100% - (<offset>))` through
`litebird::canonicalize_calc_folded` and keeps its old text as a fallback. The
written pair, the refusals and the paint path are untouched; `mask-position` and
`background-position` fold a far edge with the same concatenation and are *not*
fixed here — `background-position`'s is
`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`'s,
and the three `<position>` computed-value rules measured while mending (a
percentage-only calc() collapsing to a percentage, a zero-length term dropping,
`em` resolving to `px`) are named in the phase's "still open" and in the task
file's, with the oracle's answer beside the engine's.
