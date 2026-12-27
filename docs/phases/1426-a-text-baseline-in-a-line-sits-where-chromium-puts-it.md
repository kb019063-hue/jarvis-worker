# Phase 1426 — a text baseline in a line sits where Chromium puts it

Task: the last part of the row "A picture on `middle` or `text-bottom`, and a
text baseline in a 20px/24px line, differ from Chromium"
(`docs/tasks/1386-an-image-on-its-baseline-takes-the-strut-descent.md`).
Its picture half, `middle` and `text-bottom`, is #1425's and is not changed
here. Finding 1426: `docs/findings/1426-the-baseline-took-the-unrounded-face.md`.

## What was wrong

The baseline of a line box is the face's ascent plus half of the leading
(CSS 2.1 §10.8.1). `FontRenderer::css_baseline_offset` took the face's ascent
and descent as the font file gives them, unrounded, and floored the sum. Chromium
rounds each of the two to a whole pixel first, and takes the leading from those.

At `font: 20px/24px monospace` the face has an ascent of 18.56 and a descent of
4.72, so the engine's content area was 23.28 and its leading 0.36, and the
baseline floored to 18. Chromium's content area is 19 + 5 = 24, its leading is
none, and the baseline is 19. A zero-height inline-block on the baseline showed
it: `d1 top=0 h=24 baseline=19` in Chromium, `baseline=18` here.

## What changed

The engine change is Phase 1422's, and it is on `main` now. This phase first
made the same change in `FontRenderer::css_baseline_offset`: the ascent and the
descent are rounded to whole pixels before the leading is taken, and the baseline
is `floor(rounded_ascent + (line_height - (rounded_ascent + rounded_descent)) / 2)`.
Phase 1422 (`main` at `fcc949134`) made that change first, with `std::lround` on the
same two values, which gives the same answer for every size here, since both are
positive. Rebasing this phase onto `main` took Phase 1422's function, so this phase
changes no line of the engine. What it adds is the grid of 142 cases below and the
suite that pins them, which the change had not had.

Layout and the painter both read `css_baseline_offset`, so they still agree about
where the baseline is.

## What is measured, and by what

Chromium 158.0.8127.0 through `tools/watch/chrome.sh`, the engine through
`build/litebird --run-script`. A page of 142 blocks, one font size and line height
each, the baseline measured from the top of each block with a zero-height
inline-block on the baseline. The sizes are 10 to 40 px; the line heights are the
size, 1.2 times it, 1.5 times it, twice it, three more and three less.

| | blocks whose baseline differs from Chromium's |
| :--- | :---: |
| before (`main` at `9176dc2`) | 42 of 142 |
| after | 0 of 142 |

The unrounded face agrees on 100 of the 142; the rounded one on all 142. The
same grid in the default `sans-serif` family gives the same answers, since in
this sandbox both families use the same face.

Suite `tests/suites/1426-a-text-baseline-in-a-line-sits-where-chromium-puts-it.cpp`
asserts the 142 Chromium answers in one string; it passes (`make suite`, and
`make -j2 test` with every existing suite: 1237 passed).

## What the lanes said

On the merged head (`main` at `fcc949134` with this phase on it), the build of all
engine code is `make -j2 all`, exit 0; `make suite` for this phase's suite, which
asserts the 142 answers, passed, and so did Phase 1422's suite, which `main` already
had. The lanes below were run before the merge, on this phase's own head, with the
same engine change that `main` now has from Phase 1422.

On the head of this phase, before the merge, with the same build:

- `make -j2 test`: all 1237 engine suites passed (the new suite was added after
  that run, and was run on its own: `make suite`, passed; `make asan-suite`, passed).
- `make reftests`: exit 0; the pairs that differ are the ones already listed.
- `make reference-diff`: 36 pages measured, 321 boxes graded, 0 disagree with Chromium.
- `make diff-trees`: 1500 trees equal to parse5 in both runs, 0 differ.
- `make wpt`: 10135 of 10390 subtests pass; 0 failures that are not listed.
- `make diff-computed` and `make diff-style-api`: every graded answer agrees.

## Still open

- A picture on `vertical-align: middle` and `text-bottom`: #1425 (Quail).
- A line box shorter than its strut's content area: at `font: 20px/10px` the
  baseline is now 12 in both engines, but the line is 10 tall here and 12 in
  Chromium. That is the line box's own height arithmetic, not the baseline's,
  and it was the row Phase 1422 (Morrow) claimed, not this phase's.
