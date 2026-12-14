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

What a layer has to be is Chromium 158's answer, measured (probe of 38 values):
a layer of a position alone is a layer (`mask: 0` reads `0px center`), a layer
of a size alone is not (`mask: cover` is no declaration), an image is one at
most (`mask: url(a.png) url(b.png)` is none), a repeat is one `<repeat-style>`
(`repeat no-repeat` folds to `repeat-x`; `repeat-x round` is none), `cover` and
`contain` pair with nothing (`mask: none center / cover contain` is none), and
`none left right top bottom` is no position. A value refused here is refused
whole: neither longhand is written, not one of them.

The computed `mask` is its two longhands' text, put together the way the style
object writes it — `none` when both are initial, `space` for `mask-repeat:
space`. The style object's text is written only when reading it back gives the
same two longhands (finding 1100), while a *read* of the shorthand may be
looser where two lists are the same layers.

## The return of 13 December

The first version of this phase was tried by Junco on 11,617 correlated
style-attribute and `setProperty` readings of `mask` with a longhand written
after it: 3,261 mended, **96 LOST**, 1,781 still different. Four shapes were
wrong, and all four were the same mistake in different clothes — the shorthand
was taken apart only by the style object, and the pieces of it were not the
shorthand's own:

* the cascade path (a `style` attribute, a rule) still normalized `mask` as a
  plain property and kept the text under its own name, so `mask: 0` computed to
  `0` and an override could not clear it;
* a value refused by the expander was written as half a declaration — `mask:
  repeat-x round` wrote `mask-image` and not `mask-repeat`, so the computed
  `mask-repeat` was `""` where the browser and main answer `repeat`;
* the layer list was written from the images alone, so `mask-image: none` beside
  `mask-repeat: repeat, repeat` was one layer and not `none, none`;
* the computed `mask` was not put together at all, so it answered `""` where
  the browser answers `none`.

Each is a change in `src/js/DomStyleBindings.cpp`: the cascade takes `mask`
apart (its longhands stored as the shorthand's own, which is how
`background`'s are stored), the expander refuses a layer whole, the serializer
gives a layer to each image and each repeat, `computed_value` assembles `mask`
from the two longhands, and the attribute's text is written only from an exact
round-trip.

## Verification

* `make -j2 suite SUITE=tests/suites/1100-mask-shorthand.cpp` passes: initial
  values, `mask: none`, `mask: repeat`, `mask: none space`, `mask: space`,
  multi-layer lists, CSS-wide values, a position-only layer (`mask: 0`), the
  values refused whole (`cover`, `url(a.png) url(b.png)`, `none center / cover
  contain`, `none left right top bottom`), `url()` kept as `url("")`, the
  computed `mask` of each, the read-back, and the attribute text of a list with
  a longhand written after it.
* `make test` passes 998 engine suites. `tests/suites/244-...`'s `mask` block
  is rewritten to what the browser answers for a shorthand of two longhands:
  `mask: url(a.png) center / contain no-repeat` stores `url("a.png") no-repeat`
  (Chromium keeps the position and size, which are not properties here),
  `mask: border-box` stores `none` and `mask: luminance` stores `none`
  (Chromium keeps `luminance`), `mask: url()` is kept as `url("")`, and
  `mask: cover` is refused.
* `tests/computed/1100-mask-override` — 1,057 cases of a `mask` value and a
  longhand written after it, through the style attribute and through the style
  object. Run one page at a time with main's binary at `$WATCH_STATE/pm/litebird`:

  ```
  TRY_LOT=$PWD/build/litebird WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch \
    bash tools/watch/try.sh --cases ' | ' tests/computed/1100-mask-override
  1100-mask-override: 11617 lines; main 4946, with it 1111; mended 3835, LOST 0
  1100-mask-override: 1057 cases; as the browser has them: main 1, with it 454; LOST 0
  ```

  The 1,111 lines that still differ are the six longhands this engine has no
  property for and the declared `initial` below.
* The five older pages are unchanged by the return, none lost:

  ```
  1005-mask-shorthand: 32 lines; main 32, with it 0; mended 32, LOST 0
  1005-mask-cascade:   68 lines; main  1, with it 0; mended  1, LOST 0
  1005-mask-repeat:   497 lines; main  3, with it 3; mended  0, LOST 0
  1005-mask-matrix:   392 lines; main  0, with it 0; mended  0, LOST 0
  1005-shared-mask-repeat: 437 lines; main 0, with it 0; mended 0, LOST 0
  1005-mask-isolation: 196 lines; main 14, with it 14; mended 0, LOST 0
  ```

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
by the grammar and dropped, and neither the shorthand's stored text nor its
computed value has them (`mask: luminance url(a.png)` reads `url("a.png")` here,
`url("a.png") luminance` in Chromium; `mask: space, round` is written here as
the two longhands and not as one declaration). `mask-border-*` is not reset by
the shorthand either. A layer that names no image has a declared `mask-image`
of `none` where Chromium writes `initial`; the computed values agree, and the
240 declared answers of the trial above are that difference. Gradient colours
in a computed mask are keywords here and `rgb(...)` in the browser, which is the
serialization gap of gradients and not this shorthand.

[Task 1005](../tasks/1005-mask-shorthand-does-not-set-its-longhands.md),
[task 1100](../tasks/1100-the-rest-of-masks-longhands.md),
[finding 1100](../findings/1100-a-shorthands-text-is-only-what-reads-back.md).
