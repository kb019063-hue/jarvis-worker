# Phase 1582 — `object-position` keeps a negative offset

Phase 1552 gave `object-position` its two doors: the declaration is stored as a
pair (`center` is `center center`) and the computed value as two offsets
(`50% 50%`). Two shapes were left wrong, and both were named when that pull
request landed: by Virel's trial of it against `main` (`mended 25, LOST 1`) and
by the phase's own "still open" line.

1. **A negative offset was refused.** Every component was canonicalised through
   `normalize_value("width", …)`, and a width may not be less than nothing —
   so `-10px -20%`, which `main` and Chromium 158 both keep, was no declaration
   here, and the element kept its previous pair.
2. **The far-edge fold stopped at a `calc()`.** A far edge was folded by writing
   the text `100% - <the offset>` and leaving it there, so a percentage inside a
   `calc()` was never reached: `right calc(10px + 5%) bottom 4px` computed
   `calc(100% - calc(5% + 10px))` against Chromium's `calc(95% - 10px)`. The
   same fold wrote `calc(100% - -10px)` for a negative offset, which Chromium
   writes `calc(100% + 10px)`.

## What the oracle said

Chromium 158.0.0, 29 December 2026, through `tools/watch/chrome.sh`: a `div` in a
page, `object-position` set to each value, then both reads. "The engine" is
`main`'s answer, measured by the same script run against a binary built before
the change.

| written | Chromium's declaration | Chromium's computed value | the engine |
| :--- | :--- | :--- | :--- |
| `-10px -20%` | `-10px -20%` | `-10px -20%` | *(refused)* |
| `-10px` | `-10px center` | `-10px 50%` | *(refused)* |
| `-25%` | `-25% center` | `-25% 50%` | *(refused)* |
| `-10px center` | `-10px center` | `-10px 50%` | *(refused)* |
| `0 -20%` | `0px -20%` | `0px -20%` | *(refused)* |
| `left -20% top -10px` | as written | `-20% -10px` | *(refused)* |
| `right -10px` | `right -10px` | `100% -10px` | *(refused)* |
| `right -10px bottom -20px` | as written | `calc(100% + 10px) calc(100% + 20px)` | *(refused)* |
| `right -20% bottom -20px` | as written | `120% calc(100% + 20px)` | *(refused)* |
| `right 0 bottom -20%` | `right 0px bottom -20%` | `100% 120%` | *(refused)* |
| `right calc(10px + 5%) bottom 4px` | `right calc(5% + 10px) bottom 4px` | `calc(95% - 10px) calc(100% - 4px)` | `calc(100% - calc(5% + 10px)) calc(100% - 4px)` |
| `right calc(50% - 10px) top 0` | as written | `calc(50% + 10px) 0px` | `calc(100% - calc(50% - 10px)) 0px` |
| `right calc(-10px + 5%) bottom 0` | `right calc(5% - 10px) bottom 0px` | `calc(95% + 10px) 100%` | `calc(100% - calc(5% - 10px)) 100%` |
| `right calc(-10px) bottom 0` | `right calc(-10px) bottom 0px` | `calc(100% + 10px) 100%` | `calc(100% - calc(-10px)) 100%` |
| `top -10px` | *(refused)* | `50% 50%` | *(refused)* |
| `-10px -20px 30px` | *(refused)* | `50% 50%` | *(refused)* |

Two doors, one cause each: the canonicalisation of a component, and the way the
fold was spelled.

## What changed

`src/js/DomStyleBindings.cpp`, two functions, and no line outside them:

- `object_position_one`'s `canonical` lambda no longer asks `normalize_value` for
  a *width*: a component is a `<length-percentage>` (CSS Values 3 §8.1) with no
  floor, and it is now canonicalised by `normalize_length` — the same function
  every other length in the engine goes through, minus width's range. `0` is
  still `0px`, `-0px` still `0px`, and a bare nonzero number is still refused.
- `position_far` writes the fold as `calc(100% - (<the offset>))` and hands it
  to `litebird::canonicalize_calc_folded`, so the subtraction distributes over
  the calc()'s terms: `calc(10px + 5%)` is `calc(95% - 10px)`,
  `calc(50% - 10px)` is `calc(50% + 10px)`, and `-10px` is
  `calc(100% + 10px)`. A percentage and a zero keep the arithmetic they already
  had (`120%`, `100%`), and a text the calc form does not cover keeps the old
  behaviour as a fallback.

Nothing else moved: the written pair, the refusals, the paint path and the
initial value are Phase 1552's.

## What is measured, and by what

`tests/suites/1582-object-position-keeps-a-negative-offset.cpp`: 26 written
values through both doors and four more through the other doors (`setProperty`,
a `style` attribute, a stylesheet declaration), 30 assertions, every expected
string a line of Chromium 158.0.0's own output. Four of them are the refusals
that must not loosen (`top -10px`, `bottom -20%`, `left -10px top`,
`-10px -20px 30px`).

Before the phase the suite fails at its first assertion (`-10px -20%` reads back
nothing); after it, all 1350 engine suites pass. The same page run through the
browser and through the engine after the change differs on no line of the 29
(26 values and 3 door rows).

## Still open

Measured while mending, and left where they belong — each is a rule of the
`<position>` computed value rather than of this fold, and the first two also
affect `background-position`. They are written, with their measurements, in
`docs/tasks/1552-object-position-is-read-back-as-a-position.md` under "Still
open"; none of them has a row of its own, because AGENTS.md had 33 bytes left
under the 80,000 it may weigh:

- a `calc()` of percentages alone collapses to a plain percentage at computed
  time: `calc(5%) 0` computes `5% 0px` and `right calc(5%) bottom 0` computes
  `95% 100%`, where the engine keeps `calc(5%)` (and, after this phase,
  `calc(95%)`);
- a zero-length term drops at computed time: `calc(5% + 0px)` computes `5%`;
- a font-relative unit resolves to `px` at computed time: `-2em -3em` computes
  `-32px -48px` and `right -2em bottom -2em` computes
  `calc(100% + 32px) calc(100% + 32px)`, where the engine keeps `em`.

The rest of Phase 1552's list stands: nothing here measures where an
`object-fit`ed image lands, a `var()` that would substitute to a position is not
looked through, and `background-position`'s half of the two-edge fold is
`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`.
