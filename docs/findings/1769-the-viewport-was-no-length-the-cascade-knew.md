# Finding 1769 — the viewport was no length the computed-value reader knew

**Severity:** a computed-style disagreement, not a painted one. `el.style`'s
read of `object-position` was already Chromium's; `getComputedStyle(el)`
answered a unit where the browser answers pixels.

Phases 1552, 1582 and 1611 made `object-position` a pair of computed
`<length-percentage>` components: a keyword is its percentage, a far edge folds
into `100%`, a `calc()` of lengths is its length, and a length of `em`, `rem` or
an absolute unit is px. Their own task file closed with four disagreements,
measured 29 December 2026 against Chromium 158.0.0 at an 800 by 600 viewport:

```
written    here        Chromium 158
1vw 0      1vw 0px     8px 0px
1vmin 0    1vmin 0px   6px 0px
1ch 0      1ch 0px     10.1797px 0px
1ex 0      1ex 0px     8.75px 0px
```

and `1lh` was no length unit of `normalize_length` at all, so
`object-position: 1lh 0` was refused where the browser keeps it.

## Cause

Two readers, one omission. `position_resolved` asks `length_px` of a bare
length; that knows `em`, `rem` and the absolute units. It asks
`litebird::calc_eval_text` of a math function; that is `calc_parse` and
`calc_eval` over a `CalcContext` whose `em`, `rem`, `query_inline_px` and
`percent_basis` are the only bases it has (`Calc.hpp`: "The rest (viewport
units, font metrics, ...) are unknown here"). A viewport unit is a share of the
*document's* viewport (CSS Values 4 §5), which neither `length_px` nor
`CalcContext` carries, so the evaluator refused it and the component kept the
text it was declared with. The declaration itself needs no repair: the CSSOM
stored `1vw 0px` and `calc(5px + 1vw) 0px` exactly as the browser does, and
neither cascade's *stored* value was ever the disagreement.

## What the measurement showed

Twenty-one values were read whole in Chromium 158.0.0 through
`tools/watch/chrome.sh` before any code was written, with the page at 800 by
600, and the same page and script were run by `build/litebird --run-script` on
`main` and on this phase's tree. The declarations agreed on `main` in all 21
cases; the computed values agreed in none of them where a viewport unit stood.
At that viewport one `vw`/`dvw`/`svw`/`lvw` is 8px, one `vh`/`svh`/`lvh`/`dvh`
is 6px, `vmin` takes 600 and `vmax` takes 800. The browser's answers reach
every shape a `<position>` component has:

| written | computed in Chromium 158 |
| :--- | :--- |
| `calc(1vw + 5px) 0` | `13px 0px` |
| `min(2vw, 10px) 0` | `10px 0px` |
| `calc(1vw + 5%) 0` | `calc(5% + 8px) 0px` |
| `right 1vw bottom 0` | `calc(100% - 8px) 100%` |
| `right calc(1vw + 5px) bottom 0` | `calc(100% - 13px) 100%` |
| `calc(1vw + 1px) calc(1vh + 1px)` | `9px 7px` |

A percentage stays a percentage, so the phase's conversion of a dimension to
px before `calc_eval` leaves the mixed form mixed — `calc(5% + 8px)` — rather
than resolving a basis the cascade does not have.

## What is still open

`1ch` and `1ex` are the *chosen face's* metrics (10.1797px and 8.75px at a
16px serif here), not `em / 2`, and `1lh` is the used line-height; resolving
those by the stand-in another reader uses would make the computed value wrong
in a different way. The `background-position` door, the `var()` substitution
and the paint path are likewise named in
[task 1552](../tasks/1552-object-position-is-read-back-as-a-position.md) and
untouched. Giving `CalcContext` a viewport of its own would resolve viewport
units in every computed length in the engine at once; that is a wider question
than this row and is not guessed at here.

The pin is
`tests/suites/1769-a-computed-position-resolves-the-viewport.cpp`. It failed on
`main` at its first assertion and fails at `1vmin 0` if the `vmin`/`vmax`
bases are exchanged, so it grades the rule and not the first number it sees.
