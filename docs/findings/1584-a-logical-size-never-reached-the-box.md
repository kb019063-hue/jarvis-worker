# Finding 1584 — a logical size never reached the box

Status: **closed**. Phase 1584
(`docs/phases/1584-a-logical-size-declaration-sizes-the-box.md`) took row
[930](../../docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md)'s
logical size names, the half Phase 1547 left: that phase gave
`min-inline-size` and its three siblings their computed values, and this one
makes the declaration size the box and the two reads answer it.

## What it was

Six declarations the cascade did not know at all:

| declaration | Chromium 158.0.8127.0 | this engine |
| --- | --- | --- |
| `inline-size: 50px` on a 300px block | the box is 50 wide | 300 wide — the declaration was dropped |
| `max-inline-size: 40px` | 40 wide | 300 wide |
| `width: 10px; min-inline-size: 40px` | 40 wide (the bound wins) | 10 wide |
| `min-block-size: 40px`, and on an empty box | 40 tall | 12 tall, and 0 tall when empty |
| `getComputedStyle(el).inlineSize` | the used width | `auto` |
| `getComputedStyle(el).blockSize` | the used height | `auto` |

The engine's own layout reads the physical names, so the box a page asked for
was never made. Phase 1547 had fixed the *reads* of the logical min and max
names in the style object, which made the disagreement easy to miss: the value
read back right while the box was the wrong size.

## What closed it

`logical_size_physical` maps any of the six names onto its physical partner by
writing mode, and `apply_longhand` renames the property before any branch reads
it — so percentages, `calc()`, keywords and `inherit` behave exactly as they do
for the physical spelling. The mode is the one the element's cascade *ends*
with, worked out from the declarations before they are replayed
(`m_cascade_writing_mode`, restored like `m_inherit_parent`), because Chromium
lays `inline-size: 50px; writing-mode: vertical-rl` out the same as the reverse
order and a mode read as the cascade reaches it would not. On the read side the
used-size branch now answers `inline-size`/`block-size` as well, passing the
axis the mode gives it.

Eleven boxes measured against Chromium: the seven in `horizontal-tb` agree
whole, and the four vertical readings agree on the axis the declaration names.

## What it leaves

- **A vertical writing mode's layout.** `writing-mode: vertical-rl` with a
  logical size gets the right axis and the wrong other one (the block still
  takes the containing block's width, the text is measured across): row 930's
  own bullet, which needs the vertical formatting context rather than an alias.
- A `writing-mode` set by something other than a declaration of that name — a
  shorthand, a UA sheet spelling — is not read by `last_writing_mode`.
