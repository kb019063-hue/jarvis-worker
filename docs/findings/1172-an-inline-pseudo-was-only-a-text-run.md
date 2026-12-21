# An inline pseudo-element was only a text run

`LayoutTree::generated_box` represented an inline `::before` or `::after` in a
block or inline-block host as a bare `TextNode`. The inline formatting context
could measure its glyphs, but had no inline box from which to take horizontal
margins, padding or border. When the pseudo-element's generated text was empty,
the builder returned no box outside flex and grid containers, dropping its
edges as well.

The fix keeps an `InlineNode` for the generated inline box and puts any text in
an inherited-style child. That sends the box through the inline spacer path;
empty content keeps the wrapper. Flex/grid blockification remains unchanged.

The regression suite reproduces Chromium 158's 58.17px text case, 48.53px
empty-content case, 58.53px empty-content-plus-margins case, and 48.53px real
inline control. The baseline returned 48.16px, 38.53px and 38.53px for the
three generated cases. The focused suite and existing generated-box suites
pass after the fix.
