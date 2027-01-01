# Phase 1769: a computed `<position>` resolves the viewport

The still-open line of
[task 1552](../tasks/1552-object-position-is-read-back-as-a-position.md):
Phases 1552, 1582 and 1611 made `object-position` two computed
`<length-percentage>` components, but left this in Phase 1611's suite header:
"`1vw 0` computes `1vw 0px` here and `8px 0px` in Chromium". It is recorded as
[finding 1769](../findings/1769-the-viewport-was-no-length-the-cascade-knew.md).

## What was missing

A component of a computed `<position>` goes through `position_resolved`
(`src/js/DomStyleBindings.cpp`). A bare length is asked of `length_px`, which
knows `em`, `rem` and the absolute units; a math function is asked of
`litebird::calc_eval_text`, which is `calc_parse` followed by `calc_eval` over a
`CalcContext` whose evaluator knows `em`, `rem`, `cqw`/`cqi` and the same
absolute units. Neither knows the document's viewport, so a `vw`, `vh`, `vmin`
or `vmax` dimension makes the evaluator answer "unknown" and the component
keeps the text it was written in. The declaration was never wrong: the CSSOM
stored `1vw 0px`, `calc(5px + 1vw) 0px` and `right 1vw bottom 0px` exactly as
Chromium 158 does. Only `getComputedStyle` disagreed.

## What this phase did

`position_resolved` now makes a viewport unit px **before either reader is
asked**:

- a local `viewport_unit_px` answers what one `vw`/`vh`/`vmin`/`vmax` is worth
  from `Document::viewport_width()` and `viewport_height()` (CSS Values 4 §5).
  The `d*`, `s*` and `l*` prefixes name the same viewport in this engine, which
  has one window and no dynamic toolbar; measured, Chromium 158 at 800 by 600
  answers 8px for each of `1vw`, `1dvw`, `1svw` and `1lvw`, and 6px for `1vh`
  and `1svh`. A document with no browsing context has no viewport, so its unit
  keeps its text;
- a bare `1vw` is `8px` at that viewport, `2vw 3vh` is `16px 18px`, and a
  negative `-1vw` is `-8px`;
- a math function keeps the same parse/eval pair, but the tree's dimensions in
  viewport units are turned into px first: `calc(1vw + 5px)` is `13px`,
  `min(2vw, 10px)` is `10px`, `calc(10vw / 2)` is `40px`, and
  `calc(1vw + 5%)` still keeps its two terms as `calc(5% + 8px)`, because a
  percentage is not resolved at computed-value time;
- the far-edge fold then receives a length it knows: `right 1vw bottom 0` is
  `calc(100% - 8px) 100%` and `right calc(1vw + 5px) bottom 0` is
  `calc(100% - 13px) 100%`.

No unit of a face's own metrics was guessed at. `1ch` is 10.1797px and `1ex`
8.75px in Chromium 158 at a 16px serif, not the `em / 2` that another reader
uses as a stand-in, and `1lh` is still no unit of `normalize_length` at all.
Those two, the paint path and the `background-position` door are named in the
task file and left open.

## How it was verified

**`tests/suites/1769-a-computed-position-resolves-the-viewport.cpp`**: 21
assertions, one per line of the reference browser's own output, each reading
the declaration and the computed value of a `<div>` whose `object-position` was
written on `el.style`. Chromium 158.0.0 answered the whole set first, on
31 December 2026, through `tools/watch/chrome.sh` with the page set at 800 by
600 (`/tmp/vp.html`, `/tmp/vp.js`); the engine's answers were read with
`build/litebird --run-script /tmp/vp.js /tmp/vp.html` on `main` and on this
phase's tree. On `main` all 21 computed values kept their unit; with the phase
all 21 lines agree with the browser, declaration and computed value alike.
The suite sets its own viewport to 800 by 600, as 1279 and 1372 do, so it is
the same question the browser answered.

Before the change the suite failed on its first assertion (`1vw 0`); with
`vmin` and `vmax` exchanged in `viewport_unit_px` it failed on `1vmin 0`, so
the pin asks for the smaller of the two sides and not merely for a number that
happens to be 8. `make -j2 all` and `make -j2 suite
SUITE=tests/suites/1769-a-computed-position-resolves-the-viewport.cpp` pass;
`python3 tools/ci/check_docs.py`, `check_numbers.py`, `check_suites.py` and
`tools/docs_relative_links.py` report no failures.

## Not in this phase

- `1ch`, `1ex` and `1lh` in a `<position>`, which need the chosen face's
  metrics or a line-height unit in the grammar.
- The `background-position` door's computed value, which #1556's row holds,
  and the `var()` substitution and paint path named in task 1552.
- Resolving a viewport unit in *other* computed lengths generally:
  `CalcContext` still knows no viewport, and that is the engine-wide version
  of the same question. This phase's px conversion is local to
  `position_resolved`, where the measured disagreement was.
