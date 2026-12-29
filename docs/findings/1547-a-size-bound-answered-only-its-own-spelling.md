# Finding 1547 — a size bound answered only its own spelling

Status: **closed**. Phase 1547
(`docs/phases/1547-the-min-and-max-sizes-are-one-family-in-both-spellings.md`)
took the logical half of row
[930](../../docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md)'s
`min-width: auto` bullet, which Phase 1504 had mended on the physical side and
written down as open.

## What it was

`min-inline-size`, `min-block-size`, `max-inline-size` and `max-block-size` are
the same values as `min-width`/`min-height` and `max-width`/`max-height`, in the
writing mode's axes (CSS Logical 1 §4). This engine kept them as four unrelated
properties:

| asked | Chromium 158.0.8127.0 | this engine |
| --- | --- | --- |
| `min-inline-size: 11px`, then `min-width` | `11px` | `0px` |
| `min-width: 10px`, then `min-inline-size` | `10px` | `10px`, and `minInlineSize: 11px` beside it |
| `min-inline-size` nobody declared | `0px`, or `auto` on a flex or grid item | `""` |
| `max-inline-size` nobody declared | `none` | `""` |
| `writing-mode: vertical-rl; min-inline-size: 11px` | `min-height: 11px` | the logical name only, `min-height: 0px` |

The engine's own layout reads the physical names, so a page that set a logical
bound laid out as if it had set none — while reading the value back looked
right, which is why the differentials never asked it.

## What closed it

`size_bound_partner` (beside the inset and margin tables) maps any of the eight
names to its physical partner by writing mode, and `computed_longhand` redirects
the same way Phases 809 and 917 do for margins and insets: the last declaration
wins in the shared slot, and a logical name with no declaration of its own
answers the physical one — where the initial `auto` (and Phase 1504's zero) or
`none` lives. Phase 1504's `auto` rule widened to the four min names so an
`auto` written in the logical spelling is the zero as well.

33 readings across the two pages agree with Chromium now: the min pair in
`horizontal-tb`, `vertical-rl` and `vertical-lr`, the max pair with both
declaration orders, the flex-item answers, and a percentage, a `calc()` and
`min-content` crossing the alias.

## What it leaves

- **`inline-size`/`block-size`** answer the *used* size in Chromium (`300px`,
  `21px` for a `block-size: auto` box), which is the layout's to say — row
  930's used-size family, not this row.
- The used `width`/`height` of a box whose only bound is a `min-height`, and the
  used sizes of a vertical writing mode's box, stay as row 930 lists them.
- The `::before`-style generated boxes of a `display: contents` element with a
  logical bound were not measured apart from the item rule above.
