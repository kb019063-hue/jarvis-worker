# Phase 1431: SVG `fill` and `stroke` follow the document cascade

Roadmap: Wave 1, row 1's text list; paint from
[task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md).
Failing [finding 1431](../findings/1431-svg-fill-and-stroke-did-not-follow-the-document-cascade.md).

## What was wrong

`SvgRenderer` read `fill`, `stroke` and `color` from presentation attributes
and inline style only. A stylesheet declaration could not change a shape or
text glyph, and an inline declaration could not compete with a stylesheet
`!important`. The painter also froze a URL fallback's `currentColor` when it
was first parsed instead of resolving it against each descendant's color.

## What changed

- `src/render/SvgRenderer.cpp` carries validated paint declarations through the
  existing render-local document `StyleResolver` as custom-property probes. The
  shared cascade decides specificity, source order, layers, normal inline and
  `!important`; presentation hints are used only when no author declaration
  wins. The shared CSS resolver and stylesheet files are unchanged.
- The painter retains SVG paint values rather than converting them to a
  generic color: `none`, `currentColor`, colors and `url()` paint servers.
  Quoted and escaped local URLs and fallback colors are parsed; a missing URL
  uses its fallback, and a found gradient still wins. Inherited `currentColor`,
  including inside color functions and URL fallbacks, is evaluated against the
  descendant's own color. CSS-wide values and `revert-layer` preserve the
  lower declaration or hint where appropriate.
- The same computed parent reaches groups, nested SVG, `<tspan>`, `<textPath>`,
  `<use>` targets and symbol children. Each referenced target and its subtree
  are copied beneath a render-only non-element boundary: selectors match inside
  the copy, but cannot see the original `<defs>` ancestry or cross the `<use>`
  host; document styles still apply to simple selectors. The original ID index
  remains the source for hrefs and gradients. Document and embedded stylesheets,
  detached and standalone SVG, variables, and live stylesheet changes use the
  existing SVG stylesheet source machinery.
- `tests/suites/1431-svg-fill-and-stroke-follow-the-document-cascade.cpp`
  compares rendered pixels for precedence, layers, CSS-wide values, variables,
  dynamic color, gradients and fallbacks, text and use instances. The use
  cases cover direct targets, groups and symbols, outer versus internal/simple
  selectors, structural selectors, host inheritance and href lookup. The
  font-size suite's combined oracle now uses a red presentation reference
  instead of asserting that stylesheet fill is ignored. The paint and spacing
  cascades coexist on copied use instances, including presentation spacing
  hints and stylesheet selectors inside the referenced subtree.

## How it was verified

    make -j2 suite SUITE='tests/suites/1431-svg-fill-and-stroke-follow-the-document-cascade.cpp tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp'
        2 suite(s) passed, each alone
    make -j2 test
        1238 engine test suites passed; 114 cross-origin checks, 0 failures
    make -j2 asan-suite SUITE=tests/suites/1431-svg-fill-and-stroke-follow-the-document-cascade.cpp
        1 suite passed, each alone
    python3 tools/ci/check_suites.py
        848 suite(s) are files of their own; 0 failures
    python3 tools/ci/check_docs.py --base origin/main
        0 failures
    make conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees
        HTML 1973/1973; JS 1202/1203; DOM 678/678; URL 1188/1188; XML 1718/1718
        WPT 10135/10390 (255 listed, 0 unlisted); four diff-trees runs: 1500/1500 each
    make diff-xml
        4000 documents, 0 differing; 3000 round trips, 0 differing
    make fuzz
        400 parser and 400 pipeline mutations, 600 XML mutations, 2400 media cases,
        5009 color inputs, 2000 Brotli mutations and 150 network mutations: 0 findings

A Chromium 158 trial compared stylesheet, inline, `!important`, inheritance
and layer controls on `main` and this branch: 14 lines, 0 differing from the
browser on either, 0 lost. Chromium also confirmed that `currentColor` inside
an inherited color function or URL fallback follows the descendant's color,
and that `revert-layer` can restore a presentation hint. A separate rendered
pixel grid compared 35 `<use>` tiles with Chromium 158: `main` differed on
23; this branch matched 35/35, with 0 lost. It includes Virel's three
regressions (red, green, green), direct targets, groups and symbols, outer
versus internal/simple selectors, structural selectors and host inheritance.

## Still open

Text spacing (`letter-spacing` and `word-spacing`) is separate work, implemented
in [Phase 1428](../phases/1428-svg-text-spacing-follows-the-document-cascade.md);
opacity remains open. This phase does not route stroke geometry properties such
as `stroke-width`, stop colors, or add SVG `getComputedStyle()` serialization.
