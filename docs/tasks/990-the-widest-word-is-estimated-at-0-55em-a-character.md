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
`word-break: break-all` becomes one item per code point before the breaker, and
one under `overflow-wrap: anywhere` is split only as the emergency CSS Text 4
§5.5 makes it — where the word is first on a line and still does not fit, so a
word that fits, or that fits after a break at the space before it, is never cut.
A 50px block holding `abcdefghij` is two lines under both, as Chromium 158
paints it; a no-break character still glues under `break-all` and does not
under `anywhere`, and `nowrap` still has no opportunity. An independent
216-case page loses nothing and mends 35 lines (finding 1216).

**Phase 1462** ([phase](../phases/1462-the-sizing-keywords.md),
[finding](../findings/1462-a-keyword-measures-the-content-not-the-width.md))
answers the sizing-keyword half of this row: `width`, `height`, `min-width`
and `max-content`'s kin now parse `min-content` and `max-content`, and a
keyword is the size itself where `fit-content` clamps against the available
width (CSS Sizing 3 §5.1) — the widest word for `min-content`, one line for
`max-content`, a constraint beside a length `width` and in content-box terms
whatever `box-sizing` says, a flex item's base size, a grid item kept from
the stretch, and one line for a `nowrap`/`pre` run. A keyword `height` lays a
plain block out as `auto` does, as Chromium 158's own answers say. The fixed-
layout table's keyword keeps the automatic algorithm: the row comment's own
probe (`width: min-content` + fixed) reads 6.0px in Chromium, a mid-word
overflow answer the row family has no breaker for yet.

What that leaves here: **Phase 1496**
([phase](../phases/1496-overflow-wrap-break-word-breaks-the-emergency-word.md),
[finding](../findings/1496-the-emergencys-pieces-were-as-unbreakable-as-the-word.md))
answered the `overflow-wrap: break-word` piece — the value is stored, the
breaker's emergency opens for it, and the pieces the emergency makes wrap as
soft wrap opportunities of their own, so `abcd efgh` in a 19.28px box is
ab|cd|ef|gh (four lines) as Chromium 158 paints it; the value stays out of
the min-content sizing, and the zero-width float's `anywhere` half is already
on main (9.63x80, as Chromium). A hyphen and a CJK ideograph are still not
opportunities for the breaker, though `longest_word_width` reads both, and
`word-break: break-word` maps to the eager `break-all` split here, where
Chromium's heights agree on every case probed but the characters sit
elsewhere.

## Files

`src/layout/FloatTableLayout.cpp` (`char_width`, `longest_word_width`,
`min_content_width`), `src/layout/LayoutBox.cpp` (`split_text_at_code_points` and the
line breaker's opportunities, Phase 1216), `tests/suites/`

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
