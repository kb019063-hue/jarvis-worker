# Phase 1547: the min and max sizes are one family in both spellings

A size bound has two spellings: `min-width`/`min-height` and
`min-inline-size`/`min-block-size`, and the same for `max-`. They are one value
in two names (CSS Logical 1 §4) — `min-inline-size: 11px` in a horizontal mode
*is* `min-width: 11px`, whichever name a script asks — and the inline axis is
the vertical one in every other writing mode (CSS Writing Modes 3 §6), so the
same declaration is the height there.

This engine treated them as four unrelated properties: a logical declaration
answered its own name and nothing else (`min-inline-size: 11px` read
`min-width: 0px`), a logical name nobody declared read `""` where Chromium
answers the initial value, and the four `max-` bounds read `""` where Chromium
answers `none`. Phase 1504 took this bullet as far as the `auto` of the
physical pair and wrote the logical half down as open.

## What the two references answer

Measured in Chromium 158.0.8127.0 through `tools/watch/chrome.sh` and in this
engine with the same script (`/tmp/lg/p{,c}.js`, `/tmp/lg2/p{,c}.js`), on a
300px block with `font: 10px/12px monospace`. Each cell is
`minWidth,minHeight,minInlineSize,minBlockSize`:

| declarations | Chromium | before | now |
| --- | --- | --- | --- |
| nothing | `0px,0px,0px,0px` | `0px,0px,,` | `0px,0px,0px,0px` |
| `min-inline-size: 11px; min-block-size: 21px` | `11px,21px,11px,21px` | `0px,0px,11px,21px` | same as Chromium |
| `min-width: 10px; min-height: 20px` | `10px,20px,10px,20px` | `10px,20px,,` | same |
| `min-width: 10px; min-inline-size: 11px` | `11px,0px,11px,0px` | `10px,0px,11px,` | same |
| `min-inline-size: 11px; min-width: 10px` | `10px,0px,10px,0px` | `10px,0px,11px,` | same |
| `vertical-rl` + the logical pair | `21px,11px,11px,21px` | `0px,0px,11px,21px` | same |
| `vertical-rl` + the physical pair | `10px,20px,20px,10px` | `10px,20px,,` | same |
| `vertical-lr` + the logical pair | `21px,11px,11px,21px` | `0px,0px,11px,21px` | same |

and the `max-` four (`maxWidth,maxHeight,maxInlineSize,maxBlockSize`):

| declarations | Chromium | before | now |
| --- | --- | --- | --- |
| nothing | `none,none,none,none` | `none,none,,` | `none,none,none,none` |
| `max-inline-size: 11px; max-block-size: 21px` | `11px,21px,11px,21px` | `none,none,11px,21px` | same |
| the same under `vertical-rl` | `21px,11px,11px,21px` | `none,none,11px,21px` | same |
| `max-width: 10px; max-inline-size: 11px` | `11px,none,11px,none` | `10px,none,11px,` | same |
| `max-inline-size: 11px; max-width: 10px` | `10px,none,10px,none` | `10px,none,11px,` | same |

The item rule Phase 1504 gave the physical pair follows the names through:
on a flex item `min-inline-size: auto; min-block-size: auto` reads `auto` four
times, an undeclared item reads `auto` four times with `max` `none` twice, and a
vertical mode's item with `min-inline-size: 5px` reads `auto,5px,5px,auto`. A
written percentage, a `calc()` and `min-content` cross the alias unchanged
(`min-inline-size: 25%` → `25%,0px,25%,0px`; `min-block-size: calc(10px + 5px)`
→ `0px,15px,0px,15px`; `min-inline-size: min-content` → `min-content,0px,min-content,0px`).

## The change

`src/js/DomStyleBindings.cpp`:

- **`size_bound_partner`**, beside `inset_partner` and `margin_padding_partner`:
  the one physical partner of any of the eight names, by writing mode — the
  inline axis is horizontal in `horizontal-tb` (and the legacy `lr`/`rl`/`tb`
  spellings the insets already accept) and vertical in every other mode.
- **A redirect in `computed_longhand`**, the shape Phases 809 and 917 gave the
  margins and the insets: the declaration applied last answers both names, and
  a *logical* name that nothing declared answers its physical partner — which
  is where the initial `auto` lives.
- **The Phase 1504 rule widened** from `min-width`/`min-height` to the four
  min names, so an `auto` that arrives through a logical declaration is the
  zero too (on a flex or grid item it stays `auto`).

`max-inline-size`/`max-block-size` come out of the same table with no extra
code: their partner is a `max-` name whose initial value is `none`.

## What it does not do

- **`inline-size`/`block-size`** are not touched. Their computed value is the
  *used* size — Chromium reads `300px` for a block's `inlineSize` and `21px`
  for a `block-size: auto` box’s — which needs the layout, and that is row 930's
  used-size family, not the declaration's own text.
- The **used `width`/`height` of a box with a `min-height`** and the used sizes
  in a vertical writing mode stay as row 930 lists them.

## Where it runs

`tests/suites/1547-the-min-and-max-sizes-are-one-family-in-both-spellings.cpp`:
four groups, 33 readings — the min pair in `horizontal-tb` and in both vertical
modes, the max pair with the same orders, and the item rule and the four
value shapes crossing the alias.
