# Finding 1611 — the calc() that was a percentage

## What was asked

Phase 1582's own landing asked it, and wrote it down: the three shapes it
measured while mending `object-position`'s negative offsets and its far-edge
fold, and did not mend, are rules of the computed value rather than of the fold.
They sat in `docs/tasks/1552-object-position-is-read-back-as-a-position.md`
under "Still open", with the browser's answer beside the engine's.

## What the oracle said

Chromium 158.0.0, 29 December 2026, through `tools/watch/chrome.sh`, the page and
script that `tests/suites/1611-a-computed-position-is-two-lengths.cpp` holds:

    calc(5%) 0              ->  declaration `calc(5%) 0px`   and  `5% 0px`
    calc(5% + 0px) 0        ->  `calc(5% + 0px) 0px`          and  `5% 0px`
    calc(50% + 50%) 0       ->  `calc(100%) 0px`              and  `100% 0px`
    calc(0% + 0px) 0        ->  `calc(0% + 0px) 0px`          and  `0% 0px`
    calc(10px + 5px) 0      ->  `calc(15px) 0px`              and  `15px 0px`
    calc(10% + 5px) 0       ->  as written                     and  `calc(10% + 5px) 0px`
    2em 3em                 ->  `2em 3em`                     and  `32px 48px`
    1cm 0                   ->  `1cm 0px`                     and  `37.7953px 0px`
    right 1em bottom 0      ->  `right 1em bottom 0px`        and  `calc(100% - 16px) 100%`
    right calc(5%) bottom 0 ->  `right calc(5%) bottom 0px`   and  `95% 100%`

The engine answered the declaration at the computed door: `calc(5%) 0px`,
`calc(5% + 0px) 0px`, `calc(15px) 0px`, `2em 3em`, `1cm 0px`, and the far edge
nested a `calc()` around whatever it was given (`calc(100% - calc(1em + 5px))`).

## What the oracle found

That "the computed value of a `<length-percentage>`" is a *length in px and a
percentage in %* (CSS Values 3 §5.1.1, §8.1), and that three things follow which
a `<position>` had none of:

- a calculation over percentages is that percentage — the calc() is the way the
  declaration spells it and no part of the value;
- a zero term does not change a sum, and a zero that is typed as a percentage is
  `0%`, not `0px`: `calc(0% + 0px)` is `0%` and `calc(0 * 1px)` is `0px`;
- a unit is not a value: `em` and `rem` are the element's font and root font,
  and `cm`, `pt` and `in` are the px they are — `1cm` is `37.7953px` and `2em`
  is `32px` at 16px.

And a fourth, which the fold depends on: the far edge is folded *after* the
component is resolved, so `right calc(5%)` is `95%` rather than a `calc()`
holding a `calc()`, and `right 1em` is `calc(100% - 16px)` rather than
`calc(100% - 1em)`.

## Why it happened

Phase 1552's computed branch answered a pair of canonical texts and Phase 1582's
fold took that text as it stood: a `<position>` never reached the part of
`resolved()` that turns a computed length into px, because its branch returns
before it. So the property that folds a far edge into `100%` was the one property
whose percentages were still wearing a `calc()`.

## What it cost

One function, `position_resolved`, and four optional arguments threaded from
`computed_value` through `object_position_text` into `object_position_one`; the
declaration's door passes none of them and is unchanged. `litebird::calc_eval_text`
and `length_px`/`px_text` do the arithmetic — nothing new was added to the calc
form. `background-position`'s door (`mask-position`'s too) is untouched and still
answers the declaration; it is #1556's, and the viewport and font-metric units
(`1vw`, `1ch`, `1ex`, `1lh`) are untouched because no computed length in the
engine resolves them — both named in the phase's "still open" and in the task
file's.
