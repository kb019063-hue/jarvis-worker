# A generated box's used size is not answered for `counter()`, `counters()`, `open-quote` or `var()` content, nor for `pre-line` text

**Partly done in Phase 1247** ([phase](../phases/1247-generated-pre-line-height.md),
[finding](../findings/1247-generated-pre-line-height.md)): the reader now
counts preserved segment breaks when it estimates the used height of supported
text content with `white-space: pre-line`, including empty and final lines.
Other whitespace modes and layout rectangles have independent limitations.

**Still open:** `getComputedStyle(el, "::before").width` and `.height` answer
`auto` for a block-level generated box whose `content` is `counter(c)`,
`counters(c, ".")`, `open-quote`, `"a" counter(c) "b"` or `var(--x)`, where
Chromium 158.0.8127.0 answers `300px` and `12px`; with `width: 50px` on the
box the width is answered and the height is still `auto`. The layout has the
box — the element is `24px` high, as in Chromium — but the reader's
`generated_box_text` reads strings and `attr()` alone and gives up on the
rest. Before Phase 1247, `content: "a\A b"; white-space: pre-line` was
answered `12px` high where Chromium answers `24px`. Measured on 9 December
2026 on the merge base `a7a3bcee` with Phase 990's layout.

## Files

`src/js/DomStyleBindings.cpp` (`generated_box_text`, `generated_used_size`),
`tests/suites/`

## Described in

CSSOM 1 §7 (the resolved values of `width` and `height`); CSS Generated
Content 3 §2 (`counter()`, `counters()`, the quote keywords); CSS Text 3
§4.1; `docs/phases/930-getcomputedstyle-answers-for-before-and-after.md`, §4;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Akin to "A generated box's used size is not answered for a flex item that
grows, a vertical writing mode or a legacy display keyword": the reader works
the size out from the box's computed style, and says `auto` when it cannot.
Start from what `generated_box_text` reads, or from the box the layout has
kept for a generated box since Phase 990.
