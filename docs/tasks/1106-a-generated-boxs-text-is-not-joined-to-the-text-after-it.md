# A generated box's text is not joined to the text after it when a line breaks

**Still open:** `<div class="a">xy</div>` with
`.a { font: 16px/20px monospace; width: 60px }` and
`.a::before { content: "ab cd ef gh" }` is three lines in both, and not the
same three. Chromium 158.0.0 breaks them as `ab cd` / `ef` / `ghxy`: the
generated box's last word and the element's text are one word, `ghxy`, with
no break in it. The engine breaks them as `ab cd` / `ef gh` / `xy`, as
though the end of the generated box were a break. Measured on 13 December
2026 on this pull request's head and on `main` (`57654dcc`), whose layout
tree is the same: a `TextBox` of two lines, `ab cd…`, and a `TextBox` of one
line, `xy`.

Phase 1106 paints the picture of such a box over its fragments
([phase](../phases/1106-a-generated-box-paints-its-background-picture.md)),
and the picture shows the difference: on the page `inline-lines.html` the
browser's third line has the picture behind `gh`, and the engine's third
line is `xy` alone.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`,
`collect_items`: where a line breaks), `src/layout/LayoutTree.cpp`
(`generated_box`, the inline branch), `tests/suites/`

## Described in

CSS Text 3 §4 and §5 (line breaking opportunities in the text of an inline
formatting context); CSS Pseudo-Elements 4 §4.1;
`docs/phases/1106-a-generated-box-paints-its-background-picture.md`, §4

## Note

Found on the page `inline-lines.html` of 13 December 2026, where a generated
box's text is followed by the host's text. Start from what an `InlineNode`
followed by a text node does in `collect_items` that a `TextNode` followed
by a text node does not: the two words either side of the box's end are one
word.
