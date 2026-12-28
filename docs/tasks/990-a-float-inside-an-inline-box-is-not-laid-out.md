# A float inside an inline box is not laid out

**Laid out since Phase 1196**
([phase](../phases/1196-a-float-inside-an-inline-box-is-not-laid-out.md),
[finding](../findings/1196-a-float-inside-an-inline-box-is-laid-out.md)):
`<div style="display:inline-block"><span>one<i style="float:left;width:20px;height:10px"></i>two</span></div>`
in `font: 16px/20px monospace` is `77.8px` by `20px` now (`77.81px` in
Chromium 158.0.8127.0), and the float is `20px` by `10px` at the top left of
the host with the words beside it, as in Chromium. A generated box that floats in a `span` host is laid
out and painted the same way. The inline formatting context collects such a
float as an item, places it at the top of the line it comes on (CSS 2.1
§9.5.1), breaks the lines again around it, and paints it. On `main` the
float was `0px` by `0px`: a child of an inline box, which neither the block
path (`layout_block`, which places the floats among its own children) nor
the inline formatting context (`layout_inline_formatting_context`, step 2b,
which places the floats among its own children) saw. Measured on 10
December 2026 on `86fbc10e3` and on `main`, and again on 18 December 2026
on `e310ba64`.

**Still open:** what Phase 1196 found in boxes too narrow for their words
and did not do. A shrink-to-fit box whose words stand in separate inline
elements with a space between them is too wide (`<span><b>one</b> <i
style="float:left;width:20px;height:10px"></i> <b>two</b></span>` in a 10px
container: `57.8px` by `50px` here, `28.91px` by `50px` in Chromium), which
is `main`'s own and the same without the float. A float that is a direct
child of a shrink-to-fit box is counted in its width (`77.8px` against
`57.81px`). And in four hosts from 100px down to 28.91px Chromium stands
the float elsewhere: a float taller than the line at the start of a line, a
right float in a 40px box, and two boxes where the float follows text and a
later line follows the float. The phase write-up has the numbers.

The row stays open rather than struck through: `AGENTS.md` has 433 bytes
left of its 80,000 and eleven open pull requests name or change the same
files, so nothing is added to it. It waits for room, or for the person to raise the
budget.

## Files

`src/layout/LayoutBox.cpp` (`collect_items`, `layout_inline_formatting_context`
step 2b and its line breaking), `include/litebird/layout/LayoutBox.hpp`
(`LineBox::push_down`), `src/layout/FloatTableLayout.cpp`
(`min_content_width`, `max_content_width`), `src/render/PaintCommand.cpp`
(`emit_contents`), `tests/suites/`. `src/layout/LayoutTree.cpp`
(`normalize_block_children`) needed nothing.

## Described in

CSS 2.1 §9.5 (a float is placed in the block formatting context its box is in,
whatever inline box holds it);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the `span` host of the landing session's page of 10 December
2026, whose floated generated boxes are not laid out. Start from where the
inline formatting context places the floats that share it: it walks
`children` of the box that has the lines, and an inline box's children are
not in that list.
