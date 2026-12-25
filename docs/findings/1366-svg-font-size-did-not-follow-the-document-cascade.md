# Finding 1366: SVG `font-size` did not follow the document cascade

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
recorded the original failure: a stylesheet `text { font-size: 40px; letter-spacing: 40px }`
painted 16px with no spacing. Chromium 158.0.0 computed 40px and 40px and
reported `getComputedTextLength()` 134.813. The SVG painter's
`resolve_element_style` read presentation attributes and the inline `style`
attribute but never asked the document's `StyleResolver`. `TextCollector` and
`<use>` consequently propagated only that SVG-local value.

Phase 1366 adds a render-local document cascade for `font-size`. Presentation
hints are used only when the author/inline cascade has no font-size winner. The
painter copies only the computed size; the rest of `SvgStyle` is untouched. The
same computed parent reaches the text collector and referenced instances, and
the document stylesheet loader supplies linked and imported CSS.

The pixel suite covers precedence (including `!important` and layers),
inheritance, relative units, variables and `font`, text children and use
instances, detached/standalone SVG, linked/imported CSS and media, invalid or
zero values, and stylesheet changes between sibling-root paints. The initial
render-local implementation walked the whole document (including its base URL)
for every SVG: Junco's 200,000-empty-SVG lot timed out at 90 seconds. Parsed
sources are now shared across roots, and empty roots skip font resolution; the
exact terminal/dumps case passed locally in 2.8/3.2 seconds. A control with
10,000 and 20,000 nonempty SVGs and a document font rule took 2.7–2.8 and
5.2–5.3 seconds respectively; presentation and relative hints scaled alike.
Run the pixel suite and exact deep case with:

    make -j2 suite SUITE=tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_font_size_follows_the_document_cascade
    make -j2 asan-suite SUITE=tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_font_size_follows_the_document_cascade
    make -j2 test
        1203 engine test suites passed; 114 cross-origin checks, 0 failures
    python3 tools/fuzz/deep_pages.py --only 'one paragraph, many svg' --runs terminal,dumps --jobs 1
        2 runs at depth 200000, 0 failed

The stylesheet `letter-spacing` in the original oracle is still open, as are
other SVG presentation properties and SVG text geometry APIs. The font-size
part is fixed in [Phase 1366](../phases/1366-svg-font-size-follows-the-document-cascade.md).
