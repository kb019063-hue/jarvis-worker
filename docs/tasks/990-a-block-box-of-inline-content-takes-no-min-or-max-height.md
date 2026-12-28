# A block box that holds inline content takes no `min-height`, `max-height` or `box-sizing: border-box` height

**Done in Phase 1171** ([phase](../phases/1171-a-block-box-of-inline-content-takes-no-min-or-max-height.md),
[finding](../findings/1171-a-block-box-of-inline-content-takes-no-min-or-max-height.md)):
all three cases answer Chromium 158.0.8127.0 — `32px` (the `<i>` at `20px`),
`16px` (the `<i>` at `4px`) and `30px` — and the pair the original measurement
did not name, `min-height: 40px; max-height: 20px`, answers the minimum on
every path (`40px`, CSS 2.1 §10.4) where it answered `20`. Re-measured and
claimed 16 December 2026; the cause below was still in the engine that morning.

**Still open:** in a block 300px wide with `font: 10px/12px monospace`,
`<div><i style="display:block;min-height:20px">x</i>one</div>` is `24px`
high in the engine and `32px` in Chromium 158.0.8127.0; with
`max-height: 4px; overflow: hidden` on the `<i>`, `24px` against `16px`; and
`<div style="box-sizing:border-box;height:30px;padding:5px">x</div>` is
`40px` against `30px` — the padding is added to the height. Measured on
9 December 2026 on the merge base `a7a3bcee`.

`layout_inline_formatting_context` ends with
`dimensions.content.height = (s.height >= 0.0f) ? s.height : 0.0f`: the
declared height is taken as a content-box height, and `min-height` and
`max-height` are not applied at all. `layout_block`'s own step 4 does all
three, and a block with no inline content is right — `min-height: 20px` on
an empty block is `20px`. Every element with text in it is wrong, and the
block-level generated box of Phase 990 with it.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`, beside step 4
of `layout_block`), `tests/suites/`

## Described in

CSS 2.1 §10.6.3 (the height of a block formatting context), §10.7 (minimum
and maximum heights); CSS Sizing 3 §2.1 (`box-sizing`), §5.2 (`min-height`,
`max-height`);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the block-level generated box of Phase 990, whose height the
element counts; wrong on every element first. Start from the height
`layout_block` computes before the lines are laid out.
