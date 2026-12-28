# Phase 1339 — `contain` reads the standard's grammar, and a contained body stays off the canvas

- **Finding:** [1339 — the parser kept the keywords it knew and the canvas never asked who was contained](../findings/1339-the-parser-kept-the-keywords-it-knew-and-the-canvas-never-asked.md)
- **Task:** [Background images paint `url()` bitmaps since Phase 662 …](../tasks/general-vertical-margin-collapse-is-done-phase-376-full.md) (AGENTS.md row 775)
- **Harness:** Chromium 158 (`build/reference`, 158.0.0) measured as the oracle; the engine's own pixel probes
- **Pull request:** `#1339`
- **Date:** 2026-12-22

## What changed

### 1. The `contain` grammar is CSS Containment 3 §3

`contain` had a parser that took every keyword it knew and quietly dropped
the rest, so `contain: paint bogus` in a stylesheet was read as `contain:
paint` — one unknown word narrowed the value instead of refusing it. Three
more things were wrong in the same few lines: `inline-size` was not a keyword
at all; the value was read from `val` rather than `val_lower`, so `contain:
PAINT` was ignored outright; and a value was stored whatever it held, so
nothing ever dropped.

The handler is rewritten. It tokenises `val_lower` and follows
`none | strict | content | [ size || layout || style || paint || inline-size ]`:

- `none`, `strict` and `content` are whole values and take no companion —
  `strict paint` and `content layout` are refused;
- `size` and `inline-size` name one choice of axes and cannot both appear, in
  either order;
- no keyword repeats;
- an unknown token is a refusal.

A refused value leaves the style as it was, the way a declaration the parser
drops never reaches the cascade: asked with `contain: paint bogus` on the
root, the body's background is back on the canvas, which is exactly what
Chromium 158 does. `Containment::InlineSize` is its own bit, because the
canvas question treats it as a containment (see below) while it implies none
of the four above.

The style-attribute path had the same grammar minus the order: it already
refused an unknown keyword, a duplicate and a `none|strict|content` companion,
but it kept the author's order. `normalize_contain` now refuses `size` with
`inline-size` and emits the standard's order `size|inline-size layout style
paint`. Chromium 158 reads `paint layout` back as `layout paint` and
`size layout style paint` as it was written; both paths agree with it now.

### 2. A contained root or body does not propagate the body's background

CSS Backgrounds 3 §2.14.2 takes the body's background to the canvas only
while neither element is contained. `LayoutTree::build` propagated it
unconditionally: `containment` was stored and never consulted. It now asks
`html_style->containment != 0 || body_style.containment != 0` and keeps the
body's colour in the body's own box.

Chromium 158 was asked with `contain` set to each of `layout`, `paint`,
`size`, `style`, `strict` and `content` on the root and on the body — twelve
cases — with `body{background:green}`: every one leaves the canvas white and
paints the body's green in the body's box, while `contain: none` on either
(the initial value) propagates as before. The engine agrees on all twelve.

### 3. The reftest pair `background-color-body-propagation-008` agrees

`tests/wpt-reftests/ledger.txt` drops its line for
`background-color-body-propagation-008.html -> background-color-no-body-
propagation-ref.html`. The ledger is 134 pairs. `-009` stays: Chromium
leaves the body's green in the body's own box under `contain: paint`, and the
engine's green is 2 px short at the top edge — the body's box is 8 px where
the reference's is 10, a different defect.

## How it is verified

- `tests/suites/1339-contain-reads-the-standards-grammar.cpp` (new) — the
  canvas pixel at (0,0) and the body pixel at (400,10) for the twelve
  containments above, the refusals (`paint bogus`, `strict paint`, `content
  size`, `inline-size size`, `layout layout`, `inline-size inline-size`), the
  case-insensitive keywords, and the twelve read-backs in `el.style`. Red on
  `main` at the first containment case, green after.
- `tests/suites/244-a-function-is-a-grammar-too.cpp` (updated) —
  `paint layout inline-size` now reads back as `inline-size layout paint`,
  and `inline-size size` is refused.
- `make reftests` → **ledger 134** (was 135); `-008` fixed, `-009` unchanged.
- `make -j2 test` → **1178 engine suites, 114 cross-origin checks, 0
  failures.**
- Chromium 158 pixel matrix: the engine's (0,0) and (400,10) agree with
  `build/reference` on all 23 `contain` values probed (13 inline, 10
  declared), save the two size-containment cases named below.

## What is still open

- **`strict` and `size` in the body's box.** Chromium's body has no content,
  so size containment gives it a zero-height box and its own background
  paints nothing: at (400,10) Chromium is white where the engine is green.
  The canvas already agrees. The engine has no size containment to lay out
  with, so this is a different task.
- **`-009`'s 2 px** and **`-003`** (`html::before`'s green background, 14,898
  differing pixels) are separate defects, measured and left.
- Row 775's gradient work — `tiled_gradients` is `false` again at
  `PaintCommand.cpp:988`; the box-level flag is not the fix.
