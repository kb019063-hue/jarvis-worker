# `Selection.extend(node)` with no offset throws, a doctype is taken, and a node of no document is taken

What Phase 918 leaves of `extend()`, measured on 8 December 2026 by the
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
`Selection.prototype.modify` is not there either (`undefined`; a function
in Chromium).

**Still open:** the four lines, and `modify`.
