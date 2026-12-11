# Phase 1064 — a selection `modify` moves and extends the way Chromium does

**Finding:** [`docs/findings/1064-a-selection-modify-moves-the-way-chromium-moves.md`](../findings/1064-a-selection-modify-moves-the-way-chromium-moves.md)

Phase 918's `extend()` write-up left one line of task 935 open:
`Selection.prototype.modify` was `undefined` here and a function in
Chromium, and jsdom has no `modify` either, so the selection
differential could not grade it. This phase measured it against
Chromium 158 directly — four probe pages, 502 questions, each case on
its own page (`build/probe1064*.py`, kept out of the commit; their
chromium/jsdom/engine outputs are the numbers quoted below) — and
implemented it to the browser's answers. Where the references could
disagree they do (jsdom has no `modify` at all), so Chromium is the
only oracle, and every row this phase pins reads engine == Chromium
there.

## What changed

- **`src/js/DomTraversalBindings.cpp` — `modify` (the bound method):
  it never throws.** Wrong arity, a bad or wrong-typed type, direction
  or granularity are all no-ops that leave the selection exactly as it
  was; the three words are case-insensitive ASCII (`MOVE`/`FORWARD`/
  `CHARACTER` moves like the lowercase spelling); direction `none` is a
  no-op for every granularity; `heading` and `wordboundary` are
  permanent no-ops even on a range; an empty selection (`rangeCount 0`)
  is a no-op for valid and invalid arguments alike. On a successful
  call `move` leaves a `Caret` and `extend` a `Range`, with
  `direction` read from focus versus anchor — `none` for a caret,
  `forward` when the focus sits after the anchor, `backward` when it
  sits before (the flip rows of probe C).
- **character** steps one grapheme cluster: a skin-tone modifier and a
  ZWJ family are each one step (`e` 0→5→6→7→18→19), blocks and `<br>`
  are crossed directly (`a@6`→`b@0`, `l@5`→`l#2@0`), the document's
  edges clamp, and a block whose text starts with spaces reads from its
  **visible** start: a modify onto `(h3,0)` lands `h3@3`, collapse
  keeps the raw point, and the last block's end clamps there.
- **word** runs per composed inline segment: forward to the run end
  (spaces skipped to the next non-space run), backward to the nearest
  non-space run **start**, CJK script runs split per script
  (日本語 | の | テキスト | です), an emoji with a modifier is its own
  word, and a space glued to a combining mark still splits — the mark
  is its own segment (`k` 2→4), which is a word rule, not the
  grapheme clustering underneath it.
- **sentence** breaks per run, after `[.!?]` + spaces **unless the next
  non-space is lowercase** (SB8: `bar. baz` does not break, so
  `s` 0→5→10→17→21→`c@0`), never across blocks; a run's end steps to
  the next run's visible start. **sentenceboundary** is its own
  granularity: forward to the next terminator at-or-after the caret
  (or the run end), backward to the nearest boundary strictly before —
  different from `sentence` on the same position (`s` 10 forward:
  17 for `sentenceboundary`, 10 for `sentence`).
- **line** maps the caret's pixel column onto the target line's
  grapheme boundaries — the last boundary at or before the column,
  with an exact hit shared by two boundaries taking the later one,
  which is how Chromium resolves both measured tie shapes — clamped to
  the line's ends, `<br>` a line boundary, and the column carries
  across blocks (`s` 15 backward → `w` 15). **lineboundary** stops at
  the line's visible end (a trailing space is not a caret position:
  `r` 14 forward → `r@17`) and never leaves the line.
  **paragraph** walks `<br>`-split segments at the same column
  (`l` 5 forward → `l#2@5`, first segment clamps). Both keep Chromium's
  element presentation where a line start at text offset 0 reads as
  `(parent, index)` after an extend (`l` extend → focus `(l,2)`), and
  **documentboundary** reads the visible document ends.
- **move on a two-ended selection** collapses onto the document-order
  **end** going forward and the **start** going backward — no
  granularity step (`(w,0)-(w,7)` forward reads `w@7`, backward `w@0`;
  `selectAllChildren(p)` forward collapses to `a@6`) — while the other
  granularities step from the **focus** first and collapse
  (`word` forward from the same range reads `w@8`), and on a range
  `lineboundary`/`sentenceboundary` step from the focus too. **extend**
  always steps the focus from where it is and keeps the anchor raw,
  except that an anchor which ends up as the range's later end at text
  offset 0 reads as the position before that block (`b0-ext-bwd`:
  `P@0`), while a range start at text offset 0 stays text (`l@0`,
  `w@0`).
- **canonical presentation:** a successful modify reads an element
  start through its first visible text (`(p,0)` → `a@1` after
  move-forward) and a no-move canonicalizes nothing (`(p,0)` backward
  stays `P@0`); stepping backward onto a text offset 0 whose previous
  sibling holds text presents the end of that text (`op@1` → `mn@2`,
  the same caret `op@0` spells), while a previous `<br>` or nothing at
  all keeps the text (`l#2@0`, `b@0`). `collapse`,
  `setBaseAndExtent` and `selectAllChildren` never canonicalize.
- **`Ctx` — layout matching:** each line's fragment texts are matched
  against the node's real units with a space-skipping matcher
  (`match_frag`), so per-line ranges stay on the node's offsets when
  layout drops a trimmed or wrap-point space (the `r` line chain reads
  `r@9`, not `r@8`), and the text collection runs over the whole
  document (`documentElement`, `head` skipped) — Chromium's `modify`
  is document-wide, and a suite's TestPage content hangs beside
  `document.body`, not in it.

## What the suite pins

[`tests/suites/1064-a-selection-modify-moves-the-way-chromium-moves.cpp`](../../tests/suites/1064-a-selection-modify-moves-the-way-chromium-moves.cpp)
pins 100+ expectations, every one measured engine == Chromium: the
never-throws validation, the character/word/sentence chains including
the emoji and CJK runs, the line/paragraph/lineboundary latin rows,
the two-ended move/extend split, the element-point and
space-crossing presentations, the direction/type reporting, and —
after the landing session's return — the visual `left`/`right` pair
and `paragraphboundary` (LTR answers from its `smodf` page, RTL
character rows through `tools/watch/chrome.sh`).

Deliberately not pinned, each recorded in the finding: rows whose
**target** is a heading or a CJK/emoji run depend on font metrics the
engine and Chromium render differently (the engine's UA heading sizes
and fallback glyph advances differ; the numbers are in the finding);
the **stale caret x** Chromium keeps across repeated `line` calls is
Chromium-only — this engine reads a fresh x every call; and
`Range.toString`'s `\n` joins are a pre-existing gap outside `modify`.
After the return: Chromium resolves `left`/`right` without the mirror
on `sentence` and `paragraphboundary` in an RTL paragraph, and this
engine lays no line pieces onto an RTL-script run (word/sentence/line/
paragraph do not move over Hebrew text; character steps do) — both
families stay wrong, recorded in the finding, and row 935 stays open
for them.

## The return and its mend

The landing session's page of what an editor does when `modify`
exists lost 32 of 86 lines: `left`/`right` moved nothing and
`paragraphboundary` did not move a caret. The mend resolves the visual
pair against the paragraph's direction and stops `paragraphboundary`
at the paragraph's own end or start; the same pages re-run through
`tools/watch/try.sh` now read **LOST 0** on both (`smodf` 86 lines,
`smod` 3,475 with 2,692 mended). The full account is in the
[finding](../findings/1064-a-selection-modify-moves-the-way-chromium-moves.md).

## Gates

`./build/test_suite` 974/974 (the new suite included), `make
dom-conformance` 678/678, `make security-worker` 17/0,
`tools/ci/check_numbers.py`, `check_suites.py`, `check_docs.py --base
origin/main` all clean, `make -j2 asan-suite
SUITE=tests/suites/1064-…cpp` passes after the push.
