# Finding 1483 — the canvas counted one space too few

- **Phase:** [1483 — canvas letter spacing counts every character, and drops its ligatures](../phases/1483-canvas-letter-spacing-counts-every-character.md)
- **Suite:** `tests/suites/1483-canvas-letter-spacing-counts-every-character.cpp`
- **Task:** [`canvas-text-styles-exist-since-phase-417.md`](../tasks/canvas-text-styles-exist-since-phase-417.md), "Still open", and [`1320`](../tasks/1320-the-rest-of-the-two-word-separations.md), "Still open, and rows of their own"
- **Date:** 2026-12-27

## What a page saw

```js
const ctx = document.createElement('canvas').getContext('2d');
ctx.font = '100px "DejaVu Sans"';
ctx.letterSpacing = '10px';
ctx.measureText('a').width;   // 61.279, and Chromium 158.0.0 says 71.279
ctx.measureText('abc').width; // 199.736 against 209.736
ctx.measureText('fi').width;  // 62.988 against 82.988 — one glyph, not two
```

Every reading was exactly one letter space short, and `fi` was short by two:
the ligature was still one glyph, so it took one space where the two characters
it stands for take one each. The ink said the same thing where a width could
not: at 100px and `letterSpacing: 10px` Chromium paints `fi` as two runs of ink
12..73 with a gap between them, and the engine painted one run 12..63.

`wordSpacing` had its own two errors, pointing opposite ways. `"a  "` at
`wordSpacing: 20px` measured 144.854 against 124.854 — its trailing space was
spaced twice over — and `" "` 31.790 against 51.790, a lone space spaced when
Chromium spaces none.

## Why

`apply_text_spacing` applied a character's gap to the glyph that ended the
*next* character, so nothing was left for the last character; the gap after a
space was added when `char_index > 1`, which is neither "not the first
character" (a leading space was spaced, a space-only string was spaced) nor
"every space but a leading one". And `shape_canvas_run` asked the shaper for
`kLigNormal` whatever the spacing was, the same fault Phase 1465 mended for the
cascade in `ComputedStyle::ligature_flags()`.

## What the rule is

```
width = base + n * letterSpacing + k * wordSpacing
```

`n` is every character, the last one included; `k` is every U+0020, unless the
string begins with a space, and then it is 0 — Chromium 158's clause, measured
on `" b"` (95.264 at `wordSpacing: 20px` and at zero), `" b "` (127.051 both)
and `" b c"` (182.031 both). Trailing and internal spaces do count: `"b "` is
95.264 plus 20, `"a  b "` 220.117 plus 60.

The gap after the last character is advance and not ink: it is returned from
`apply_text_spacing` and added to `layout.advance` alone, so `measureText` and
`textAlign` see it and `actualBoundingBoxRight` and the painted pixels do not.
A non-zero letter spacing shapes with `kLigNone`, so the optional groups are not
asked for — the canvas's half of CSS Text 3 §3.1.

## The measurement trap worth remembering

Chromium 158 keeps the measure state on the context. Assigning `font` **after**
`letterSpacing`/`wordSpacing` resets a spacing to zero for `measureText`, and
consecutive measurements on one canvas can reuse a stale state: a loop that
reused a context read `"a b"` at `wordSpacing: 20px` as 156.543 instead of
176.543. Build a fresh canvas per case (or set `font` first) or the oracle is
wrong about the browser, not the engine.

## What is done

70 of 70 oracle cases agree within 0.02px, and the ink of `"fi"`, `"fif"` and
`"ab"` matches column for column. Suite 417's letter-spacing assertions encoded
the `n - 1` rule and were corrected with this phase.

## What stays open

`fontVariantCaps` still selects no face, `textRendering: optimizeSpeed`'s
ligature half still waits for a shaper parameter that does not break combining
marks, and justification is the standard's other door into §3.1, which this
engine does not walk because it justifies with word spacing.
