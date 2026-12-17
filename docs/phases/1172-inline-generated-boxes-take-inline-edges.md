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

The min-content walk now carries the edges of empty inline boxes into the
adjacent unbreakable word (or into the pending edge run when no word is
present). This matters for shrink-to-fit inline blocks: before the change, a
zero-width containing block measured a host with `::before { margin: 0 5px }`
at the word's width alone (40px), omitting both margins. The focused suite
checks empty `::before` and `::after` margins against a same-word control,
along with the three Chromium-measured generated widths and a real-span
control.

The focused suite passes after both the inline-item and min-content changes.
Its numeric Chromium measurements are retained in the comments; the edge
assertions compare against same-shape controls so font metric rounding does
not make an otherwise correct contribution fail in the full-suite run. The
existing generated-box flow, image-painting and empty positioned/floated
generated-box suites also pass.

Validation on this head: `make -j2 test` (1,043 engine suites and 114
cross-origin checks); `make render-conformance` (77/78 reftests, one recorded
RTL-inline-order difference; 41/41 body-origin pages; 45,016/45,016 Canvas
checks); `make -j2 conformance` (1,973/1,973), `make js-conformance`
(1,154/1,158; 90/90 fixed probes), `make dom-conformance` (678/678),
`make url-conformance` (1,188/1,188), `make xml-conformance` (1,718/1,718),
`make wpt` (9,570/9,824; 254 listed failures, 0 unlisted), `make diff-trees`
(6,000 corrected trees), `make diff-xml` (4,000 documents, 0 disagreements;
3,000 round trips), `make -j2 asan-suite
SUITE=tests/suites/1172-an-inline-generated-box-takes-its-edges.cpp` (passed),
`make fuzz` (parser 400, pipeline 400, XML 600 mutations, media 2,400,
colour 5,009, Brotli 2,000 mutations, network 57 curated + 150 mutations;
0 findings), `python3 tools/ci/check_suites.py`,
`python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check`.

## Still open

Nothing in the horizontal edge cases measured for this task. This phase does
not change inline layout for flex/grid items, which remains on the existing
blockification path.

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
