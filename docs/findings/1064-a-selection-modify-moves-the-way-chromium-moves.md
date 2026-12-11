# Finding 1064 — a selection `modify` moves and extends the way Chromium does

**Severity:** `Selection.prototype.modify` does not exist here at all
(`undefined`; a function in Chromium 158), so any page that moves or
extends a selection through the standard API — editors, toolbars,
anything driven by `modify('move', 'forward', 'word')` — throws a
`TypeError` on the first call, and the selection differential cannot
grade a method the engine does not have. jsdom has no `modify` either,
so the only oracle is Chromium: four probe pages, 502 questions,
measured against Chromium 158 (`build/probe1064*.py`, kept out of the
commit; their outputs are the numbers below), each case on its own
page. Every row this phase pins reads engine == Chromium there.

**Found by:** the open line of task 935's write-up — "Still open:
`Selection.prototype.modify` (`undefined` here; a function in
Chromium). jsdom has no `modify` either, so the selection differential
cannot grade it — a Chromium-and-spec measurement of its granularities
would be its own task" — which this phase is.

**What changed:** `src/js/DomTraversalBindings.cpp` gains the whole
method: never-throws validation (bad arity, bad or wrong-typed
arguments and direction `none` are no-ops; the words are
case-insensitive; `heading`/`wordboundary` never move; an empty
selection is a no-op), and the ten measured granularities —

- **character**: one grapheme cluster (emoji skin tone and ZWJ family
  one step each), blocks and `<br>` crossed directly, document-edge
  clamps, block starts read from the visible text;
- **word**: composed inline runs — forward to the run end skipping
  spaces, backward to the nearest non-space run start, CJK script runs
  split per script, a space glued to a combining mark still splits
  (`k` 2→4);
- **sentence**: per run, after `[.!?]` + spaces unless the next
  non-space is lowercase (SB8), never across blocks;
  **sentenceboundary** its own granularity (10 forward → 17, where
  `sentence` stops at 10);
- **line / lineboundary / paragraph / documentboundary**: the caret's
  pixel column mapped onto the target line's grapheme boundaries (the
  last boundary at or before the column, an exact shared hit taking the
  later one — both measured Chromium tie shapes), the column carried
  across blocks, each line's visible end (trailing spaces excluded) as
  the lineboundary edge, `<br>`-split segments for paragraph;
- **move on a two-ended selection** collapses onto the document-order
  end (forward) / start (backward) with no granularity step, while the
  other granularities step from the focus first; **extend** keeps the
  anchor and moves the focus raw, with a range's later end at text
  offset 0 reading as `(parent, offset)` (`b0-ext-bwd`: `P@0`) and a
  line-start target as `(parent, index)` (`l` extend → `(l,2)`);
- **canonical presentation** on a successful move: element starts
  descend to their first visible text (`(p,0)` → `a@1`), a no-move
  canonicalizes nothing (`(p,0)` backward stays `P@0`), and stepping
  back onto a text offset 0 presents the previous text's end
  (`op@1` → `mn@2`).

The layout under it matches each line's fragment texts to the node's
real units with a space-skipping matcher (`match_frag`) so per-line
ranges survive dropped spaces, and collects text over the whole
document (`documentElement`, `head` skipped) because Chromium's
`modify` is document-wide.

**Measured, not pinned** (all recorded here so the next reader does
not mistake them for bugs): rows whose *target* is a heading or a
CJK/emoji run depend on font metrics the engine renders differently
from Chromium — the engine's UA heading advances and CJK/emoji
fallback widths differ, so `paragraph-more`'s heading rows and
`line-steps-br`'s emoji chain land on different columns (e.g.
`h2` 4 forward → engine `h2@3`, Chromium `h2@2`); Chromium also keeps
a **stale caret x** across repeated `line` calls (a `line` after a
`line` re-reads the old column — `l5-bwd2` reads `e@7` in Chromium,
`e` 6 here), which this engine does not reproduce (fresh x each call,
by design); and `Range.toString`'s `\n` joins are a pre-existing gap
outside `modify`. The suite pins the latin, metric-independent rows —
974/974 with it, asan clean.

## The return and its mend (11 December)

The landing session tried the pull request alone on `main` `f5b9dbd`
with a page that asks first whether `modify` exists and falls back to
a `Range` the way an editor does (its note on the pull request,
7625284788): **32 of 86 lines lost** — `left` and `right` did nothing
at all (0 of 504 valid-word calls moved; Chromium moves in 466) and
`paragraphboundary` did not move a caret.

What Chromium 158 answers, re-measured for the mend:

- **`left` and `right` are visual.** In left-to-right text right is
  `forward` and left `backward` (a character right of a caret at 2 in
  `one` reads 3, a character left reads 1); in a right-to-left
  paragraph the pair mirrors (right of caret 2 in `אבג דהו abc` reads
  1, left reads 3), and a rightward step at the paragraph's right edge
  walks back to the previous text's end (caret 0 → the previous
  paragraph's visible end, `q1/text:24`).
- **`paragraphboundary` stops at the paragraph's own end or start**,
  never crossing: a forward extend from mid-paragraph lands on the text
  at the end (`q1/text:24`), a backward extend on the text at the
  line's start (`q1/text:0` — the raw text point, not the
  `(parent, index)` a `lineboundary` start spells), and a caret
  already at the end extending forward stays there.

The mend accepts `left`/`right` in validation and resolves them
against the focus's paragraph direction (the block's resolved
`direction` style, else the nearest `dir` attribute), and adds
`paragraphboundary` as the segment's last or first line edge with no
`present_line_start` conversion. Verified on the landing session's own
pages through `tools/watch/try.sh`: `smodf` **LOST 0** (86 lines; 5 of
main's 7 differences mended) and `smod` **LOST 0** (3,475 lines;
2,692 mended, 765 still differing — before `modify` existed 2,238 of
those lines were a `TypeError` on `main`). The suite grew the mend's
laws: rows for the visual pair and `paragraphboundary`, the LTR answers
from `smodf` and the RTL character rows through
`tools/watch/chrome.sh`.

**Left for the row (935 stays open):** Chromium resolves `left` and
`right` without the mirror on the `sentence` and `paragraphboundary`
granularities of an RTL paragraph (a rightward `sentence` step from
caret 2 reads the run end 11, not the sentence start 0), and this
engine's layout puts no line pieces onto an RTL-script run, so
word/sentence/line/paragraph do not move over Hebrew text — character
steps do. The `smod` page's remaining differences are these plus the
rows recorded above (metrics, stale-x, `Range.toString`'s `\n` joins).

**Write-up:** [`docs/phases/1064-a-selection-modify-moves-the-way-chromium-moves.md`](../phases/1064-a-selection-modify-moves-the-way-chromium-moves.md)
