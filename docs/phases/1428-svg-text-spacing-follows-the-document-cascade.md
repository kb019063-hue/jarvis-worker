# Phase 1428: SVG text spacing follows the document cascade

Roadmap: Wave 1, row 1's text list; the spacing part of
[task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md).
Failing [finding 1428](../findings/1428-svg-text-spacing-did-not-follow-the-document-cascade.md).

## What was wrong

Phase 1352 taught SVG text to draw `letter-spacing` and `word-spacing` from
presentation attributes and inline `style`. Phase 1366 added the document
cascade for `font-size`, but SVG text still ignored stylesheet spacing. For
example, `text { letter-spacing: 40px }` changed the DOM's computed style but
not the painter or the SVG text box. The old inline path also applied a normal
inline value even when a stylesheet declaration was `!important`; an invalid
stylesheet value could not fall back to a valid presentation hint.

## What changed

- `src/render/SvgRenderer.cpp` extends the render-local document cascade from
  Phase 1366 with separate, non-inheriting probes for `letter-spacing` and
  `word-spacing`. The probes preserve the winning declaration's spelling and
  importance, so normal inline wins over normal stylesheet rules, and
  `!important` has the ordinary author/inline and layer order. Per-layer
  probes let `revert-layer` roll back to the next layer or presentation hint;
  dotted nested layers stay under their parent, and a probe matched only on
  an ancestor cannot become the child's rollback value. The stylesheet parser
  gives anonymous layers distinct internal names across separate sheets.
  Invalid values are filtered before they can hide a lower-priority hint or declaration;
  invalid substituted variables inherit instead. Presentation attributes are
  below the author cascade and keep SVG's unitless user units; a presentation
  `calc(0)` is `0%`, while the same unitless calculation in CSS is invalid.
- The resolved values are absolute at the element's own font size and inherit
  as such through groups, nested SVG, `<tspan>`, `<textPath>` and `<use>`.
  The renderer still owns SVG paint, so `fill`, `stroke` and `opacity` are
  not changed. Stylesheet collection and liveness are those of Phase 1366;
  no declaration is written back into the element's `style` attribute.
- `src/js/DomStyleBindings.cpp` gives the script-facing computed style the
  same SVG presentation hints and `revert-layer` precedence, including the
  fallback to an earlier normal layer from an important rollback and dotted
  nested layer paths. It keeps
  SVG's `normal`/`0px` zero spellings and resolves viewport and font-relative
  units in spacing calculations without changing HTML text layout.
- The SVG box follows the same resolved cascade as the painter, including
  spacing inherited through a `<use>` instance into referenced text or a
  referenced group. A glyph on a horizontal `textPath` is marked as rotated by layout even at zero degrees;
  it now takes the ordinary horizontal box instead of counting its spacing
  on both axes. The existing text advance still includes the final letter
  gap, as Phase 1352 established.
- `tests/suites/1428-svg-text-spacing-follows-the-document-cascade.cpp` checks
  pixel equality with explicit inline values: precedence, layers, invalid
  values and variables, CSS-wide values, relative and calculated lengths,
  `tspan`/`textPath`/`<use>`, stylesheet liveness and box deltas. The earlier
  font-size suite no longer asserts that stylesheet spacing is ignored.

## How it was verified

    make -j2 suite SUITE=tests/suites/1428-svg-text-spacing-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_text_spacing_follows_the_document_cascade
    make -j2 suite SUITE=tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_font_size_follows_the_document_cascade
    make -j2 suite SUITE=tests/suites/1352-letter-spacing-and-word-spacing-reach-svg-text.cpp
        1 suite passed, each alone: letter_spacing_and_word_spacing_reach_svg_text
    make -j2 suite SUITE=tests/suites/1403-svg-textlength-adjusts-the-text-and-its-box-reads-back.cpp
        1 suite passed, each alone: svg_textlength_adjusts_the_text_and_its_box_reads_back
    WATCH_STATE="$PWD/build/svg-spacing/watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh "$PWD/build/svg-spacing/trial"
        trial: 27 lines; differ from the browser: main 17, with it 0; mended 17, LOST 0
    WATCH_STATE="$PWD/build/svg-spacing/watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh "$PWD/build/svg-spacing/nested"
        nested: 10 lines; differ from the browser: main 10, with it 0; mended 10, LOST 0
    WATCH_STATE="$PWD/build/svg-spacing/watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh "$PWD/build/svg-spacing/use"
        use: 7 lines; differ from the browser: main 7, with it 0; mended 7, LOST 0
    WATCH_STATE="$PWD/build/svg-spacing/watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh "$PWD/build/svg-spacing/invalidhints"
        invalidhints: 6 lines; differ from the browser: main 6, with it 0; mended 6, LOST 0

The Chromium 158.0.0 trial covers box deltas for stylesheet `40px` (80 for
`AB`), word spacing `40px` (40 for `A B`), `tspan` inheritance (60 for three
characters at `20px`), precedence, layers, CSS-wide values, invalid values,
variables, relative and calculated values, and a horizontal `textPath` (40 at
`20px`). The nested trial checks dotted and anonymous layers and rollback;
the use trial checks instance inheritance, referenced groups, and target
precedence in the box and computed style. The same trials do not claim that
`getComputedTextLength()` is implemented.

## Still open

The task's other SVG presentation properties (`fill`, `stroke`, `opacity`,
and so on) still use their SVG-only path. This phase does not implement
`SVGTextContentElement.getComputedTextLength()` or change HTML text layout.
