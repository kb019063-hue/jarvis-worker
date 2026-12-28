# Phase 994: a computed inset is the used length, and a `vertical-rl` block starts at its right

## What was wrong

Two defects, both measured on `main` at `a7a3bce` against Chromium 158, and both
in the same subject: where layout puts an absolutely positioned box and what
`getComputedStyle` says about it afterwards.

**A box with no inset across a `vertical-rl` block stood at the left.** With a
400x200 containing block at the origin:

| the box | here, before | Chromium |
| :--- | :--- | :--- |
| `position:absolute; width:50px; height:20px` in a `vertical-rl` block | `left: 0` | `left: 350` |
| the same, in a `vertical-rl; direction:rtl` block | `left: 0` | `left: 350` |
| the same, in a horizontal block | `left: 0` | `left: 0` |

**`getComputedStyle` read `auto` for the insets of a positioned box.** CSSOM's
resolved value for `top`, `right`, `bottom` and `left` is the *used* length, the
same rule this engine already applies to `width` and `height`. Here only a
written inset answered, and the far side kept `auto`:

| the box, in a 400x200 containing block | insets read (l, t, r, b) | Chromium |
| :--- | :--- | :--- |
| `top:10px; left:10px` | `10px 10px auto auto` | `10px 10px 340px 170px` |
| no inset | `auto auto auto auto` | `0px 0px 350px 180px` |
| `inset-inline-start:10px` | `10px auto auto auto` | `10px 0px 340px 180px` |
| `inset-inline-end:10px` | `auto auto 10px auto` | `340px 0px 10px 180px` |
| a box in the flow (`width:100px`) | `auto auto auto auto` | `auto auto auto auto` |

## The fix

### The used insets, kept where the layout solved them

`LayoutBox::resolve_out_of_flow_positions` already computes, for every
out-of-flow box, the `x` and `y` it places the box at, and it has the containing
block and the resolved border, padding and margin in hand. It now derives all
four insets from that and hands them to the element (`Element::set_used_insets`),
which keeps them in the `Rare` side-struct it already has for layout border and
padding.

**Nothing was added to `LayoutBox`.** The class sits at 392 bytes against the
`sizeof(LayoutBox) < 400` guard that `tests/suites/423` enforces, and a stored
`Rect` plus a presence flag took it to 408. `Element::Rare` is already lazily
allocated and costs the common element nothing, so that is where the four floats
live.

The far edge is derived rather than read back: `right` is the containing block's
width minus the near inset and the box's own outer width. That is what a browser
reports for a box whose two sides are both written, and it is the only answer for
a box whose `right` was never written at all.

`getComputedStyle` reads them back in `computed_value`, beside the `width` and
`height` branch that resolves to a used value for the same reason. Two guards
make it safe:

- **`block.orphan` and `block.generated`.** A pseudo-element's box is not the
  element's box. Without that guard, `::backdrop` (which is `position:fixed` with
  four zero insets in the UA sheet) started reading the *dialog's* used insets and
  answered `auto` where `tests/suites/776` — and Chromium — answer `0px`.
- **`has_layout_box()`.** A box the layout never placed keeps CSSOM's computed
  `auto`, which is what a browser reads for a box in the flow.

### The static position follows the block axis

`resolve_out_of_flow_positions` recorded only a *vertical* static offset, and took
`x` from the parent's content origin. That is the line start of a horizontal
block. Across a vertical writing mode the block axis runs horizontally, so the
static position is the **block-start edge**: the right one for `vertical-rl`, the
left one for `vertical-lr`. The box's stored `writing_mode` names which, and the
pass now branches on it. Nothing is stored for it, so the byte budget is
untouched.

## Verification

The suite is `tests/suites/994-computed-insets-of-a-positioned-box.cpp`, five
assertions on the resolved insets and two on the static position. It is **red on
`a7a3bce` at its first assertion** and passes with the change.

Every expected string in the suite is Chromium 158's, measured through
`puppeteer-core` against the vendored `@sparticuz/chromium` 158 build on the same
markup (`build/reference`), not reasoned from the specification.

One thing worth recording for the next suite that reads layout: **a `TestPage`
that is given a whole page through `page.load()` never lays it out.** The
document installed a layout updater over an empty tree and the tree version it
recorded is the one it later sees, so `ensure_layout` returns immediately and
`getBoundingClientRect()` answers `0` for everything. Building the tree by script
— `document.createElement`, `appendChild` — after the page exists does lay it
out. Suites 755 and 892 do this and are the pattern to copy.

## The second send-back: a layout the page has left

The stored insets describe the layout *as it last ran*. Some changes reach the
cascade without reaching the layout, so the box the insets belong to is not the
box the page has: `hidden` on the box, on its block or on any ancestor, and
`insertRule`, which the second send-back of 10 December found on its ins3 page
(150 lines of 2,593). `ensure_layout` compares the tree version, and a
stylesheet edit does not move it; `main` does not re-lay-out after either, so
its `getBoundingClientRect()` of such a box is stale too. Answering the stored
insets there is answering a box the page no longer has.

`used_insets_of` now asks the cascade first (`cascade_keeps_box_out_of_flow`):
the computed `position` is `absolute` or `fixed` **now**, and neither the box
nor an ancestor computes `display: none`. Only then are the stored insets
answered; otherwise the ordinary computed path does, which is what Chromium
answers — the declared inset as written, `%` as `%`, `auto` where nothing is
declared (`10px auto auto 11px`, `10% 20% auto auto`).

The other half of the mend — making `hidden` and `insertRule` mark layout
stale, which would mend the stale rectangle too — is not taken: `ensure_layout`
has one notion of freshness, the tree version, and giving it a second (a style
generation) is a change to layout scheduling rather than to this row. The stale
rectangle stays as wrong as it is on `main`, and wants a row of its own.

Every door was checked against Chromium 158 through `tools/watch/try.sh`:

| page | lines | `main` differs | with it | mended | LOST |
|---|---|---|---|---|---|
| ins (5 positions × 19 inset sets × 4 sizes × 8 blocks) | 9,441 | 5,229 | 4,686 | 543 | 0 |
| ins2 (wider insets, sizes, blocks) | 28,469 | 18,972 | 17,607 | 1,365 | 0 |
| ins3 (the box changed after it is placed) | 2,593 | 1,336 | 1,324 | 12 | **0** (was 150) |
| doors (the doors below, none of them on ins3) | 53 | — | — | — | 0 |

The generators are `probes/gen_ins.py`, `probes/gen_ins2.py`, `probes/gen_ins3.py`
and `probes/doors.py` (Lander's three, and one of this row's).

The doors asked for and now covered, each read against Chromium 158:
`deleteRule`; `sheet.cssRules[i].style.position = "static"`; `sheet.disabled`; a
`<style>` removed; a `media` changed; a closed `<dialog>`; and the block losing
`position: relative` by each of those. Two rows of the list are not doors on a
browser: a closed **`<details>`** keeps its contents laid out (Chromium answers
the same used length before and after), and a closed `<dialog>` that was never
shown has no layout box to lose, so neither can carry the defect; they are in
`probes/doors.py` and answer as Chromium does.

## Files

- `src/layout/LayoutBox.cpp`: the static position's block-start edge, and the
  four used insets published from `resolve_out_of_flow_positions`.
- `src/js/DomStyleBindings.cpp`: `used_insets_of`, its cascade gate
  `cascade_keeps_box_out_of_flow`, and the inset branch in `computed_value`.
- `include/litebird/dom/Element.hpp`: `used_insets`/`set_used_insets` over the
  `Rare` side-struct, cleared with the rest of the layout box.
- `tests/suites/994-computed-insets-of-a-positioned-box.cpp`.
