# Phase 1483: canvas letter spacing counts every character, and drops its ligatures

The canvas half of the pair [Phase 1465](../phases/1465-a-non-zero-letter-spacing-turns-off-the-ligatures.md)
left open — "Canvas 2D's own `letterSpacing` keeps its ligature and counts `n - 1`
spaces where Chromium counts `n`" — recorded against
[`docs/tasks/canvas-text-styles-exist-since-phase-417.md`](../tasks/canvas-text-styles-exist-since-phase-417.md)
and [`1320`](../tasks/1320-the-rest-of-the-two-word-separations.md), finding
[1483](../findings/1483-the-canvas-counted-one-space-too-few.md). HTML §4.12.5.1.3,
`letterSpacing` and `wordSpacing`, and CSS Text 3 §3.1 for the ligatures.

## What was wrong

Two faults in one function, `CanvasRenderingContext2D::apply_text_spacing`, which
`layout_text` calls so the measurer and the painter cannot disagree:

1. **The last character's gap was dropped.** The loop applied a character's gap
   to the glyph that ended the *next* character, so the run's last character had
   nothing after it. `"a"` at `letterSpacing: 10px` measured 61.279 at 100px
   where Chromium measures 71.279, `"ab"` 134.756 against 144.756, `"abc"`
   199.736 against 209.736 — always one spacing short.
2. **The word space was counted on the wrong spaces.** It was added to every
   U+0020 whose character index was greater than one, so a leading space between
   a non-space and itself — `"a  "` — took two word spaces where Chromium takes
   two as well, but the *leading* case took one where Chromium takes none, and a
   lone `" "` took one where Chromium takes none. `"a  "` at `wordSpacing: 20px`
   measured 144.854 against 124.854, and `" "` 31.790 against 51.790 — the two
   errors pointing opposite ways.

And, as in 1465 on the CSS side, the shaper kept the optional ligatures:
`shape_canvas_run` passed `TrueTypeFont::kLigNormal` unconditionally, so `"fi"`
at 100px and `letterSpacing: 10px` was one glyph and one space, 62.988, where
Chromium makes two glyphs and two spaces, 82.988.

## How it was measured

`build/cvB.js` — a probe that builds **a fresh `document.createElement('canvas')`
for every case** — read 70 readings from Chromium 158.0.0 through
`tools/watch/chrome.sh`: seven strings (`a`, `ab`, `abc`, `a b`, `a  `, ` b`,
`a  b `, `fi`, `fif` and the empty string among them) at `100px "DejaVu Sans"`,
in five spacing combinations (`0/0`, `10/0`, `0/20`, `10/20`, `-10/0`), each
`measureText(...).width`.

The fresh canvas is not a detail. Chromium keeps a measure state on the context
and **resets a spacing to zero** when `font` is assigned after it, and it keeps a
stale state across consecutive `measureText` calls on one canvas: a loop that
reused one context read `"a b"` at `wordSpacing: 20px` as 156.543 instead of
176.543, and four probe revisions were spent finding that the *probe* was wrong.
The engine has no such cache, which is why a mixed-loop diff looked far worse
than the engine was. Every reading below is a fresh canvas, or `font` set first.

The rule the 70 readings agree on, to 0.01px, is

```
width = base + n * letterSpacing + k * wordSpacing
```

where `n` is the number of characters (every one, the last included) and `k` is
the number of U+0020 — **unless the string begins with a space, in which case
`k` is 0**. That last clause is Chromium's, not the standard's arithmetic, and
it is the whole of the space-only case: `" "` and `"  "` begin with a space, so
they take no word spacing, and `" b"` (95.264 at `wordSpacing: 20px`, the width
it has at zero) and `" b c"` (182.031 at both) say so too. Internal and trailing
spaces do count: `"a  b "` is 220.117 plus 3 × 20, `"b "` 95.264 plus 20.

## The change

`apply_text_spacing` now ends every character with a letter space and returns the
gap after the last one, which `layout_text` adds to `layout.advance` **only**:
no glyph follows it, so it moves no ink. That is what Chromium's numbers say —
`"a"` at 10px grows by 10 in `width` and its `actualBoundingBoxRight` does not
move — and it is why the painter draws the same box while `measureText` and
`textAlign` see the wider run.

The word space is added to every U+0020 when `text.front() != ' '`, which covers
the trailing space, the space between spaces and the lone space in one condition.
`shape_canvas_run` passes `kLigNone` in place of `kLigNormal` when
`letter_spacing_px != 0`, on all three of its paths (the ASCII one, the bidi
one and the reversed one), matching what `ComputedStyle::ligature_flags()` does
for CSS since Phase 1465.

## What is measured

`tests/suites/1483-canvas-letter-spacing-counts-every-character.cpp`, on the CC0
fixture `tests/font/977-space.ttf` (1000 upem; `A` 1000, `B` 1200, the `A B`
ligature 1600, the space 600 — at 20px, 20, 24, 32 and 12):

1. **The advance of every character.** `"A"` is 20 unspaced and 30 at
   `letterSpacing: 10px`; `"AB"` is 32 ligated and 64 spaced (`20 + 24` and two
   spaces); `-10px` is 24 and still unligated; `0px` keeps the ligature.
2. **The word space.** `"A B"` is 66 at `wordSpacing: 10px`, `"A "` 42 (a
   trailing space takes it), `"A  "` 64 (two take two), `" A"` 32 and `" A "` 44
   (a string that opens with a space takes none), and `" A"` 42 at `5px` letter
   and `10px` word — the letter spacing still applies to both characters.
3. **The trailing gap is advance and not ink.** One character's `width` grows by
   10 while its `actualBoundingBoxRight` does not move; on two characters the
   same gap sits between them, so the second glyph's ink is where it was and the
   run's ink ends 38 in an advance of 64.
4. **The ink.** `"AB"` ligated is one run of ink and `"AB"` after a 10px gap is
   two, which is the drawing of §3.1's rule and the half a width alone cannot
   prove.

`tests/suites/417-canvas-text-properties.cpp` carried the old rule in its
assertions and its prose — `"ab"` gaining 5, `"a"` gaining 0, `"abc"` gaining 10,
`"a b"` 14 at `2px`/`10px`, `" a"` 2, and `"em"` gaining 20 — and was corrected
with this phase rather than left asserting a rule the engine no longer follows;
its `em` case now reads 40 for two characters.

Against the probe: **70/70 cases within 0.02px** of Chromium, and the ink of
`"fi"` (12..73, one gap, `62.988` → `82.988`), `"fif"` (two gaps) and `"ab"`
matches column for column, with the second rectangle's last column one pixel
apart from rasterisation and nothing else.

`make -j2 test` **1281/1281**, `make reference-diff` 36 pages / 321 boxes with
0 disagreeing, `make render-conformance` 95/95 and 41/41 pages and the canvas
harness 45016/45016, `check_docs`, `check_suites`, `check_numbers` and
`check_pr claim 1483` clean.

## What is not this phase's

- `fontVariantCaps` is still stored and selects no face, which is the row
  [`canvas-text-styles-exist-since-phase-417`](../tasks/canvas-text-styles-exist-since-phase-417.md)
  keeps.
- `textRendering: optimizeSpeed`'s ligature half — the canvas layer cannot gate
  GSUB without breaking combining marks — is unchanged; this phase gates on
  `letterSpacing`, which is a number and not a shaping preference.
- Justification is the standard's other door into §3.1; this engine justifies
  with word spacing, so no optional ligature is dropped by it.
- The other half of §3.1's first clause, justification, and the word spacing of
  a string that opens with a space in CSS: the canvas's leading-space exception
  is Chromium's canvas rule, not the line's, and `svg_text_advance` still counts
  those spaces back for SVG ([`1320`](../tasks/1320-the-rest-of-the-two-word-separations.md)).

## What it moved with it

The canvas's measurement is not only the canvas's. `SvgRenderer` shapes and
measures `<text>` through a `CanvasRenderingContext2D` and corrected its width
because the context counted `n - 1`:

```cpp
if (letter != 0.0f) width += letter;                     // the old correction
if (word != 0.0f) { if (units.back() == " ") width += word; … }
```

With the context counting every character, that `+= letter` is a second trailing
gap and an end-anchored run moves too far by one: Phase 1352's suite caught it at
`end_plain.first - end_spaced.first == 80` becoming 120. `svg_text_advance` now
adds nothing for the letter spacing and keeps only the leading-space word spacing
correction, which is the one difference still left between the canvas rule and
the CSS one (` AB` at `wordSpacing` takes the space in CSS and not on a canvas).

Three suites asserted the old count and were corrected here rather than left
green against a rule the engine no longer keeps — `417` (`ab` 5 → 10, `a` 0 → 5,
`abc` 10 → 15, `a b` 14 → 16, ` a` 2 → 4, `em` 20 → 40), `1320` (`abc` 20 → 30),
and both of Phase 717's `ex` probes, which had measured the x-height with `ab`
at `1ex` because two characters then took one gap and now take two, so they use
a single character.

## Files

`src/render/Canvas2D.cpp` (`apply_text_spacing`, `layout_text`, `shape_canvas_runs`),
`include/litebird/render/Canvas2D.hpp` (the accessor's return type),
`src/render/SvgRenderer.cpp` (`svg_text_advance`, `set_svg_canvas_font`),
`tests/suites/1483-canvas-letter-spacing-counts-every-character.cpp`,
`tests/suites/417-canvas-text-properties.cpp`,
`tests/suites/1320-letter-spacing-and-word-spacing-reach-the-line.cpp`,
`tests/suites/717-canvas-spacing-ex-is-the-x-height.cpp`,
`tests/suites/717-canvas-filter-ex-is-the-element-fonts-x-height.cpp`
