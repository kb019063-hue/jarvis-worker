# Finding 948 — extend threw a TypeError with no offset

**Severity:** three of a page's ordinary calls to `Selection.extend` were
wrong against both references. The offset is an optional argument in the
Selection API, so `extend(node)` — the call a page writes when it wants
the focus at the start of a node — threw `TypeError` on arity alone here
(Phase 918 registered `extend` with the length and the required arguments
of `setBaseAndExtent`, which takes four), and `extend.length` read 2
where jsdom 31 and Chromium 158 both read 1: a page that branches on the
arity of the method it is about to call took the wrong branch. A doctype
was **taken as a boundary point** — the focus moved onto
`document.doctype`, where both references throw `InvalidNodeTypeError`
(DOM: a doctype is not a boundary point) — so a page's validation that
catches `InvalidNodeTypeError` had nothing to catch here. Worst is the
third: a text node whose root is not the document (the text of a detached
`<div>`, a node of a `DocumentFragment`, a node of another document)
**moved the focus onto that dead node**, where both references leave the
selection exactly as it was — Selection API `extend()` step 1, the step
Phase 918's own write-up named as open.

**Found by:** the landing session's measurement of 8 December 2026 (row
95 of the table, four lines against Chromium 158 on `main` at `3b6e1d5`
with #918), which this phase re-measured against jsdom 31 as well: the
two references agree on every line and on the order of the checks.

**What changed:** `Selection.extend` (`src/js/DomTraversalBindings.cpp`)
is registered with length 1 and reads its offset as an optional argument
(defaulting to 0), and its checks run in the references' order — the
root check first, then the empty selection's `InvalidStateError`, then
the doctype's `InvalidNodeTypeError`, then `IndexSizeError` for an offset
past the end. The root check walks `script_parent`
(`include/litebird/js/DomBindings.hpp`): this engine keeps a document's
doctype out of its child list, so the raw `parent()` would read an
attached doctype as a node of no document and ignore it where the
references refuse it; `document.doctype.parentNode` is the document in
both references, and the `script_parent` walk is what says so.

The probes that pinned the order (both references identical on all of
it): `extend(detached, 1)` on an **empty** selection returns without
effect (`InvalidStateError` here before); `extend(doctype, 0)` on an
empty selection throws `InvalidStateError` (root check passes — a
doctype's root is its document); `extend(detached, 99)` returns without
effect where the offset check used to throw `IndexSizeError`; and
`extend(doctype, 99)` throws `InvalidNodeTypeError` where it used to
throw `IndexSizeError`.

**Not fixed here:** `Selection.prototype.modify` remains `undefined` (a
function in Chromium; jsdom has none, so the differential cannot grade
it). The same probes read that `collapse(document.doctype, 0)` throws
`InvalidNodeTypeError` in both references and returns here, and that
`setBaseAndExtent` with a doctype throws it in Chromium but not in jsdom
— the references disagree on that one, so only the `collapse` line is
gradeable; both are written here for whoever measures them next.

**Measured:** the selection differential is untouched —
`diff_selection` 0 disagreements of 4,239 graded answers, the ledger
exact — because the corpus never names an offset-less `extend`, a
doctype, or a detached node. The four lines are pinned by
`tests/suites/948-an-optional-offset-a-doctype-and-a-node-of-no-document.cpp`,
and `tests/suites/918-a-selection-extends-without-moving-its-anchor.cpp`
follows the two answers its expectations changed (length 1; a missing
offset on an empty selection is the empty selection's
`InvalidStateError`).
