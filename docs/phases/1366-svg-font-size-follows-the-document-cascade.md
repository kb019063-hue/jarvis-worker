# Phase 1366: SVG `font-size` follows the document cascade

Roadmap: Wave 1, row 1's text list; the first property from
[task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md).
Failing [finding 1366](../findings/1366-svg-font-size-did-not-follow-the-document-cascade.md).

## What was wrong

`SvgRenderer` built a separate `SvgStyle` from presentation attributes and the
`style` attribute. The document resolver already knew the font size from a
stylesheet, but `resolve_element_style` never asked it. Thus
`<style>text { font-size: 40px }</style>` painted 16px, and a size inherited by
`<tspan>` or `<textPath>` could not come from a document rule.

## What changed

- `src/render/SvgRenderer.cpp` builds a render-local `StyleResolver` from the
  document's stylesheets and the SVG presentation hints. The hints are a
  zero-specificity author layer before the real layers; normal inline style and
  `!important` keep their ordinary cascade order. The painter copies only
  `ComputedStyle::font_size`; the SVG-only paint and spacing paths are unchanged.
- The computed parent is carried through groups, nested SVG, `<tspan>`,
  `<textPath>` and `<use>` instances. Referenced elements retain their own
  declarations and inherit from their use instance; symbol children also see the
  symbol's own style.
- The renderer reads inline and linked sheets, imports, stylesheet media, and
  adopted sheets through the document's stylesheet APIs and cache. Standalone
  SVG has its own root `rem` basis. Invalid font-size values are ignored at
  parse time; an invalid substituted variable inherits instead of becoming 16px.
- `tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp` compares
  rendered pixels for stylesheet, inline and presentation values; layers,
  specificity and importance; root and group inheritance; percentages, `em`,
  `rem`, variables and `font`; `tspan`, `textPath` and `<use>`; detached and
  standalone SVG; linked/imported sheets and media; and zero/invalid values.

## How it was verified

    make -j2 suite SUITE=tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_font_size_follows_the_document_cascade
    make -j2 asan-suite SUITE=tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp
        1 suite passed, each alone: svg_font_size_follows_the_document_cascade
    make -j2 test
        1203 engine test suites passed; 114 cross-origin checks, 0 failures
    python3 tools/ci/check_suites.py
        813 suite(s) are files of their own; 0 failures
    python3 tools/ci/check_docs.py --base origin/main
        0 failures

Chromium 158.0.0, through `tools/watch/chrome.sh`, confirmed that a normal
inline 29px beats a normal stylesheet 24px; an author `!important` 37px beats
that inline; and a later layer's 33px beats an earlier layer's 31px. It also
confirmed that an invalid stylesheet font size leaves a valid 12px presentation
hint intact, and an invalid substituted variable inherits 30px from its group.

## Still open

The other SVG presentation properties (`letter-spacing`, `word-spacing`,
`fill`, `stroke`, `opacity` and so on) still use their SVG-only path. This
phase does not add `SVGTextContentElement.getComputedTextLength()` or change
SVG text `getBoundingClientRect()`/Range geometry.
