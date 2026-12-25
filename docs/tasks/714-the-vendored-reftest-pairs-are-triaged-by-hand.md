# The vendored reftest pairs are triaged by hand

**Reftest pairs from web-platform-tests, graded by pixel agreement since Phase
714** ([phase](../phases/714-a-corpus-of-pages-nobody-here-wrote.md),
[finding](../findings/714-the-engine-disagreed-with-itself-on-199-pairs.md)):
`tools/reftests/vendor.py` pins 856 files of `css/css-color` and
`css/css-backgrounds` at `d4717eda0cb8`, `tools/reftests/run_reftests.py` paints
each test and each reference with the same binary and requires the pixels to agree
(or to part, for `rel="mismatch"`), and `ledger.txt` records the 189 pairs that
do not. 313 of 502 agree, in 44 seconds, with no network and no reference
engine. Five of the failing families are read to a cause in the finding: the
system-colour keywords that `@supports` accepts and `StyleResolver` drops (23),
`hsl()` clamping an out-of-range component that the reference page converts (5,
of which Phase 722 fixed the three that are about colour, `hsl-009`, `hsl-010`
and `hsl-011`: [phase](../phases/722-hsl-converts-an-out-of-range-component.md),
[finding](../findings/722-hsl-converts-an-out-of-range-component.md), and
Phase 736 the two that were a painted edge — with five more pairs that were
the same one-pixel edge, `t41-html4-keywords-a`, `t421-rgb-clip-outside-gamut-b`,
`t422-rgba-clip-outside-device-gamut-b`, `t422-rgba-values-meaning-b` and
`t43-svg-keywords-a`: [phase](../phases/736-a-rectangle-is-painted-from-its-edges.md),
[finding](../findings/736-a-rectangle-is-painted-from-its-edges.md)),
`background-clip`'s initial value clipping short (12, of which 10
are fixed in [Phase 741](../phases/741-background-clip-initial-value-paints-the-border-box.md),
[finding](../findings/741-background-clip-was-parsed-and-never-read.md): the
colour and the gradient paint the border box, and the list is read per layer;
the rest are rounded corners, images, `text` and blend modes),
`background-origin` beside it (7; one is fixed in
[Phase 759](../phases/759-background-origin-positions-the-image.md), [finding](../findings/759-background-origin-was-parsed-and-never-read.md)
and the rest wait on [the static position of an absolutely positioned box](759-absolutely-positioned-boxes-ignore-their-static-position.md)
and `background-origin: inherit` and `background-clip: inherit` are fixed in [Phase 942](../phases/942-background-clip-and-origin-take-inherit.md), [finding 942](../findings/942-the-parser-refused-inherit-on-two-background-longhands.md); the `background` shorthand with `inherit` is in [Phase 1021](../phases/1021-background-shorthand-takes-inherit.md), [finding 1021](../findings/1021-the-background-shorthand-refused-inherit.md), with the inline `background-color` gap recorded there), and PNG `iCCP` profiles
ignored (4).

**Still open:**

- **102 pairs are named and unread.** `make reftests` prints 40 of them and
  `--explain <test>` says what one pair paints; a fix is worth more than a
  pattern here, because a `glob:` over a family forgives the pairs it does not
  understand. (144 when the finding was written, of which five were the
  one-pixel edge Phase 736 fixed, and 21 the system colours Phase 937 gave a
  table to -- `docs/phases/937-the-deprecated-system-colours.md`, the
  `deprecated-sameas-*` family, 166 lines of the ledger down to 145; and 4 net,
  14 fixed and 10 that had been passing only because their pictures were
  missing, the `space`/`round` work of Phase 952 -- `docs/phases/952-space-and-round-and-a-corpus-missing-its-images.md`,
  which also found that `vendor.py` matched no `url()` and so had never fetched
  the support images 27 of those pairs were waiting on: ledger 145 down to 140,
  corpus 856 files up to 881.)
- **Gradient background tiling is partially fixed.** Phase 1303 routes
  gradients with non-default size, position or repeat through
  `background_tile_geometry`, while keeping default gradients and full-viewport
  clips on the prior whole-rectangle path. Six pairs now agree:
  `background-repeat-space-1a`, `-1c`, `-4`, `-5`, `-6` and `-7` ([phase](../phases/1303-gradient-backgrounds-use-tile-geometry.md),
  [finding](../findings/1303-the-gradient-path-left-background-tile-properties-unread.md)).
  The ledger run grades 373/502 pairs as agreeing. **Still open:**
  `background-repeat-space-1b`, `-2`, `-3` and other named background-size and
  repeat pairs; the task remains open.
- **The painted edge is fixed.** `hsl-clamp-negative-saturation` and
  `hsla-clamp-negative-saturation` used to differ from their references in the
  pixel column `x = 112`, where two table cells painted beside each other ended
  one pixel short of the reference's one cell that spans them.
  `BitmapRenderer.cpp` truncated a rectangle's `x` and its `width` separately
  (`fill_rect(int(tr.x), int(tr.y), int(tr.width), int(tr.height))`), so
  `[8, 60.8)` and `[60.8, 113.6)` painted `[8, 60)` and `[60, 112)` while
  `[8, 113.6)` painted `[8, 113)`. Phase 736 rounds each edge on its own, in
  the solid fill, the gradient of the same rectangle and the border box; it
  moved 58,533 pixels on 85 of the corpus's 844 pages and no pair the other
  way. A pixel's coverage is still all or nothing: anti-aliased rectangle
  edges are not painted.
- **Four `mismatch` pairs is too few.** `css/css-color` and `css/css-backgrounds`
  contain only four, and they are the corpus's own negative controls; the
  `discrimination` sample (100 of 120 non-partner couples paint apart) is the
  substitute, and it is weaker. A set with more `rel="mismatch"` tests —
  `css/css-masking`, `css/css-text-decor`, `html/rendering` — would strengthen
  the oracle without touching the engine.
- **Twenty-odd CSS areas are not vendored.** `css/css-borders`,
  `css/css-display`, `css/css-flexbox`, `css/css-fonts`, `css/css-text`,
  `css/css-ui` and the rest are the same shape of test; `vendor.py`'s `SETS` is a
  list of two and each addition is a `make reftests-write` away. Fonts and text
  are the areas where the shared-renderer argument is weakest, so they want a
  look at which of their pairs depend on a downloaded font before they are added.
- **`animations/`, `hidpi/`, `parsing/` and `crashtests/` are left where they
  are** (see `tests/wpt-reftests/README.md` for each reason), which is four
  questions the oracle cannot ask yet; `crashtests/` in particular wants no
  reference at all and would be cheap.
- **The `--render-png` contract has a unit suite since Phase 738**
  ([phase](../phases/738-the-render-png-contract.md),
  [finding](../findings/738-the-png-writer-was-not-pinned-to-the-renderer.md)):
  `tests/suites/738-the-render-png-contract.cpp` walks `src/main.cpp`'s
  `--render-png` path and pins the pixels the writer emits to the pixels the
  renderer painted, the in-memory `encode_png`/`decode_png` pair beside it, and
  a file that is not a PNG to fail to decode — what Phase 704's
  `tests/suites/704-*.cpp` did for `--dump-layout`. **Phase 1308**
  ([phase](../phases/1308-render-png-stored-deflate-output.md),
  [finding](../findings/1308-the-render-png-stored-deflate-cost-was-unpinned.md))
  pins the separate output-size contract: an 800×600 RGBA image has 1,920,600
  scanline bytes, 30 stored blocks, a 1,920,756-byte IDAT, and a 1,920,813-byte
  PNG. `tests/suites/1308-render-png-stored-deflate-output.cpp` checks its
  dimensions, IDAT header and size. It measures and pins the current cost; it
  does not change the encoder or reduce the file size.
- **Re-vendoring is manual.** `WPT_REF` is an environment default of `master`,
  and `MANIFEST.txt` records the sha actually read; nothing asks whether the
  pinned commit is the one the ledger was written against, so a re-vendor must
  come with a re-write in the same pull request.

## Files

`tools/reftests/vendor.py`, `tools/reftests/pin.py`, `tools/reftests/run_reftests.py`,
`tests/wpt-reftests/`, `Makefile`, `.github/workflows/ci.yml`

## Described in

`docs/phases/714-a-corpus-of-nobody-here-wrote.md`,
`docs/findings/714-the-engine-disagreed-with-itself-on-199-pairs.md`,
`docs/phases/738-the-render-png-contract.md`,
`docs/findings/738-the-png-writer-was-not-pinned-to-the-renderer.md`,
`tests/wpt-reftests/README.md`; CSS Color 4 §clamping and §deprecated system
colours, CSS Backgrounds 3 §3.7 (the painting area), the PNG specification §4.8
(`iCCP`), and the web-platform-tests reftest harness's own rule for
`rel=match`.

## Note

`make reftests` needs only `build/litebird`. To look at one pair:
`python3 tools/reftests/run_reftests.py --explain css-color/hsl-009.html`. To
add an area: put it in `SETS` in `vendor.py`, run it, and re-write the ledger —
the pin gate is what makes that the only way in.
