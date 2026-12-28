# Phase 1504: the min sizes compute `auto` to zero unless the box is an item

`min-width` and `min-height` are `auto` in the cascade (CSS Sizing 3 §4.1) and
that is also how this engine answered them from `getComputedStyle`, on every
box. Chromium 158 computes the keyword to `0px` everywhere but on a **flex or
grid item**, where `auto` is the content-based minimum the layout alone can
find. So `getComputedStyle(div).minWidth` was `auto` on a plain block, a float,
a table cell and an `<img>`: 22 of the 24 readings below differed on `main`,
and a `min-height` read `auto` where a browser reads the zero.

Row 930's own list named it — "`min-width: auto` reads `auto` where `0px`" —
and this phase takes that bullet.

## What the two references answer

Measured in Chromium 158.0.8127.0 through `tools/watch/chrome.sh` on a 300px
block with `font: 10px/12px monospace`, the same script in both engines
(`/tmp/s1504/p{,c}.js`). Every reading is `minWidth/minHeight`:

| box | Chromium 158 | before | now |
| --- | --- | --- | --- |
| a block, and one that writes `min-width: auto; min-height: auto` | `0px/0px` | `auto/auto` | `0px/0px` |
| an inline `<span>`, an `inline-block` | `0px/0px` | `auto/auto` | `0px/0px` |
| a float, an absolutely positioned box | `0px/0px` | `auto/auto` | `0px/0px` |
| a table's `<td>` | `0px/0px` | `auto/auto` | `0px/0px` |
| an `<img>` | `0px/0px` | `auto/auto` | `0px/0px` |
| `display: contents`, `writing-mode: vertical-rl` | `0px/0px` | `auto/auto` | `0px/0px` |
| a flex item, a column flex item, a grid item | `auto/auto` | `auto/auto` | `auto/auto` |
| an `inline-flex` item, an `inline-grid` item, a vertical mode's flex item | `auto/auto` | `auto/auto` | `auto/auto` |
| a flex *container*, a grid *container* | `0px/0px` | `auto/auto` | `0px/0px` |
| the `::before` of a flex container | `auto/auto` | `auto/auto` | `auto/auto` |
| the `::before` of a flex item | `0px/0px` | `auto/auto` | `0px/0px` |
| `min-width: min-content` | `min-content/0px` | same | same |
| `min-width: red` (no value) | `0px/0px` | `auto/auto` | `0px/0px` |
| `min-width: 5px` in a class rule | `5px/0px` | same | same |
| `min-width: inherit` (no parent value) | `0px/0px` | `auto/auto` | `0px/0px` |

The generated box is the one that turns the rule round: a box is an item of the
box its *originating* element made, so a container's `::before` is an item and a
flex item's `::before` is not.

**`display: contents` is the case that took a send-back.** Virel trialed the
first push against Chromium (`tools/watch/try.sh`, 27 December 2026) and found
both halves of it wrong: a `<span>` inside a `contents` div inside a `flex`
container read `0px` here and `auto` in Chromium — a **loss**, since `main`
answered `auto` — and the `contents` div itself read `auto` where Chromium
answers `0px`. The element generates no box (CSS Display 3 §2.5), so it is no
item; its children's boxes stand where its own would have, so they are items of
the container it sits in, and the walk to the parent has to go *past* it:

| box | Chromium | first push | now |
| --- | --- | --- | --- |
| the `contents` div in a `flex` container | `0px/0px` | `auto/auto` | `0px/0px` |
| the `span` inside it | `auto/auto` | `0px/0px` | `auto/auto` |
| a `span` two `contents` levels down | `auto/auto` | `0px/0px` | `auto/auto` |
| the `contents` div in a `grid` container, and the `span` inside it | `0px/0px` / `auto/auto` | `auto/auto` / `0px/0px` | `0px/0px` / `auto/auto` |
| the `::before` of a `contents` element | `auto/auto` | `0px/0px` | `auto/auto` |

`element_is_flex_or_grid_item` and `generated_box_is_item` now share
`own_display` and walk past every `contents` ancestor to the first box that is
made; the suite pins the four readings above.

## The change

`computed_longhand` in `src/js/DomStyleBindings.cpp`, just before the value is
resolved: for `min-width` and `min-height` whose text is `auto`, the answer is
`0px` unless the box is an item — `element_is_flex_or_grid_item` for an
element, `generated_box_is_item` for a generated box, two helpers Phase 930
already had for the used-size reads. Nothing else moves: only the keyword is
answered differently, so a written length, `min-content`, a refused value and an
inherited one read what they read before, and the layout is untouched (it reads
the cascade's own `ComputedStyle`, not this text).

## The DOM corpus

`tests/dom-conformance/style.dat` asked `min-width` and `min-height` of an
element nobody declared, in its case "a property nobody declared has its
initial value", and that case's expectation is jsdom's — which answers `auto`,
the keyword, because it lays nothing out. The browser answers `0px`, and CI's
DOM floor is 678 of 678, so this is one of the points `tests/dom-conformance/README.md`
says the corpus does not record: the two properties were taken out of that case
(its expectation re-recorded from jsdom) and the browser's answer is asserted in
the suite below, the way Phase 1291 took `margin-left: auto` out of the same
file. The full corpus is 678 of 678 again, and `--reference` still agrees with
jsdom on every expectation.

## What it does not do

- **`min-inline-size` and `min-block-size`** read nothing when nothing was
  declared, and a logical declaration does not reach its physical partner:
  `min-inline-size: 11px` in a horizontal mode reads `min-width: auto` here and
  `11px` in Chromium, and `getComputedStyle(el).minInlineSize` is `""` where
  Chromium answers `0px` or `auto` by the rule above. That is the same question
  row 781 asks of the logical insets, and it wants its own measurement — the
  axis each one takes in a vertical writing mode is part of it.
- The rest of row 930 stands: the used sizes of a grown flex item, a vertical
  writing mode's axes, the `-webkit-` display keywords, the lengths the cascade
  does not know (`lh`, `cap`, `ic`) and the user-agent sheet's margins.

## Where it runs

`tests/suites/1504-the-min-sizes-compute-auto-to-zero-unless-an-item.cpp`, whose
five groups are the tables' readings: ten boxes that answer the zero, eight
items and containers, the two generated boxes, the four `display: contents`
boxes the send-back measured, and the four values that keep their own answer.
