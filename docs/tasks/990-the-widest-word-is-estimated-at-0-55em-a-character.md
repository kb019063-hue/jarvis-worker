# The widest word is estimated at 0.55em a character, so a min-content width is narrower than the word

**Phase 1164:** `longest_word_width` now measures shaped words with their
font instead of multiplying UTF-8 byte count by 0.55em. The `host` float in
a 30px parent is 38.53px, as in Chromium 158; before it was 35.2px. A cell
with the default 1px padding on each side is 40.53px, also as in Chromium.
The phase and finding document browser comparisons and regressions avoided.

**Still open:** the minimum is not a full line-breaking implementation.
Unicode opportunities, grapheme clusters, nowrap/pre whitespace, style
boundaries and spacing need work; `break-all`, `anywhere` and common hyphens
can affect the min-content width but the line breaker does not yet wrap at
those opportunities. For example a zero-width float containing `host` with
`overflow-wrap:anywhere` is 20px high here against Chromium's 80px.

## Files

`src/layout/FloatTableLayout.cpp` (`char_width`, `longest_word_width`,
`min_content_width`), `tests/suites/`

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
