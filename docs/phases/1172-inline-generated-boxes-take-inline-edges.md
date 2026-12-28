# Phase 1172: inline generated boxes take their inline edges

A generated `::before` or `::after` with `display: inline` was inserted into
ordinary block and inline-block hosts as a bare `TextNode`. The inline-formatting
pass therefore saw only the generated string, not an inline box: its horizontal
margins, padding and border did not contribute to the line's advance. The
separate empty-content branch returned no box at all outside flex and grid
hosts, so an empty inline pseudo-element with padding and border disappeared.

Chromium 158's measured shrink-to-fit widths (16px/20px monospace) are
58.17px for `content: "x"` with 4px padding and a 1px border, 48.53px for
`content: ""` with the same edges, and 58.53px for the empty box with an
additional 5px left and right margin. The engine previously returned 48.16px,
38.53px and 38.53px respectively. A real empty `<span>` with the same padding
and border is the 48.53px control.

For inline generated boxes in ordinary hosts, `LayoutTree` now creates an
`InlineNode` wrapper and, when the content is non-empty, a text child whose
style inherits from the pseudo-element. The wrapper reaches the existing
`collect_items` path, which lays out margins, padding and borders as inline
spacers. An empty inline pseudo-element retains the wrapper so its edges can
participate. Flex and grid hosts keep their separate blockification path.

Generated background images remain on the text fragments, with the full
background-layer geometry and transform declaration retained; this preserves
the existing generated-inline image behavior while moving box edges to the
wrapper.

The min-content walk carries the edges of empty inline boxes into an adjacent
unbreakable word (or into the pending edge run when no word is present). Focused
probes for empty `::before` and `::after` margins pass in zero-width
shrink-to-fit hosts, empty and word-bearing inline hosts, body pseudo content,
and adjacent inline siblings. A paired 60px wrapping fixture also keeps control
words on one line while generated margins push the tail to the next line.

Junco clarified that the watch page was discarded and described the case as an
empty generated inline with `margin: 0 5px` between text. A minimal
shrink-to-fit reproduction compares `left<span></span>right` with the same
line whose empty span has `::before { content: ""; display: inline; margin:
0 5px }`. Chromium 158 gives the generated span a 10px `getBoundingClientRect`
width. Before the latest fix, this engine advanced the enclosing shrink-to-fit
line by 10px too, but reported the empty span itself as 0px wide because the
geometry synchronizer discarded its margin-only spacer fragments. It now keeps
positive generated-inline edge fragments in that geometry walk; the empty span
rect is 10px locally, matching Chromium. The regression asserts both owner
rects and the enclosing-line width delta. The landing watch still needs to
remeasure its row before this discrepancy can be considered cleared.

The focused suite passes locally after the inline-item, min-content and
inline-owner-geometry changes. Its numeric Chromium measurements are retained
in the comments; the edge assertions compare against same-shape controls so
font metric rounding does not make an otherwise correct contribution fail in
the full-suite run. The existing generated-box flow, image-painting and empty
positioned/floated-box suites also pass.

Earlier implementation validation: `make render-conformance` (77/78
reftests, one recorded RTL-inline-order difference; 41/41 body-origin pages;
45,016/45,016 Canvas checks); `make -j2 conformance` (1,973/1,973),
`make js-conformance` (1,154/1,158; 90/90 fixed probes), `make
dom-conformance` (678/678), `make url-conformance` (1,188/1,188), `make
xml-conformance` (1,718/1,718), `make wpt` (9,570/9,824; 254 listed failures,
0 unlisted), `make diff-trees` (6,000 corrected trees), `make diff-xml` (4,000
documents, 0 disagreements; 3,000 round trips), focused ASan, `make fuzz`
(parser 400, pipeline 400, XML 600 mutations, media 2,400, colour 5,009,
Brotli 2,000 mutations, network 57 curated + 150 mutations; 0 findings).

After the inline-owner geometry fix: the focused suite passes and `make -j2
test` passes all 1,043 engine suites and 114 cross-origin checks.

## Still open

The browser watch still sees the empty generated box's `margin: 0 5px` as 0px
of line contribution where Chromium 158 measures 10px, despite the focused
margin-only and shrink-to-fit probes passing. Reproduce that exact shape before
closing the task. Inline generated boxes in flex/grid containers remain on
their existing blockification path and are outside this task's scope.

## Files

- `src/layout/LayoutTree.cpp`: represent an ordinary inline generated box as
  an `InlineNode` with an optional text child.
- `src/layout/FloatTableLayout.cpp`: include inline box edges adjacent to
  unbreakable words in min-content sizing.
- `tests/suites/1172-an-inline-generated-box-takes-its-edges.cpp`: browser-sized
  widths for text and empty inline pseudo-elements, plus the real-inline control.

## Described in

- CSS 2.1 §9.2.2 and §10.3.1 (inline box margins, borders and padding).
- CSS Pseudo-Elements 4 §4.1 (generated pseudo-element boxes).
- [`docs/tasks/990-an-inline-generated-box-takes-no-padding-border-or-margin.md`](../tasks/990-an-inline-generated-box-takes-no-padding-border-or-margin.md).
