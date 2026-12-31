# Phase 1584: a logical size declaration sizes the box

`inline-size`, `block-size`, `min-inline-size`, `max-inline-size`,
`min-block-size` and `max-block-size` are the physical size properties on the
writing mode's axes (CSS Logical 1 §4, CSS Writing Modes 3 §6): `inline-size` is
the width in `horizontal-tb` and the height in a vertical mode, `block-size` the
other way round, and the same for the two bounds. The engine's cascade knew the
six physical names and none of the six logical ones, so a page that sized a box
in the logical spelling got a box nobody sized — and `getComputedStyle`'s
`inlineSize`/`blockSize` answered `auto` where a browser answers the length the
layout made.

This is row 930's used-size family: Phase 1547 gave the logical names their
computed values, and this phase makes the declaration reach the box and the two
reads answer it.

## What the two references answer

Measured in Chromium 158.0.8127.0 through `tools/watch/chrome.sh` and in this
engine with the same script (`/tmp/us2/p{,c}.js`), on a 300px block with
`font: 10px/12px monospace` and one character of text; each cell is
`rect.width x rect.height`, then the computed `width/height`, then
`inlineSize/blockSize`:

| declarations | Chromium | before | now |
| --- | --- | --- | --- |
| `inline-size: 50px` | `50x12 50px/12px 50px/12px` | `300x12 300px/12px 50px/auto` | Chromium |
| `block-size: 25px` | `300x25 300px/25px 300px/25px` | `300x12 300px/12px auto/25px` | Chromium |
| `display: inline-block; inline-size: 50px` | `50x12 50px/12px 50px/12px` | `6.02x12 6.02px/12px 50px/auto` | Chromium |
| `max-inline-size: 40px` | `40x12 40px/12px 40px/12px` | `300x12 300px/12px auto/auto` | Chromium |
| `width: 10px; min-inline-size: 40px` | `40x12 40px/12px 40px/12px` | `10x12 10px/12px auto/auto` | Chromium |
| `min-block-size: 40px` | `300x40 300px/40px 300px/40px` | `300x12 300px/12px auto/auto` | Chromium |
| `max-block-size: 5px` | `300x5 300px/5px 300px/5px` | `300x12 300px/12px auto/auto` | Chromium |
| `min-block-size: 40px` on an empty box | `300x40 300px/40px 300px/40px` | `300x0 300px/0px auto/auto` | Chromium |
| `writing-mode: vertical-rl; inline-size: 50px` | `12x50 12px/50px 50px/12px` | `300x12 300px/12px 50px/auto` | `300x50 300px/50px 50px/300px` |
| `writing-mode: vertical-rl; block-size: 25px` | `25x6.03 25px/6.03px 6.03px/25px` | `300x12 300px/12px auto/25px` | `25x12 25px/12px 12px/25px` |
| `inline-size: 50px; writing-mode: vertical-rl` | `12x50 12px/50px 50px/12px` | `300x12 300px/12px 50px/auto` | `300x50 300px/50px 50px/300px` |

The last three rows are right on the axis the declaration names and wrong on the
other one, because this engine's layout is horizontal: a vertical element's
block still takes the containing block's width and its text is measured as if
the line ran across. That is row 930's own vertical-mode bullet, and the two
readings the phase claims there — the mapped axis and its `inlineSize`/
`blockSize` — agree with Chromium.

## The change

- **`logical_size_physical`** in `src/css/StyleResolver.cpp`, beside the inset
  side table: the physical name any of the six logical ones stands for, by
  writing mode (the inline axis is horizontal in `horizontal-tb` and its legacy
  spellings, vertical in every other mode).
- **`apply_longhand`** takes its property by value and maps the name at the top,
  so every branch below — the percentage deferral, the `calc()` halves, the
  keywords, `inherit` — reads the property the box is actually sized by.
- **`m_cascade_writing_mode`**, set for the length of one resolve by
  `last_writing_mode` (the last `writing-mode` among the declarations that will
  be replayed, else the inherited one) and restored after, as `m_inherit_parent`
  already is: the mode an element *ends* with decides the axis, so
  `inline-size: 50px; writing-mode: vertical-rl` and the reverse order lay out
  the same, which is what Chromium does and what a mode read as the cascade
  reaches it would not.
- **`computed_longhand`** in `src/js/DomStyleBindings.cpp`: the used-size branch
  that answers `width`/`height` now answers `inline-size`/`block-size` too,
  passing the axis the writing mode gives it to `used_content_size`.

## What it does not do

- **A vertical writing mode's other axis.** The three rows above are the
  evidence, and row 930 already holds the whole bullet: the engine lays every
  block out horizontally.
- **`writing-mode` from a shorthand or `all: initial`.** The mode is read from
  the declarations that name it; nothing else sets it today, and a UA-sheet
  spelling would be the one to look at if that changes.

## Where it runs

`tests/suites/1584-a-logical-size-declaration-sizes-the-box.cpp`: eleven boxes,
the seven of `horizontal-tb` whole and the four vertical readings on the axis
the declaration names.
