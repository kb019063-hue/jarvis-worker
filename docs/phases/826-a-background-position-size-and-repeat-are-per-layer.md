# Phase 826 — background-position, background-size and background-repeat are per layer

Task: row 52 of the Open tasks table's Still open — the shorthand's
position/size pairs, which the multiple-layers work (Phase 808) left open
because the position, size and repeat a layer needs were single-valued.
`background-attachment` and `background-clip: text` remain open. Agent
Bittern. Finding 826 records what the phase found besides the repair: a
parse-time validator whose grammar was narrower than the resolver's, and a
reftest pair whose pass was phony.

## 1. What was wrong

The shorthand flattened every layer's position, size and repeat into one
shared value, and the three longhands were single-valued, so a multi-layer
page could not position its layers differently — `background: url(a) 0 0,
url(b) 50% 50%` put both tiles at the same place. The shorthand's position
pair was not parsed at all: `background: url(x) no-repeat 50% 50%` kept the
tile at the default 0% 0% (which suite 662 pinned as the row's remaining
item).

## 2. The change

- **`include/litebird/css/StyleResolver.hpp`**: a `BackgroundSizeLayer`
  (mode plus the two components) and three per-layer lists —
  `background_position_x_layers`, `background_position_y_layers`,
  `background_size_layers`, `background_repeat_layers` — each repeating
  across the layer count the way the clip and origin lists do.
- **`src/css/StyleResolver.cpp`**: the three longhands accept comma lists,
  one entry per layer, an entry the grammar refuses dropping the whole
  declaration; the shorthand classifies each piece's tokens into an image,
  a `<bg-position>` (before the `/`), a `<bg-size>` (after it) and a
  repeat keyword — the slash is the first one outside parentheses (a
  colour's own alpha slash stays its own; a data URI's slashes stay part
  of its url() token) — emitting the full list with the initial value
  where a piece omitted one. A component in a unit the resolver reads (px,
  %, the unitless zero) is validated and its failure drops the whole
  declaration; a length in any other unit, or a position of more than two
  components, is left out of the pair entirely, the tile keeping its
  default position as it did before the pair was read (finding 826, third
  part).
- **`src/css/CssParser.cpp`**: the parse-time keyword validator knew
  `background-repeat` as one keyword and dropped a comma list before the
  resolver ever saw it; it now reads repeat like clip and origin, as a
  list of keywords (finding 826).
- **`src/render/PaintCommand.cpp`**: `emit_background_tiles` takes the
  layer index and resolves the layer's own position, size and repeat
  entries; the box path passes its layer's index, the canvas path the
  propagated layer's.

## 3. Verification

- `tests/suites/826-a-background-position-size-and-repeat-are-per-layer.cpp`
  over the Phase 662 render harness, with solid 2x2 tiles so every pin is a
  solid colour: three layers with their own positions showing red and green
  where one shared position would not; a per-layer `40px 40px` size filling
  the box under the top layer; a percentage position centering the tile;
  the shorthand's `10px 5px / 20px 20px` pair (spaced and attached forms);
  two layers through the shorthand, each with its own position; per-axis
  repeat (`no-repeat, repeat-x`) showing one red row; the longhand's bare
  number dropping its list, the shorthand leaving unowned units and
  3-4-value positions out (painting at the default, as before) while a
  px-and-bare-number mix drops the whole declaration; a colour whose alpha
  slash sits beside an image painting both; and the single-layer defaults
  unchanged.
- **Bite proof**: pinning the emitter's position resolution to entry 0
  fails the suite at the first per-layer pixel.
- The stale pin in suite 662 (the shorthand's ignored position pair) now
  asserts the centred tile Phase 826 paints.
- `make -j2 test`: **826 engine test suites passed**; `make
  render-conformance` **45016/45016**; conformance 1973/1973, js 1154/1158,
  dom 678/678, url 1188/1188, xml 1718/1718, wpt 9570/9824 with 0 unlisted,
  diff-trees 1500/1500, diff-xml 3000/3000, docs + numbers clean.
- Reftests: 332 pairs agree. One pair moved back into the ledger —
  `scroll-positioned-multiple-background-images` — because its old pass
  was phony (finding 826, second part); `make reftests-write` records it.
- Own suite under the sanitizer build: passes (after this push).

## 4. What is still open

`background-attachment` (the positioning-area change `fixed` needs — the
viewport — and `local`'s scroll-with-content) and `background-clip: text`;
position and size for gradient layers are still the clip box, not the
positioning area.
