# Phase 1446 — wrapped bidi lines share context, forced breaks do not

## Finding

[`docs/findings/1446-wrapped-lines-lost-their-bidi-paragraph-context.md`](../findings/1446-wrapped-lines-lost-their-bidi-paragraph-context.md)

## What changed

- `LineBox` records whether a line ended at `<br>` or a preserved newline.
  Soft wraps do not set that bit.
- Before any line is rewritten, logical text is collected for each
  forced-break segment. A multi-line segment is resolved once with
  `bidi_paragraph`; each physical line then applies L1 to its own range and
  uses the existing L2/run splitting code. Single-line segments keep the
  original path. `bidi_paragraph_line` copies only the line's range while
  applying L1, avoiding a whole-paragraph copy for every line.
- The `<bdo>` UA default is `unicode-bidi: isolate-override` in both the layout
  stylesheet and the script-visible element defaults, matching Chromium and
  the HTML Standard.
- No general `pre-wrap` wrapping change and no Range/caret layout oracle are
  included.

## Regression coverage

`tests/suites/1446-wrapped-bidi-paragraph-context.cpp` checks three cases with
fixed-size inline-block markers and element rectangles:

1. a plain RTL soft-wrapped paragraph keeps the marker at the paragraph's
   right edge;
2. a nested isolate across a soft wrap keeps Hebrew, marker, and trailing
   text in Chromium's order;
3. an isolate containing `<br>` keeps the opposite, forced-break ordering.

The existing cascade, ligature, and joiner suites now assert the standards-
based `isolate-override` computed value for `<bdo>`.

## Measured gates

Against Chromium 158.0.8127.0:

- Atomic-marker differential matrix: **182 pages / 546 boxes, all agreeing**.
  It covers nested isolate, isolate-override, embed, override, and `<bdo>`
  variants in both directions, with soft wraps and explicit `<br>` boundaries.
- A second focused soft-wrap/forced-break probe: **9 pages / 27 boxes, all
  agreeing**.
- `make reference-diff`: **36 pages / 321 boxes, all agreeing**.
- Focused suites 468, 1035, 1083, and 1446 pass.
- `make -j2 test`: **1,241/1,241 engine suites** and **114/114 cross-origin
  checks**.
- `make bidi-conformance`: **861,948/861,948** conformance cases.

## Still open

The broader `/tmp/atomic-wrap` probes still have the `ascii-pre` and
`text-fffc-no-space` atomic-inline placement mismatches. They are tracked in
[the follow-up task](../tasks/1446-atomic-inline-placement-across-wrapped-bidi-lines.md).
The older `/tmp/bidi-markers` corpus also has `ltr-bdo` and `rtl-iso`
differences; both use `white-space: pre-wrap`, and their preserved-space line
breaking remains a separate open issue. This phase does not claim those cases
or every broader whitespace corpus are fixed.

The focused ASan target was attempted but stopped when sandbox memory pressure
prevented it from completing; no sanitizer pass is claimed. `make fuzz` could
not start because its `build-asan/litebird` prerequisite is a CI-only build.
