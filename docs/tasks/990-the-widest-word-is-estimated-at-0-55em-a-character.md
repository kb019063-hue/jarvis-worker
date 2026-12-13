# The widest word is estimated at 0.55em a character, so a min-content width is narrower than the word

**Still open:** `longest_word_width` in `src/layout/FloatTableLayout.cpp`
multiplies a word's letters by `font_size * 0.55`, where the layout
measures `host` in `font: 16px/20px monospace` as `38.5312px`. A float or
a table cell that cannot have its content width is then narrower than its
widest word: `<div style="float:left">host</div>` in a block `30px` wide is
`35.2px` wide in the engine and `38.53px` in Chromium 158.0.8127.0, and
`<td>host</td>` in a table in the same block `35.2px` against `40.53px`.
Measured on 10 December 2026 on `86fbc10e3`.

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
