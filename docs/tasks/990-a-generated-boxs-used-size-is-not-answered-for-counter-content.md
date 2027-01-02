# A generated box's used size is not answered for `counter()`, `counters()`, `open-quote` or `var()` content, nor for `pre-line` text

**Partly done in Phase 1247** ([phase](../phases/1247-generated-pre-line-height.md),
[finding](../findings/1247-generated-pre-line-height.md)): the reader now
counts preserved segment breaks when it estimates the used height of supported
text content with `white-space: pre-line`, including empty and final lines.
Other whitespace modes and layout rectangles have independent limitations.

**Answered since Phase 1249**
([phase](../phases/1249-a-generated-boxs-used-size-is-answered-for-counter-content-and-pre-line-text.md),
[finding](../findings/1249-a-generated-boxs-used-size-was-not-answered-for-counter-content-or-pre-line-text.md)):
a block-level `::before` of a 300px host in `font: 16px/12px monospace` whose
`content` is `counter(c)`, `counters(c, ".")`, `open-quote`,
`"a" counter(c) "b"` or `var(--x)` answers `300px` and `12px`, and `50px` and
`12px` with `width: 50px`, as Chromium 158.0.0 does. The layout keeps the text
it put in each of an element's two generated boxes, and the reader reads a
list that holds a counter, a quote keyword or a `var()` from there, when every
component of the list is a text component. The line count breaks at every
preserved newline: `pre-line` as Phase 1247 left it, and `pre-wrap` and
`break-spaces` beside it; and the newline that ends the text opens no line,
which `pre` counted as one. Measured on 19 December 2026 on `main`
`66cf073b`.

**Answered since Phase 1751**
([phase](../phases/1751-a-close-quote-at-depth-zero-paints-nothing-and-quotes-is-read.md),
[finding](../findings/1751-a-close-quote-at-depth-zero-painted.md)):
a `close-quote` at quote depth 0 inserts nothing (the depth is the
document's, clamped at 0, carried across elements in layout order),
and the strings `open-quote`/`close-quote` insert are the pairs the
element's `quotes` property names — inherited, or declared on the
`::before` itself, the last pair reused past the list's end, and
nothing under `quotes: none` while the depth still moves. On the
11-case page of phase 1751 the engine now agrees with Chromium 158
on every row, where before it painted a straight `"` for every
quote keyword and read the property nowhere. The `auto` pairs are
the curly ones Chromium paints (U+201C at depth 0, measured to the
digit in a proportional font). Measured on 31 December 2026.

**Answered since Phase 1789**
([phase](../phases/1789-a-counters-naming-no-counter-gives-its-box-a-line.md),
[finding](../findings/1789-a-counters-naming-no-counter-gave-no-text.md)):
a `counters()` that names no counter renders the
nonexistent-counter value in the style asked, as `counter()` does
-- Chromium lays out that 0 (an inline-block box of the list is a
one-glyph width there, where `""` measures 0px), the block form
taking its 12px line and answering `300px` / `12px`, and a
`none`-styled value answering `300px` / `0px`. Phase 1655 mended
this once before and the lot's revert (`3cd387b45`) took it back;
1789 restores the evaluation on the kept-empty-text reading
Phase 1751 left. Measured on 1 January 2027.

How it was: `getComputedStyle(el, "::before").width` and `.height` answered
`auto` for all five contents, where Chromium 158.0.8127.0 answers `300px` and
`12px`; with `width: 50px` on the box the width was answered and the height
was still `auto`. The layout had the box — the element was `24px` high, as in
Chromium — but the reader's `generated_box_text` read strings and `attr()`
alone and gave up on the rest. And `content: "a\A b"; white-space: pre-line`
on a block box was answered `12px` high where Chromium answers `24px`: the
reader counted a line for `pre` and not for `pre-line`. Measured on 9
December 2026 on the merge base `a7a3bcee` with Phase 990's layout, and
again on 19 December 2026 on `main` `66cf073b`.

**Still open:** what Phase 1249 found and did not do.

- A list with a `url()` or an alternative text in it is not answered, as it
  was not before: the engine paints no picture for `content`, and the box's
  height would be the picture's. `counter(c) url(x.png)` and
  `counter(c) / "alt"` answer `auto` / `auto` where Chromium answers `300px`
  / `12px`.
- A list that is not a content list is painted by the engine's layout and
  generates no box in Chromium: `"a" var(--x) "b"` with `--x: mid` has a host
  `12px` high here and `0px` there. The reader gives up on it.
- The computed `content` of a list with a `var()` in it is still not read:
  `content: var(--x)` with `--x: "hi"` answers `none` where Chromium answers
  `"hi"`, because a `var()` in a pseudo-element's block does not see a
  custom property set on the originating element. The used size does not
  depend on it.

The row stays open rather than struck through, for the bullets
that remain.

## Files

`src/js/DomStyleBindings.cpp` (`generated_box_text`, `generated_used_size`,
`generated_line_count`), `include/litebird/dom/Element.hpp`
(`generated_text`), `src/layout/LayoutTree.cpp` (`generated_box`),
`src/css/StyleResolver.cpp` (`evaluate_content`), `tests/suites/`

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
kept for a generated box since Phase 990. Phase 1249 took the second: a
counter is evaluated against the counter state of the place the box stands
in, which the reader does not have.
