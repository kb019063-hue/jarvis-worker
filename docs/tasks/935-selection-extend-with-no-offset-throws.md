# `Selection.extend(node)` with no offset throws, a doctype is taken, and a node of no document is taken

What Phase 918 left of `extend()`, measured on 8 December 2026 by the
landing session against Chromium 158, on `main` at `3b6e1d5` with #918 (28
questions; 3 as Chromium has them before it, where `extend` was no
function, and 23 with it; none lost). `a` and `b` are the texts of two
paragraphs, `s` the selection, each line after `s.collapse(a, 3)`.

| the call | here | Chromium |
| :--- | :--- | :--- |
| `s.extend(b)` | throws `TypeError` | the focus is `b`, 0 (the offset is optional and 0) |
| `s.extend.length` | 2 | 1 |
| `s.extend(document.doctype, 0)` | the focus is the doctype, 0 | throws `InvalidNodeTypeError` |
| `s.extend(t, 1)`, `t` the text of a `<div>` that is in no document | the focus is `t`, 1 | nothing: the selection is as it was |

The last is the step the phase's own write-up names as open (Selection API,
`extend()`, step 1: a node whose root is not the document is ignored).

Phase 948 took all four lines: the offset became an optional argument that
defaults to 0 (so the length is 1), a doctype throws
`InvalidNodeTypeError` before the offset is read, and a node whose root is
not the document is ignored first, before the empty selection's own error
— all three answers re-measured against jsdom 31 and Chromium 158, where
the two references and this engine now agree on every line, in the order
above ([phase](../phases/948-extend-takes-an-optional-offset-and-ignores-a-node-without-a-document.md),
[finding](../findings/948-extend-threw-a-typeerror-with-no-offset.md)).

Phase 1064 took the last line: `Selection.prototype.modify` now exists
and moves and extends the way Chromium 158 does — ten granularities
measured over four probe pages (502 questions; jsdom has no `modify`,
so Chromium is the only oracle), never-throws validation, the
two-ended move/extend split, and the element presentations, all pinned
where engine and Chromium read the same
([phase](../phases/1064-a-selection-modify-moves-the-way-chromium-moves.md),
[finding](../findings/1064-a-selection-modify-moves-the-way-chromium-moves.md)).

The landing session's return of 11 December (32 of 86 lines lost on a
feature-detecting editor's page) was mended in the same phase: `left`
and `right` are visual directions (right is forward in a left-to-right
paragraph and backward in a right-to-left one) and `paragraphboundary`
stops at the paragraph's own end or start — that page reads LOST 0
now.

**Done in Phase 1081** ([phase](../phases/1081-selection-modify-moves-over-rtl-runs-and-bidi-lines.md),
[finding](../findings/1081-bidi-lines-had-no-source-pieces-and-left-right-mirrored-every-granularity.md)):
the two gap families Phase 1064 left open on the wider `smod` page are
closed — `left` and `right` now mirror by the focus paragraph's
direction on `character`, `word` and `lineboundary` only and resolve to
`forward`/`backward` on the other six granularities (matching Blink's
`selection_modifier.cc`), and `LineBox::sources` records each
bidi-rewritten piece's logical source slice so `word`, `sentence`,
`sentenceboundary`, `line`, `lineboundary`, `paragraph` and
`paragraphboundary` move and clamp over Hebrew and mixed-direction runs
the way Chromium 158 does (535/535 probe rows, 0 differences).

**Still open:** nothing from this row.
