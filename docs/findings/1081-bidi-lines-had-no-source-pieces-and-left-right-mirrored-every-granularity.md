# Finding 1081 — bidi-rewritten lines had no source pieces and `left`/`right` mirrored every granularity

**Severity:** On any paragraph containing Hebrew or another right-to-left
script (`<p dir="rtl">אבג דהו abc</p>` or `<p>אבג דהו</p>`), `Selection.prototype.modify`
with `word`, `sentence`, `sentenceboundary`, `line`, `lineboundary`,
`paragraph` or `paragraphboundary` could not move at all, because
`apply_bidi_to_line` rewrites a line's fragments into visual order and
reverses odd-level text so `match_frag` matched zero pieces onto the
text node. And in a `dir="rtl"` paragraph, `left` and `right` mirrored
all nine granularities uniformly where Chromium 158 mirrors only three
(`character`, `word`, `lineboundary`) and treats `right` as `forward`
and `left` as `backward` for the other six.

**Found by:** Phase 1064's finding on task 935 ("Left for the row (935
stays open)"): the two remaining gap families on the landing session's
wider `smod` page.

**Root causes (measured against Chromium 158 and Blink's
`third_party/blink/renderer/core/editing/selection_modifier.cc`):**

1. **`left` and `right` split by granularity.** Blink's
   `ModifyMovingRight` / `ModifyMovingLeft` and
   `ModifyExtendingRight` / `ModifyExtendingLeft` mirror by the focus
   paragraph's direction on `character`, `word` and `lineboundary`
   (in `dir="rtl"` on `q4` `"אבג דהו abc"`, length 11, from offset 2:
   `character` right → 1 / left → 3, `word` right → 0 / left → 3,
   `lineboundary` right → 0 / left → 11), while `sentence`, `line`,
   `paragraph`, `sentenceboundary`, `paragraphboundary` and
   `documentboundary` take `right` as `forward` and `left` as `backward`
   regardless of paragraph direction (`sentence` right → 11 / left → 0,
   `paragraphboundary` right → 11 / left → 0). Phase 1064's mend had
   applied `rtl_at(focus)` across every granularity.
2. **Bidi-rewritten fragments could not match back to their DOM text.**
   `apply_bidi_to_line_impl` (`src/layout/LayoutBox.cpp`) runs whenever
   a line has an odd bidi level, splits fragments at level changes,
   reorders the runs visually, and writes odd-level piece text backwards
   with mirrored brackets (`is_rtl_visual = true`). `Ctx::build_text_info`
   and `Ctx::line_points` (`src/js/DomTraversalBindings.cpp`) matched
   `frag.text` directly against the node's logical UTF-16 units, which
   always failed on reversed or reordered pieces, leaving `ref.pieces`
   empty and `line_of` / `line_points` dead for every non-character
   granularity.
3. **Visual geometry and uncased scripts on rewritten lines.** Once
   pieces exist:
   - `line_edge` took `points.front()` / `points.back()` (sorted by
     visual `x`), which are inverted on RTL lines; line and paragraph
     boundaries are logical min/max offsets;
   - `lineboundary` called `present_line_start`, turning `text@0` into
     `(element, 0)` on backward extend where Chromium keeps `text@0`;
   - `caret_x` summed logical piece widths from `line->rect.x` instead
     of reading the piece's visual `frag.rect.x` (and measuring the
     logical tail when `frag.is_rtl_visual`), inverting multi-line RTL
     `line` and `paragraph` moves;
   - `map_column` clamped out-of-span columns to the visual outer point
     instead of the logical edge on that side (`q1`/`q7` → `q4@8`
     instead of Chromium's `q4@11`, and past a mixed-LTR line's right
     edge onto `4` instead of `11`), and let an adjacent fragment's
     endpoint win when a column fell inside a neighboring run; on a
     non-rewritten line (such as Latin text inside `dir="rtl"`),
     `line_points` also omitted non-final fragments' right-hand `end`
     boundary so per-fragment hit testing landed one character short at
     fragment seams (`w1@40` → `w2@9` instead of `w2@10`), and a line's
     logical start and end were not placed at the line's base-direction
     outer edges (`r1@0` → `r2@11` instead of `r2@0`, `w2@0` → `w1@61`
     instead of `w1@90`);
   - `paragraph` forward on the last segment returned `false` instead of
     stopping on the segment's own end (`q4` / `q7` right → logical
     end), while backward on the first segment clamps;
   - `class_of_cluster` checked `unicode::is_cased` + ASCII alphanumerics
     only, classifying uncased alphabetic scripts (Hebrew, Arabic, etc.)
     as `WClass::Other` so `"אבג123דהו"` and
     `<span>אבג</span><b>abc</b><span>דהו</span>` split into three words
     where Chromium keeps one; and `next_raw` / `prev_raw` stalled when
     starting directly on an inline sibling seam (`a@3` or `b@0`);
   - `<pre>` lacked `white-space: pre` in Litebird's UA stylesheet (only
     `DomStyleBindings` synthesized `"pre"` for `getComputedStyle`),
     collapsing `<pre dir="rtl">אבג דהו\nזחט abc</pre>` onto one line so
     `lineboundary` and `paragraphboundary` at offset 7 (before `\n`)
     advanced to 15 instead of staying at 7; preserved `\n`/`\r` did not
     split `build_segments`, multi-space `InlineItem::Type::Space`
     fragments on rewritten lines clipped at `logical_last == 1`, and
     forward `cross_segment` within the same `LayoutBox` (`<br>` or
     preserved `\n`) targeted `(blk->node, 0)` instead of the next
     segment's own start.

**What changed:**

- `include/litebird/layout/LayoutBox.hpp`, `src/layout/LayoutBox.cpp`:
  `FragmentSource` (`text`, `source_fragment`, `logical_first`,
  `logical_last`) stored in `LineBox::sources` parallel to
  `LineBox::fragments` when `apply_bidi_to_line` rewrites a line (empty
  otherwise, skipped on word-width probes, and leaving
  `sizeof(InlineFragment) < 128` untouched).
- `src/js/DomTraversalBindings.cpp`:
  - `apply_modify` mirrors `left`/`right` on `character`, `word` and
    `lineboundary` only;
  - `Ctx` supplies default `white-space: pre` for `<pre>`, `<xmp>`,
    `<plaintext>` and `<listing>` (falling back to zero-specificity
    `:where(...)` when an author `<style>` mentions `white-space`);
  - `build_text_info` groups rewritten fragments by `source_fragment` in
    ascending logical order, matches each source text once via
    `match_frag` (keeping full extent on non-text `Space` fragments),
    and records per-piece UTF-16 slices tagged with their visual
    fragment index; `build_segments` breaks segments at preserved
    `\n`/`\r` as well as `<br>`, and `move_sentence`,
    `move_sentenceboundary` and forward `cross_segment` within the same
    block resolve the next segment's start via `present_line_start`;
  - `caret_x` and `line_points` position boundaries from `frag.rect.x`
    (measuring the logical tail on `is_rtl_visual` pieces), keep both
    edges of every fragment for per-fragment hit testing, place each
    line's logical start and end at its base-direction edges, and check
    `line_edge(line_id, false)` in `present_line_start`; `line_edge`
    selects logical min/max via `compare_points`, `lineboundary` keeps
    `text@0`, `map_column` clamps columns outside `[min_x, max_x]` to
    the logical edge on that side and hits the containing fragment
    inside the span, `paragraph` forward on the last segment lands on
    its end, `class_of_cluster` consults Unicode `Alphabetic` and
    `Decimal_Number` ranges from `RegExpUnicodeTables`, and
    `next_raw`/`prev_raw` step across shared inline-sibling boundaries.

**Verification:** `tools/watch/try.sh` on `smod3` (6,419 lines: `2,539 mended, LOST 0`),
`smod2` (3,509 lines: `659 mended, LOST 0`), `smod` (3,475 lines:
`125 mended, LOST 0`), `smodf` (86 lines: `0 mended, LOST 0`), the
per-place `par_smod2` probe (`31/31` forward and `31/31` backward from
`w1`, `28/28` backward from `w2`, `4/4` forward from `r1`, `10/10`
forward and `10/10` backward from `pr1`, 0 places lost), and 535
targeted bidi probe rows against Chromium 158;
`make -j2 suite SUITE=selection_modify_moves_over_rtl_runs_and_bidi_lines`
passes alone, and `make -j2 test` passes all 988 suites (114
cross-origin checks). Nothing from row 935 remains open.

**Write-up:** [`docs/phases/1081-selection-modify-moves-over-rtl-runs-and-bidi-lines.md`](../phases/1081-selection-modify-moves-over-rtl-runs-and-bidi-lines.md)
