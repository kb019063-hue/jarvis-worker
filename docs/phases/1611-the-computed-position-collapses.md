# Phase 1611 — the computed `<position>` collapses

Phase 1582 mended `object-position`'s negative offsets and its far-edge fold, and
measured three shapes it did not mend, because each is a rule of the *computed*
value rather than of the fold:

1. a `calc()` whose terms are all percentages stayed a `calc()` here —
   `calc(5%) 0` computed `calc(5%) 0px` where Chromium writes `5% 0px`;
2. a term of zero length was kept — `calc(5% + 0px)` computed
   `calc(5% + 0px) 0px`;
3. a font-relative or absolute unit kept its unit — `2em 3em` computed
   `2em 3em` where Chromium writes `32px 48px`, and `right 1em bottom 0` folded
   the `em` into `calc(100% - 1em)`.

A component of a `<position>` is a `<length-percentage>` (CSS Values 3 §8.1) and
the computed value of a length is an absolute length (CSS Values 3 §5.1.1): a
calculation collapses to the one value it holds, a zero term does not change a
sum, and px is what an absolute unit is.

## What the oracle said

Chromium 158.0.0, 29 December 2026, through `tools/watch/chrome.sh`: a `div` in a
page, `object-position` set to each value, both reads. "The engine" is `main`'s
answer, measured by the same page run against a binary built before the change.

| written | Chromium's declaration | Chromium's computed value | the engine |
| :--- | :--- | :--- | :--- |
| `calc(5%) 0` | `calc(5%) 0px` | `5% 0px` | `calc(5%) 0px` |
| `calc(5% + 0px) 0` | `calc(5% + 0px) 0px` | `5% 0px` | `calc(5% + 0px) 0px` |
| `calc(5% + 5%) 0` | `calc(10%) 0px` | `10% 0px` | `calc(10%) 0px` |
| `calc(50% + 50%) 0` | `calc(100%) 0px` | `100% 0px` | `calc(100%) 0px` |
| `calc(0% + 0px) 0` | `calc(0% + 0px) 0px` | `0% 0px` | `calc(0% + 0px) 0px` |
| `calc(10px + 5px) 0` | `calc(15px) 0px` | `15px 0px` | `calc(15px) 0px` |
| `calc(10% + 5px) 0` | as written | `calc(10% + 5px) 0px` | `calc(10% + 5px) 0px` |
| `calc(10px + 5%) 0` | `calc(5% + 10px) 0px` | `calc(5% + 10px) 0px` | `calc(5% + 10px) 0px` |
| `min(10px, 2em) 0` | as written | `10px 0px` | `min(10px, 2em) 0px` |
| `2em 3em` | `2em 3em` | `32px 48px` | `2em 3em` |
| `-2em -3em` | `-2em -3em` | `-32px -48px` | `-2em -3em` |
| `1rem 2rem` | `1rem 2rem` | `16px 32px` | `1rem 2rem` |
| `1cm 0` | `1cm 0px` | `37.7953px 0px` | `1cm 0px` |
| `right 1em bottom 0` | `right 1em bottom 0px` | `calc(100% - 16px) 100%` | `calc(100% - 1em) 100%` |
| `right calc(5%) bottom 0` | `right calc(5%) bottom 0px` | `95% 100%` | `calc(95%) 100%` |
| `right calc(1em + 5px) bottom 0` | as written | `calc(100% - 21px) 100%` | `calc(100% - calc(1em + 5px)) 100%` |

The declaration keeps every one of these as it was written; only the computed
door was answering the declaration's own text.

## What changed

`src/js/DomStyleBindings.cpp`, in the `<position>` code and nowhere else:

- `position_resolved(text, realm, from, block, context)` — one component as a
  computed length: a `calc()`, `min()`, `max()`, `clamp()`, `abs()` or `sign()`
  is evaluated to a percentage and a px through `litebird::calc_eval_text`, and
  written the short way (`5%`, `15px`, `0%` for a zero of a percentage-typed
  calculation, `calc(10% + 5px)` when both terms stay); any other text that is
  not a percentage is resolved by `length_px` and written by `px_text`. A unit
  nothing here has a number for keeps its text.
- `object_position_one` takes the realm, the element, the block and the calc
  context as optional arguments and applies that resolution to every component
  of the **computed** form only; the declaration's form is untouched.
- `object_position_text` forwards them, and `computed_value`'s
  `object-position` branch hands in `ensure_calc_ctx()`.

The far edge is folded *after* the resolution, which is the order Chromium uses:
`right 1em` is `calc(100% - 16px)` and `right calc(5%)` is `95%` — the fold takes
`100%` from a percentage and a length from a length, instead of nesting a
`calc()`.

## What is measured, and by what

`tests/suites/1611-a-computed-position-is-two-lengths.cpp`: 39 assertions, every
expected string a line of Chromium 158.0.0's own output — the collapses, the
lengths, the two-term calcs, three math functions, the far edge folding the
resolved component, the same `em` on an element whose font size is 20px, and the
two Phase 1582 rows that must not regress.

Before the phase the suite fails at its first assertion (`calc(5%) 0` reads back
`"calc(5%) 0px" "calc(5%) 0px"`); after it, all 1372 engine suites pass. The
31-line page of Phase 1582 and the 19-line page of this one, run through the
browser and through the engine after the change, differ on five rows only:
`1vw` and `1vmin` on the first page, `1ch`, `1ex` and `1lh` on the second, all of
them named below.

## Still open

- **A viewport or font-metric unit is not resolved**, here or anywhere: `1vw 0`
  computes `1vw 0px` where Chromium computes `8px 0px` (its viewport is 800
  wide), `1vmin 0` `1vmin 0px` against `6px 0px`, `1ch 0` against
  `10.1797px 0px` and `1ex 0` against `8.75px 0px`. No computed length in the
  engine resolves these, so mending it for a `<position>` alone would make this
  property disagree with every other one. `1lh` is not a length unit in
  `normalize_length` at all, so `object-position: 1lh 0` is refused here where
  Chromium keeps it.
- **`background-position` and `mask-position` still answer the declaration**:
  measured at the same time, `background-position: calc(5%) 0` computes
  `calc(5%) 0` here and `5% 0px` in Chromium, `2em 3em` `2em 3em` against
  `32px 48px`. That door is #1556's
  (`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`)
  and is untouched.
- The rest of Phase 1552's list stands: the paint path reads the pair the
  cascade keeps, and a `var()` that would substitute to a position is not looked
  through.
