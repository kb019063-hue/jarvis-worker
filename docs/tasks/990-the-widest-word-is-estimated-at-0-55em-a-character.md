# The widest word is estimated at 0.55em a character, so a min-content width is narrower than the word

**Phase 1164:** `longest_word_width` now measures shaped words with their
font instead of multiplying UTF-8 byte count by 0.55em. The `host` float in
a 30px parent is 38.53px, as in Chromium 158; before it was 35.2px. A cell
with the default 1px padding on each side is 40.53px, also as in Chromium.
The phase and finding document browser comparisons and regressions avoided.

**Still open:** the minimum is not a full line-breaking implementation.
Unicode opportunities, grapheme clusters, nowrap/pre whitespace, style
boundaries and spacing need work.

**Phase 1216** ([phase](../phases/1216-break-all-and-anywhere-break-a-word-inside-itself.md),
[finding](../findings/1216-the-breaker-had-no-opportunity-inside-a-word.md))
mends the line breaker's half of `break-all` and `anywhere`: a text item under
either value becomes one item per code point, so the breaker — which breaks
between items and nothing else — now has the opportunity the standard gives
it. A 50px block holding `abcdefghij` is two lines under both, as Chromium 158
paints it; a no-break character still glues under `break-all` and does not
under `anywhere`, and `nowrap` still has no opportunity. An independent
216-case page loses nothing and mends 37 lines (finding 1216).

What that leaves here: `overflow-wrap: break-word` still does not break,
because the computed style keeps neither `normal` nor `break-word`; a hyphen
and a CJK ideograph are still not opportunities for the breaker, though
`longest_word_width` reads both; and the row's own zero-width float is still
19px against Chromium's 80px for a different reason — a zero-width block lays
its lines out in an 800px fallback (`available_width <= 0.0f`), so the word
fits and nothing breaks.

## Files

`src/layout/FloatTableLayout.cpp` (`char_width`, `longest_word_width`,
`min_content_width`), `src/layout/LayoutBox.cpp` (the inline formatting
context's break opportunities, Phase 1216), `tests/suites/`

## Described in

CSS 2.1 §10.3.5, §10.3.9 and §17.5.2.2 (min-content widths);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through a table cell that holds a generated box, which the landing
session's check of 10 December 2026 asked for: the cell stopped at the
estimate, the cell's own line did not fit in it, and the generated
`inline-block` went to a line of its own. Start from `longest_word_width`
and measure the word with `FontRenderer::measure_text`, as
`max_content_width` does.
