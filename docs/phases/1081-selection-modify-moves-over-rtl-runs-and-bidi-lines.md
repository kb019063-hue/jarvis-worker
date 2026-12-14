# Phase 1081 — `Selection.prototype.modify` moves over RTL runs and bidi lines

**Finding:** [`docs/findings/1081-bidi-lines-had-no-source-pieces-and-left-right-mirrored-every-granularity.md`](../findings/1081-bidi-lines-had-no-source-pieces-and-left-right-mirrored-every-granularity.md)

Phase 1064 implemented `Selection.prototype.modify` and mended the
visual `left`/`right` pair and `paragraphboundary`, leaving row 935 open
for the two gap families its finding named:

1. In a `dir="rtl"` paragraph, Chromium 158 mirrors `left` and `right`
   on `character`, `word` and `lineboundary`, and keeps `right` as
   `forward` and `left` as `backward` on `sentence`, `line`,
   `paragraph`, `sentenceboundary`, `paragraphboundary` and
   `documentboundary`; Phase 1064 mirrored all nine.
2. Whenever `apply_bidi_to_line` rewrote a line containing an odd bidi
   level (any Hebrew or Arabic run, whether in `dir="rtl"` or in an LTR
   paragraph), `Ctx::build_text_info` could not match the reordered and
   reversed visual fragments back onto the DOM text node, leaving zero
   line pieces so `word`, `sentence`, `sentenceboundary`, `line`,
   `lineboundary`, `paragraph` and `paragraphboundary` did not move at
   all over RTL-script runs.

On `<p id="q1">one two three. Four five</p><p id="q4" dir="rtl">אבג דהו abc</p><p id="q7">אבג דהו</p>`,
against Chromium 158 (`tools/watch/chrome.sh`):

| call (after `s.collapse(...)`) | Chromium 158 | `main` (`96dec67b`) |
| :--- | :--- | :--- |
| `q4@2`, `modify('move', 'right', 'word')` | `q4@0` | `q4@2` (no pieces) |
| `q4@2`, `modify('move', 'left', 'word')` | `q4@3` | `q4@2` (no pieces) |
| `q4@2`, `modify('move', 'right', 'lineboundary')` | `q4@0` | `q4@2` (no pieces) |
| `q4@2`, `modify('move', 'left', 'lineboundary')` | `q4@11` | `q4@2` (no pieces) |
| `q4@2`, `modify('move', 'right', 'sentence')` | `q4@11` | `q4@2` (mirrored + no pieces) |
| `q4@2`, `modify('move', 'right', 'paragraphboundary')` | `q4@11` | `q4@2` (mirrored + no pieces) |
| `q7@2`, `modify('move', 'right', 'word')` | `q7@3` | `q7@2` (no pieces) |
| `q7@2`, `modify('move', 'left', 'line')` | `q4@11` | `q7@2` (no pieces) |

## What changed

- **`include/litebird/layout/LayoutBox.hpp`, `src/layout/LayoutBox.cpp`
  — `FragmentSource` and `LineBox::sources`.** When
  `apply_bidi_to_line_impl` rewrites a line into visual order (with
  `keep_fragment_width`, skipping discarded word-width probes), it
  populates `line.sources` parallel to `line.fragments` with each visual
  piece's `FragmentSource` (`source.text` in logical order,
  `source_fragment` index, and `[logical_first, logical_last)` in code
  points). Plain LTR lines return before `apply_bidi_to_line_impl`
  touches `line.sources`, leaving it empty, and keeping the record on
  `LineBox` preserves `static_assert(sizeof(InlineFragment) < 128)`.
  - `apply_modify` mirrors by `ctx.rtl_at(focus)` on `character`,
    `word` and `lineboundary`, resolves `right` to `forward` and `left`
    to `backward` on `sentence`, `line`, `paragraph`, `sentenceboundary`,
    `paragraphboundary` and `documentboundary`, canonicalizes
    `line`/`paragraph` moves via `present`, and descends `target` via
    `canonical_move_target` when an `extend` produces a backward range
    (`cmp > 0`).
- **`src/js/DomTraversalBindings.cpp` — bidi piece mapping, preserved
  `<pre>` newlines and visual geometry in `Ctx`.**
  - `Ctx` supplies default `white-space: pre` for HTML `<pre>`, `<xmp>`,
    `<plaintext>` and `<listing>` (using tag rules unless an author
    `<style>` mentions `white-space`, where zero-specificity
    `:where(...)` yields to any author selector) so preserved newlines
    break `<pre>` into lines as in Chromium;
  - `build_text_info` groups a rewritten line's fragments by
    `source_fragment` ascending, runs `match_frag` once per source
    fragment against the node's UTF-16 units, converts each piece's
    code-point slice via `utf16_offset` in logical order (keeping full
    extent on non-text `Space` fragments and keeping `pieces.back()`
    logically last for `line_ends_with_br` / `line_ends_with_newline`),
    and tags each `Piece` with its visual fragment index `fi` so a
    source fragment split across several bidi runs (`"אבג123דהו"`) keeps
    distinct slices; `build_segments` splits segments at preserved
    `\n`/`\r` as well as `<br>`, `move_sentence`,
    `move_sentenceboundary` and forward `cross_segment` within the same
    `LayoutBox` resolve the next segment's start through
    `present_line_start`, and backward `move_sentenceboundary` steps
    across intra-block segment boundaries while clamping at block edges;
  - `caret_x` and `line_points` place boundaries on a rewritten line
    from `frag.rect.x`, measuring the logical tail `[o, end)` when
    `frag.is_rtl_visual` and `[begin, o)` otherwise, record both edges
    of every fragment so per-fragment hit testing sees seam boundaries
    from either side, place each line's logical start and end at its
    base-direction edges (so `r1@0` and `w2@0` sit at the right edge of
    their `dir="rtl"` lines), and check `line_edge(line_id, false)` in
    `present_line_start`;
  - `line_edge` picks the logical first or last boundary on the line via
    `compare_points` (visual `x` order is reversed on RTL lines),
    `lineboundary` and `paragraphboundary` compare `edge` against
    `start` while keeping raw `text@0`, `line_of` assigns intra-line
    collapsed spaces (`white-space: pre-line`) to the line of the piece
    after them, and `paragraph` forward on the last segment lands on its
    logical end while backward on the first segment clamps;
  - `map_column` clamps columns outside `[min_x, max_x]` to the logical
    edge on that side (an LTR line's start on the left and end on the
    right, an RTL line's end on the left and start on the right —
    `q1`/`q7` → `q4@11`, and past a mixed-LTR line's right edge onto its
    logical end), restricts in-span matching to the fragment under the
    column, and takes the later point at same-direction LTR seams;
  - `class_of_cluster` consults Unicode `Alphabetic` and
    `Decimal_Number` ranges (`RegExpUnicodeTables.hpp`) so uncased
    scripts join word runs (`"אבג123דהו"` and
    `<span>אבג</span><b>abc</b><span>דהו</span>` are each one word), and
    `present` / `next_raw` / `prev_raw` step across inline-sibling
    boundaries only within the same `LayoutBox` and without crossing a
    preserved newline.

## What the suite pins

[`tests/suites/1081-selection-modify-moves-over-rtl-runs-and-bidi-lines.cpp`](../../tests/suites/1081-selection-modify-moves-over-rtl-runs-and-bidi-lines.cpp)
pins 144 assertions verified against Chromium 158: the `left`/`right`
split across all nine granularities in `dir="rtl"` (`move` and
`extend`), Hebrew runs in an LTR paragraph (`q7`), split-fragment
mixed-bidi words (`"אבג123דהו"` in `dir="rtl"` and LTR), inline-sibling
mixed-bidi word and character steps, multi-line `<br>` RTL `line`
navigation, cross-direction out-of-span column clamping, wrapping
LTR-to-RTL `paragraph`/`line` seam and edge-affinity cases (`w1`/`w2`,
`r1`/`r2`), preserved-newline `<pre>` (`pre1` RTL and `pr1` LTR) plus
same-block `<br>` segment crossings, and `smod4`'s backward
`sentenceboundary`, anonymous-block `character`, backward `line` extend,
`pre-line` collapsed-space `paragraphboundary`, and `<br>` element
`lineboundary` cases.

## How it was verified

- **`tools/watch/try.sh` trials against Chromium 158 and `origin/main` (`d6b9722`):**
  `smod4` (8,553 lines: `2,308 mended, LOST 0`), `smod3` (6,419 lines:
  `2,528 mended, LOST 0`), `smod2` (3,509 lines: `684 mended, LOST 0`),
  `par` (9 lines: `6 mended, LOST 0`), and `wsn` (7,345 lines:
  `2,890 mended, LOST 0`).
- **The suite alone:**
  `make -j2 suite SUITE=selection_modify_moves_over_rtl_runs_and_bidi_lines`
  prints `one_suite: 1 suite(s) passed, each alone`.
- **Plain-build targets and document checks:** `make -j2 test`,
  `make conformance`, `make js-conformance`, `make dom-conformance`,
  `make url-conformance`, `make xml-conformance`, `make wpt`,
  `make diff-trees`, `make security-worker`, `make check-numbers`,
  `python3 tools/ci/check_suites.py`,
  `python3 tools/ci/check_docs.py --base origin/main`, and
  `make -j2 asan-suite SUITE=tests/suites/1081-selection-modify-moves-over-rtl-runs-and-bidi-lines.cpp`
  all clean.
- **Still open:** nothing from row 935; the row is struck through.
