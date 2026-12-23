# Finding 1366: SVG `font-size` did not follow the document cascade

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
recorded the original failure: a stylesheet `text { font-size: 40px; letter-spacing: 40px }`
painted 16px with no spacing. Chromium 158.0.0 computed 40px and 40px and
reported `getComputedTextLength()` 134.813. The SVG painter's
`resolve_element_style` read presentation attributes and the inline `style`
attribute but never asked the document's `StyleResolver`. `TextCollector` and
`<use>` consequently propagated only that SVG-local value.

Phase 1366 adds a render-local document cascade for `font-size`, with
presentation hints in a synthetic zero-specificity layer before real author
layers. The painter copies only the computed size; the rest of `SvgStyle` is
untouched. The same computed parent reaches the text collector and referenced
instances, and the document stylesheet loader supplies linked and imported CSS.

The pixel suite covers precedence (including `!important` and layers),
inheritance, relative units, variables and `font`, text children and use
instances, detached/standalone SVG, linked/imported CSS and media, and invalid
or zero values. Run it with:

    make -j2 suite SUITE=tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_font_size_follows_the_document_cascade
    make -j2 asan-suite SUITE=tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_font_size_follows_the_document_cascade
    make -j2 test
        1203 engine test suites passed; 114 cross-origin checks, 0 failures

The stylesheet `letter-spacing` in the original oracle is still open, as are
other SVG presentation properties and SVG text geometry APIs. The font-size
part is fixed in [Phase 1366](../phases/1366-svg-font-size-follows-the-document-cascade.md).
