# Phase 952 — `space` and `round`, and a corpus that was missing its images

**Finding:** [`docs/findings/952-the-corpus-was-missing-its-images.md`](../findings/952-the-corpus-was-missing-its-images.md)
**Task:** [`docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md`](../tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md),
the `background-size`/`background-repeat` families of "118 pairs are named and
unread"

## What landed

| file | |
| :--- | :--- |
| `tools/reftests/vendor.py` | the closure walked `url()` references, and to a fixpoint instead of two hops; `--check` now also says which file a vendored page names and the tree does not have |
| `tools/reftests/` corpus | 21 support files fetched that the pages had always named (856 files → 881, all at the same pinned commit) |
| `include/litebird/css/StyleResolver.hpp` | `BackgroundRepeatAxis` (`repeat`, `space`, `round`, `no-repeat`) and `BackgroundRepeatAxes`, a layer's two axes; `BackgroundComponent::far_edge` |
| `src/css/StyleResolver.cpp` | `parse_background_repeat_axes`, the two-keyword `<repeat-style>`, the three- and four-value `background-position` |
| `src/css/CssParser.cpp` | the two-keyword `background-repeat` values in the declaration validator |
| `src/render/PaintCommand.cpp` | `background_tile_geometry`, one place that answers size, position and repetition for a layer; the `url()` tiler reads it |
| `tests/suites/952-background-repeat-space-and-round.cpp` | one suite: `space` shares its gap, `round` stretches, `repeat space` differs per axis, `right 25px` measures in from the right |
| `tests/wpt-reftests/ledger.txt` | rewritten by `make reftests-write` (145 lines → 140) |

## What changed

### The corpus was missing its own images

`vendor.py`'s docstring said "the closure is walked from the tests, so a support
image nobody points at is not copied". It was not. Two things were wrong:

- **`LINK` matched elements only** — `<link href>`, `<img src>`, `<embed src>`,
  `<object data>`. A reftest that draws a picture names it in
  `background-image: url(support/1x1-green.png)`, and that is a *stylesheet*
  reference, which the regexp never saw. **`css-backgrounds/background-size-006`
  could not pass, ever**: its page asks for `support/1x1-green.png` and the file
  was never fetched, so the box fell back to the `red` underneath and the
  reference page painted green. 2025 pixels — 45×45 — were that.
- **The walk was two hops deep**, on the argument that "a reference page that
  pulls in a support image is still two hops at most". A test's own `url()` is
  one hop, a reference that names a support image is two, and a support image
  that names another is three.

39 distinct files that vendored pages name were absent, and **27 of the 145
ledger pairs** were pairs whose own page could not paint its own picture. The
worst of it: `css-backgrounds/support/aqua-yellow-32x32.png` is named by 34
pages and was missing, which is the whole `background-repeat-space-*` and
`-round-*` families and four `background-size-*` ones.

**None of those 27 was a passing pair.** The corpus's missing images made pairs
*fail*, not pass — which is why the scoreboard had never shown it. What it did
do is make the engine invisible: with no image to size or tile, eleven
`background-repeat` pairs could not say anything about `space` or `round` at
all, so a phase that fixed them would not have moved the number.

### `background-repeat` had four values and CSS has six

`BackgroundRepeat` was `{Repeat, RepeatX, RepeatY, NoRepeat}`. `space` and
`round` were not in it, so `parse_background_repeat` refused them, the
declaration was dropped, and the layer tiled plainly. `background-repeat: space`
and `background-repeat: round` were both read as `repeat`.

The two-keyword form was refused earlier still: `css_keyword_value_is_valid`
holds one-word values for `background-repeat`, and `round round` is not one of
them, so the declaration never reached the resolver. That is the shape every
`background-repeat-round-*` pair is written in.

Both are fixed by `BackgroundRepeatAxis` and `BackgroundRepeatAxes`: a layer
stores the pair it was written as (`repeat space` is `{Repeat, Space}`), and the
older enum is a *view* of it for the readers that only ask "does this axis
tile". `space` shares the free space out as gaps (`n` tiles have `n−1` gaps, and
the first and last stand at the area's edges); `round` keeps the count `repeat`
would have and stretches the tile to fill the area.

**`space` is measured against the positioning area, not the painting one.** The
first attempt used the clip, which for a `border-box` background is 74px on a
72px box with a 1px border, so `round` computed 74/32 → 2 tiles of 37px where
the reference has 2 of 36px. Every `round` pair failed by one pixel of edge.

### `background-position`'s three- and four-value grammar

`parse_background_position` took at most two tokens. `right 25px bottom 25%` is
four, and is a different thing from `right 25px` (which is one axis): each
offset is measured *in from* the edge keyword before it. `BackgroundComponent`
gained `far_edge` for exactly that — `right 25px` is 25px back from the free
space's end, not 25px from its start.

### What did not land, and why

**A gradient layer still fills its box.** `background-size`, `background-position`
and `background-repeat` are read for a `url()` layer and ignored for a gradient
one, which paints one rectangle over its clip. `background-repeat-space-2` is
that defect: its first box (a picture) now matches its reference exactly and its
second (a gradient) does not. `background_tile_geometry` was written so that
both paths can read it, and the gradient path was moved onto it — and **it made
`main` worse**, which is not a trade this phase was willing to make: eight
pairs went red, including every `background-*-root` page. The root element's
layers are painted twice (once by `DrawCanvasCommand` for the propagated canvas
and once through the box's own layer loop), so tiling the second copy painted
the gradient over the canvas in the wrong place and the pages went light blue
over the reference's white.

That is left **open**, with the geometry already in one place, rather than
shipped half-working. The obvious next step is to stop the root box from
re-painting layers the canvas already painted — `background_propagated` is
checked, `has_document_canvas` is not enough — and then turn the tiler on.

## The landing session's two points

Phase 952 was finished and green when the landing session tested it on 8
December 2026, in one binary with six other pull requests, against a tree of
`main`'s own. It sent the pull request back for three things: one pair that
`main` passed and this had started to fail, and two computed values that had
moved away from Chromium 158. Both are recorded here because they are the shape
of mistake this phase is most likely to make — accepting the value the page
wrote is not the same as painting the picture the page asked for, and the
corpus cannot tell the difference until the path underneath is right.

**The pair: `background-repeat-round-1c`.**
`css-backgrounds/background-repeat-round-1c.html` is 36px tiles in a 72px box,
twice over: once with `support/aqua-yellow-32x32.png` and once with a
`linear-gradient`. Two 36px tiles fill 72px, so `round` has nothing to do and
the reference — the same page with `repeat` in place of `repeat round` — is the
same picture. This phase had moved the gradient path onto
`background_tile_geometry` behind a `tiled_gradients` flag, and the flag was set
from a `background-size`, which *both* pages carry: the test tiled two stretched
tiles, the reference filled its box, and 5,135 pixels of the gradient differed.

The tiling is off again, `tiled_gradients` is `false`, and the comment in
`src/render/PaintCommand.cpp` says why at length, because turning it on is the
next phase's work and the next agent will be tempted. Three separate ways of
turning it on were measured and all three were worse:

| the flag set from | pairs this took red |
| :--- | :--- |
| a `background-size` | `background-margin-root`, `background-margin-transformed-root`, `background-margin-will-change-root`, `background-margin-iframe-root`, `background-attachment-margin-root-001`, `-002` |
| a `background-repeat` of `space`/`round` | `background-repeat-space-1a`, `-1c`, `-4`, `-5`, `-6`, `-7` |
| both | the six `-margin-root` pairs come back only if the box path also stops painting what the canvas painted; `round-1c` is still 5,135 pixels apart |

The two families fail for opposite reasons, which is the finding. The
`-margin-root` references scale one gradient over a 300px box and let it tile
across an 800×600 viewport, and the tiled div's layer clip *is* the viewport, so
one rectangle over the clip is the reference's picture. The
`-space-` references draw their spaced gradient with **flexbox**, which no
tiling of the gradient reproduces at all. And the canvas has no tiling of its
own — `DrawCanvasCommand` samples each gradient over the whole bitmap — so a
propagated gradient cannot be tiled until that changes first. The three parts
have to move together.

The pair passes now, but for the older reason: both sides fill their box, so
they agree. That is the honest state and it is why `round-1c` left the ledger
and the six `-space-` pairs stayed in it.

**The computed values.** A 374-answer page of `background-repeat` (and the other
background longhands) against Chromium 158: `main` answered 229, this phase
answered 249, and **two of the 22 it mended were losses** — `repeat repeat` read
back as `repeat repeat` where a browser says `repeat`, and
`repeat, space round` on one image read back whole where a browser keeps one
entry per image. Both are CSSOM's computed value, not the declaration: the
resolver now collapses the pair (`collapse_repeat` in `StyleResolver.cpp`) and
the read path folds a list to the number of images
(`src/js/DomStyleBindings.cpp`). That gives

| written | computed here, and in Chromium 158 |
| :--- | :--- |
| `repeat repeat` | `repeat` |
| `space space` | `space` |
| `round round` | `round` |
| `no-repeat repeat` | `repeat-y` |
| `repeat no-repeat` | `repeat-x` |
| `space, round` (one image) | `space` |
| `space, round` (two images) | `space, round` |

The list rule is one entry per image and is applied when the value is *read*,
not when it is set: the resolver keeps the list whole, because a
`background-image` later in the same rule may still name a second image. Section
6 of the suite holds all seven rows.

## Verified

```
$ make reftests
  502 pairs from 808 pages rendered once each: 362 agree, 140 disagree, 0 could not be graded

$ python3 tools/reftests/vendor.py --check
  web-platform-tests/wpt at d4717eda0cb87a9e36c0e15b11f0f43f266321f3 (from MANIFEST.txt, not from a request)
    881 files match the blob ids the manifest lists
    0 file(s) a vendored page names are absent

$ make -j2 build/test_suite && ./build/test_suite
  All 917 engine test suites passed successfully!

$ make diff-computed
  ok: every graded answer agrees, and the ledger is exact
```

`make reftests` was **357 agree / 145 disagree** at the start of this phase and
is **362 / 140** at the end. (An earlier revision of this document said 363 /
139. The landing session turned #952 back on 8 December 2026 for one pair and
two computed values that the first version of it broke; the fixes are recorded
below, and they moved the ledger one line the other way.) The ledger moved by
five lines and the pairs moved by twenty-four:

- **14 pairs that were in the ledger now pass** — the `space`/`round` families,
  `background-size-006`, `-021`, `-025`, `-027`, `-031`,
  `background-image-cover-zoomed-1` and `order-of-images`.
- **10 pairs that were *passing* now fail**, and every one of them was a false
  pass: they agreed with their references only because both boxes were missing
  the same image and painted the same fallback. `subpixel-repeat-no-repeat-mix`
  is the type — 20 pixels, largest single-channel delta 32/255, which is an
  image that now exists being one pixel off. A pair that passes for the wrong
  reason is worth less than a pair that fails for a good one, and this is the
  first phase whose corpus fix converted one into the other.

That conversion is the reason the ledger is the record and the ratio is not:
`ledger.txt` may only fall, a pair that starts passing fails the run until its
line is deleted, and a pair that starts failing is written down with the reason.
Both happened here and `make reftests-write` recorded both.

## Still open

- **The gradient layer.** Above: sized, positioned and tiled gradients. Six
  `background-repeat-space-*` pairs sit in the ledger because their references
  draw the spaced gradient with flexbox, and the gradient half of every
  `round` pair waits with them. It is blocked on the canvas learning to tile a
  propagated gradient *first* — see "The landing session's two points".
- **`background-repeat-round-2` and `-4`** differ by a fraction of a pixel per
  edge (608 and 8039 pixels, largest delta 255 on a nearly-equal channel): the
  accumulated rounding of a 33.33px tile against the reference's own arithmetic.
- **The rest of the family**: `background-size-009`, `-014`, `-029`, `-041`,
  `-042`, `-043`, `-044`, `-cover-003`, `-percentage-root`, `-with-negative-value`
  and `css3-background-size-001`.
- **118 → 104 named and unread.** The task file says 104 now.
