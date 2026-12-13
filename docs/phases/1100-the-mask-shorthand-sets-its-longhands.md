# Phase 1100 — the `mask` shorthand sets its longhands

The `mask` shorthand was stored whole. `style.maskRepeat = 'round'; style.mask =
'none'` left the declared `mask-repeat` at `round`, `getComputedStyle` answered
`""` for it, and Chromium 158 answers `repeat` for both; `mask: none space` did
not make `mask-repeat` `space`; and a CSS-wide value (`mask: inherit`) was held
as text and set nothing. The trial `tests/computed/1005-mask-shorthand` asked 32
questions and all 32 differed from the browser.

`mask` is now an inline shorthand, as `background` is, covering the two of its
eight longhands that are properties of this engine since Phase 1005
(`mask-image` and `mask-repeat`). Its expander takes the comma-separated layer
list of CSS Masking 1 §7.10; a layer is an optional reference (an image
function, a `url()`, or `none`), position and `/` size words, repeat words,
geometry boxes, a compositing operator and a masking mode, in any order and at
most once each. It writes `mask-image` with one image per layer — `none` for a
layer that names no reference — and `mask-repeat` with one repeat per layer,
`repeat` where the layer writes none, so the two lists stay the same length.
CSS-wide values go through the shorthand path every other inline shorthand uses,
so `mask: inherit` sets both longhands to `inherit` and the shorthand reads
`inherit`.

`normalize_mask_layer` no longer requires a `<mask-reference>`: Chromium 158
keeps `mask: space`, `mask: border-box` and `mask: luminance`, and reads the
first two back as `space` and `none`. The computed `mask-image` of a layer with
no image is `none`, as it is in Chromium, and `mask-image`'s initial value is
now `none` in `s_initial` — the branch in `computed_longhand` that translated a
declared `initial` into `none` is gone with it.

The shorthand's text is written only when the engine reads it back as the same
two longhands (finding 1100). `mask-image: none; mask-repeat: inherit` reads
back as `none`/`inherit`, but `mask: inherit, none` — the text a naive
serializer writes — expands to `inherit`/`inherit`, so the two longhands are
written separately instead, which is what Chromium writes too.

## Verification

* `make -j2 suite SUITE=tests/suites/1100-mask-shorthand.cpp` passes: initial
  values, `mask: none`, `mask: repeat`, `mask: none space`, `mask: space`,
  multi-layer lists, CSS-wide values, the read-back of each, and the computed
  `mask-image`/`mask-repeat` after each.
* `make test` passes 998 engine suites. `tests/suites/244-...`'s `mask` block
  is rewritten to what the browser answers for a shorthand of two longhands:
  `mask: url(a.png) center / contain no-repeat` stores `url("a.png") no-repeat`
  (Chromium keeps the position and size, which are not properties here),
  `mask: border-box` stores `none` and `mask: luminance` stores `none`
  (Chromium keeps `luminance`), `mask: url()` is kept as `url("")` (Chromium
  keeps it too, where main refused it), and `mask: cover` is still refused.
* `tools/watch/try.sh` with a main binary at `$WATCH_STATE/pm/litebird` and
  `TRY_LOT=build/litebird`, `WATCH_SANDBOX=$PWD`, one page at a time:

  ```
  1005-mask-shorthand: 32 lines; main 32, with it 0; mended 32, LOST 0
  1005-mask-cascade:   68 lines; main  1, with it 0; mended  1, LOST 0
  1005-mask-repeat:   497 lines; main  3, with it 3; mended  0, LOST 0
  1005-mask-matrix:   392 lines; main  0, with it 0; mended  0, LOST 0
  1005-shared-mask-repeat: 437 lines; main 0, with it 0; mended 0, LOST 0
  1005-mask-isolation: 196 lines; main 14, with it 14; mended 0, LOST 0
  ```

  The three that remain on `1005-mask-repeat` are not this shorthand: an
  authored list is not expanded (`repeat-x, no-repeat, repeat` against the
  browser's `repeat-x, no-repeat, repeat-x`) and two gradient computed colours
  are keywords here and `rgb(...)` in the browser.
* `make diff-computed` 2 disagreements on 2646 graded answers (the two ledger
  lines), `make diff-style-api` 0 of 4340, `make diff-declarations` 0 of 5937,
  `make diff-values` 0 of 5626 — every graded answer agrees and each ledger is
  exact.
* Tree construction 1973/1973, DOM 678/678, URL 1188/1188, XML 1718/1718, JS
  1154/1158 (its existing floor), WPT 9570/9824 (254 listed failures), and
  `make diff-trees` 1500 random pages, 0 differ.

## Still open

The other six longhands `mask` covers — `mask-position`, `mask-size`,
`mask-origin`, `mask-clip`, `mask-composite`, `mask-mode` — are not properties
of this engine, so a layer's position, size, boxes, operator and mode are taken
by the grammar and dropped, and the shorthand's stored text does not have them
(`mask: luminance url(a.png)` reads `url("a.png")` here, `url("a.png") luminance`
in Chromium). `mask-border-*` is not reset by the shorthand either. A layer
that names no image has a declared `mask-image` of `none` where Chromium writes
`initial`; the computed values agree.

[Task 1005](../tasks/1005-mask-shorthand-does-not-set-its-longhands.md),
[task 1100](../tasks/1100-the-rest-of-masks-longhands.md),
[finding 1100](../findings/1100-a-shorthands-text-is-only-what-reads-back.md).
