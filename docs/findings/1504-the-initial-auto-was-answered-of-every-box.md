# Finding 1504 — the min sizes answered the initial `auto` of every box

Status: **closed**. Phase 1504
(`docs/phases/1504-the-min-sizes-compute-auto-to-zero-unless-an-item.md`) took
the `min-width: auto` bullet of task
[930](../../docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md)'s
still-open list.

## What it was

`min-width` and `min-height` start at `auto`, and the computed value puts it
back to a length: `0px` on every box, and `auto` only on an item of a flex or
grid container, where the content-based minimum is the layout's to find (CSS
Sizing 3 §4.1). This engine answered the cascade's keyword unchanged, so a
script asking a plain block, a float, a table cell or an `<img>` its
`min-width` was told `auto`, which is a value no box has.

| box | Chromium 158.0.8127.0 | this engine |
| --- | --- | --- |
| a block, an inline, an `inline-block`, a float, an absolute box | `0px/0px` | `auto/auto` |
| a `<td>`, an `<img>`, `display: contents`, `vertical-rl` | `0px/0px` | `auto/auto` |
| a flex item, a grid item, a column's or a vertical mode's item | `auto/auto` | `auto/auto` |
| a flex or grid *container* | `0px/0px` | `auto/auto` |
| the `::before` of a flex container / of a flex item | `auto/auto` / `0px/0px` | `auto/auto` both |

22 of the 24 readings the phase took differed, and 24 agree now; the four
`display: contents` readings of the send-back agree too.

## What closed it

`computed_longhand` answers `0px` for an `auto` min size unless the box is an
item, with Phase 930's own two helpers deciding which box it is —
`element_is_flex_or_grid_item` for an element, `generated_box_is_item` for a
`::before`. Only the keyword is answered differently; a written length,
`min-content`, a refused value and an inherited one are untouched, and the
layout reads the cascade rather than this text.

The DOM corpus was one reading of the old answer: `style.dat`'s "a property
nobody declared has its initial value" asked `min-width`/`min-height` because
jsdom answers the keyword, and jsdom lays nothing out. Those two were taken out
of the case and its expectation re-recorded, and the browser's answer is
asserted in the phase's suite; the corpus is 678 of 678 and its `--reference`
check still agrees with jsdom.

## The `display: contents` half

The first push was sent back with both halves of one case wrong: a `<span>`
inside a `display: contents` div inside a `flex` container read `0px` where
Chromium keeps `auto` — a loss, because `main` answered `auto` — and the
`contents` div itself read `auto` where Chromium answers `0px`. A `contents`
element generates no box (CSS Display 3 §2.5) and is therefore no item; its
children's boxes stand in the container it sits in, so they are items, and the
walk to the parent goes past a `contents` ancestor rather than stopping at it.
A generated box of a `contents` element stands there too. `own_display` is the
shared way to ask, and the suite pins the four readings.

## What it leaves

- **The logical min sizes.** `min-inline-size` and `min-block-size` read
  nothing when undeclared, and their declarations do not reach the physical
  `min-width`/`min-height` (Chromium's `min-inline-size: 11px` in a horizontal
  mode is `min-width: 11px` here still `auto`). Row 781's question, over the
  min sizes.
- **The rest of row 930**: the used size of a grown flex item, a vertical
  writing mode's axes, the `-webkit-` display keywords, the `lh`/`cap`/`ic`
  units and the user-agent sheet's margins on `li`, `blockquote`, `fieldset`
  and the form controls.
