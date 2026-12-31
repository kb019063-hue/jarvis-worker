# Phase 1751 — a `close-quote` at quote depth 0 paints nothing, and `quotes` is read

**Phase 1751, [finding 1751](../findings/1751-a-close-quote-at-depth-zero-painted.md).**
The second still-open bullet of
[the generated-box row](../tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md)
(host `docs/tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md`):
a `close-quote` with no `open-quote` before it was painted, and the
`quotes` property was not read by content evaluation at all. CSS
Generated Content 3 §2.4 is explicit on both: at quote depth 0 a
`close-quote` inserts nothing, and the strings inserted are the pairs
the element's `quotes` property names — one pair per depth, the last
pair reused past the list's end, and nothing at all under
`quotes: none`, where the depth still moves.

## What was wrong

Measured on `main` `940193124` against Chromium 158.0.0.0
(`tools/watch/chrome.sh`), 300px hosts in `font: 16px/12px monospace`,
in one page in document order so the document-global depth each case
starts at is the one the cases before it left (inline-block widths in
glyphs, the used width over a one-glyph reference box):

| case | Chromium 158 | here before |
| :--- | :--- | :--- |
| `a` block `close-quote` at depth 0 | host 0px, `300px`/`0px` | host 12px, `300px`/`12px` |
| `b` block `open-quote` | host 12px | host 12px |
| `c` block `close-quote` (closes `b`) | host 12px | host 12px |
| `d` block `close-quote` at depth 0 again | host 0px | host 12px |
| `e` `quotes: "AA" "B" "CCC" "D"`, open open | 5 glyphs | 2 glyphs |
| `f` close close (`auto`) | 2 glyphs | 2 glyphs |
| `g` `quotes: "AA" "BB"`, open open open | 6 glyphs | 3 glyphs |
| `h` `quotes: none`, open close | 0 glyphs | 2 glyphs |
| `i` close ×4 (`auto`) | 3 glyphs | 4 glyphs |
| `j` `quotes` on the `::before` itself, open | 4 glyphs | 1 glyph |
| `k1` `quotes` inherited from its parent, open | 3 glyphs | 1 glyph |

Every quote keyword evaluated to a straight `"` (or nothing):
`evaluate_content` knew no depth and no pairs, and no `ComputedStyle`
field or cascade branch stored the `quotes` property — only the
script-facing reader (`normalize_quotes`, the initial value) knew the
name. The computed `quotes` read back correctly throughout; the paint
never looked at it. A proportional-font probe (`font: 16px sans-serif`)
also pinned what `auto` paints: Chromium's `open-quote` measures
8.297px, to the digit its literal U+201C, so the initial pairs are the
curly ones, `“`/`”` then `‘`/`’`, not the straight quotes this engine
used to paint.

## What changed

- `include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`:
  `ComputedStyle` gains the inherited `quotes` pairs and a
  `quotes_none` flag (the initial value is the two curly `auto`
  pairs); `apply_longhand` parses `quotes` — `auto`, `none`, or an
  even list of strings decoded with the existing string decoder, an
  un-pairable value keeping what stood, `inherit`/`unset` keeping the
  inherited copy and `initial` resetting. The pairs are copied in
  `resolve_style`'s inherited list and in
  `ComputedStylePool::inherited_only`, and hashed with the style.
- `evaluate_content` takes the generated box's style and a depth to
  carry: `open-quote` inserts the pair for the current depth (the
  last pair past the list's end) and deepens it, `close-quote`
  shallows first and inserts that pair's closing string, inserting
  nothing at depth 0, `no-open-quote`/`no-close-quote` move the depth
  only, and under `quotes: none` the depth moves and nothing is
  inserted. Callers that pass neither (style resolution's own
  evaluation) start at depth 0 with the `auto` pairs.
- `src/layout/LayoutTree.cpp`: the depth lives on the layout's
  `CounterContext`, so it is the document's — carried across elements
  in layout (document) order, the way Chromium carries it — and each
  generated box is evaluated against its own resolved style, which
  is where a `quotes` declared on the `::before` itself or inherited
  from the element takes effect. The evaluated text is kept for the
  used-size reader even when it is empty (a depth-0 `close-quote`, or
  anything under `quotes: none`), so those boxes answer a size
  (`300px`/`0px`, `0px` wide) instead of `auto`.
- Suite 364's one expectation that pinned the old straight-quote
  cascade text now expects the curly pair Chromium paints.

## Verification

- Suite 1751 (the table above, asserted in glyphs so no font metric
  is copied into it) passes; it failed at its first assertion before
  the change. Neighbours pass alone: 364, 818, 930, 1045, 1249, 1274.
- Conformance 1973/1973, DOM 678/678, JS 1202/1203, URL 1188/1188,
  XML 1718/1718; WPT 20314/20837 subtests pass, 0 failing unlisted;
  render-conformance passes (45016 canvas checks); diff-trees: 0
  differ over 4×1500 pages; diff-xml: 0 DIFFER over 4000 documents,
  3000/3000 round trips.
- The unit suites: 1,447 suites in three processes — the first
  stretch aborted at suite 906 on its 216ms-against-200ms time bound
  under sandbox load (it passes at the head of the next stretch), and
  the second at a websocket suite whose thread spawn the sandbox
  refused (the same documented class); the third stretch ran out
  clean. 988 + 175 + 284 = 1,447.

## Still open

The rest of the 990 row stands as it was: lists holding `url()` or
alternative text, a list that is not a content list, and the computed
`content` of a list with a `var()` in it. The quote depth is moved by
the layout build itself, so a subtree laid out twice in one build
(the counter stacks have the same exposure) would move it twice;
nothing in today's layout does that to generated boxes.
