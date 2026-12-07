# Finding 894 — what a selection keeps that a range cannot

Status: **open**. The lane is Phase 894's
(`docs/phases/894-a-selection-its-anchor-and-its-focus.md`): 200 pages, **4,239
answers graded, 0 excluded, 632 disagree**. Two causes, and each is a thing a
selection has that nothing else in this family does.

## The two causes

1. **`Selection.extend()` is not there** — 461 answers. `typeof
   window.getSelection().extend` is `undefined` here and `function` in both
   references, and in a list of the interface's methods (`collapse`,
   `collapseToStart`, `collapseToEnd`, `extend`, `setBaseAndExtent`,
   `selectAllChildren`, `addRange`, `removeRange`, `removeAllRanges`,
   `getRangeAt`, `containsNode`, `deleteFromDocument`, `empty`) it is the one
   `undefined`. The two consequences are answers of their own: `extend(text, 2)`
   throws `TypeError` where both references move the focus to `text@2` and leave the
   anchor where it was, and `extend` with an offset past the end throws `TypeError`
   where both references throw `IndexSizeError`. That second one is the answer a
   page branches on: `TypeError` says the method is missing, `IndexSizeError` says
   the argument was wrong, and here the two cannot be told apart. DOM §5.6.6
   defines `extend` alongside `setBaseAndExtent`, and the two are the pair that
   moves one end without touching the other.
2. **A backwards selection loses its anchor** — 171 answers.
   `setBaseAndExtent(btwo@2, aone@1)` — base after extent — reads `anchor b@2,
   focus a@1` in both references and `anchor a@1, focus b@2` here. The range
   underneath is the same in all three (`start a@1`, `end b@2`), so `toString()`,
   `getRangeAt`, `containsNode` and `deleteFromDocument` all agree: the engine
   stores the selection as a range and derives `anchorNode`/`focusNode` from the
   range's order, which is right exactly when the selection was made forwards. DOM
   §5.6.1 makes the anchor and the focus the selection's own state — "the anchor
   is the start of the selection if it is a forward selection, and the end if it is
   backwards" — and a backwards selection is not an error: shift-click, `extend`
   and `setBaseAndExtent` all make one.

## What agrees

Everything else the lane asks: the empty state (`0 true None "" null`),
`window.getSelection() === document.getSelection()`, `selectAllChildren` and the
anchor and focus it leaves, `collapse` at an offset inside a text node,
`setBaseAndExtent` forwards, `selectAllChildren` of a text node, the ranges a
selection holds (`addRange` twice is one range, two ranges is `IndexSizeError`),
`getRangeAt(0)` aliasing (`s.getRangeAt(0) === s.getRangeAt(0)`), a selection
tracking the range it returned when the range is collapsed,
`removeAllRanges`/`removeRange`, `containsNode` with `partialContained` false,
`collapseToStart`/`collapseToEnd`, `type`'s progression `None → Caret → Range`,
`deleteFromDocument` inside a text node and of a whole host, the offsets left
behind, the three `IndexSizeError`s and one `TypeError`, `empty()`, and
`[object Selection]`.

## The three exclusions

The lane grades nothing about a selection's `toString()` across a block boundary
(jsdom concatenates, Blink writes `\n\n`), `direction` (jsdom has no such property,
so there is no answer to compare), and `containsNode(node, true)` (the two disagree
about a node the selection only partly covers). Each is recorded here rather than
graded, and the corpus keeps every other question inside a single text node so that
a question cannot drift into one of them.

## The rows

Two: `docs/tasks/894-a-selection-has-no-extend.md` and
`docs/tasks/894-a-backwards-selection-loses-its-anchor.md`. Nothing is fixed in the
phase that found them.
