# Finding 969 — what a refusal agrees with

Status: **closed — nothing to fix**, and the fifth lane in a row to say so. The
lane is Phase 969's (`docs/phases/969-when-a-dom-call-throws.md`): 200 pages,
**4,426 answers graded, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals**,
over 34 question shapes about the strictness of a refusal.

jsdom 31.0.0 and Chromium 158.0.0 agree on every graded answer, and this engine
agrees with both.

## What agrees

Every refusal is graded as **three facts** — the name, whether it is a
`DOMException`, and the legacy code — and all three agree everywhere:

| refusal | name | code |
| :--- | :--- | ---: |
| `removeChild`, `insertBefore`, `replaceChild` with a node that is not a child | `NotFoundError` | 8 |
| a cycle, a node inside itself, a document inside an element | `HierarchyRequestError` | 3 |
| `setAttribute('a b')`, `setAttribute('')`, `createElement('<x>')`, `createElement('')`, `createAttribute('a b')` | `InvalidCharacterError` | 5 |
| `setAttributeNS(null, 'p:q', 'v')` | `NamespaceError` | 14 |
| `querySelectorAll`, `querySelector`, `matches`, `closest`, an `insertAdjacent*` position that is not one | `SyntaxError` | 12 |
| a second `attachShadow` | `NotSupportedError` | 9 |
| `importNode(document)` | `NotSupportedError` | 9 |
| `setAttributeNode` of another element's attribute, `removeNamedItem` of one that is not there | `InUseAttributeError` | 10 |
| `splitText(99)`, `splitText(-1)`, `Range.setStart(text, 99)` | `IndexSizeError` | 1 |
| `attachShadow()` with no argument, `attachShadow({mode: 'nope'})`, `dispatchEvent({})`, `addEventListener(t, 5)` | `TypeError` — **not** a `DOMException`, no code | — |

## What is silent where a neighbour throws

The half a lane about throws would miss, and it agrees too:

- `insertBefore(node, b)` where `b` **is** `node` is legal, and the count does not
  change — the spec moves the reference past the node rather than refusing.
- `insertBefore(node, null)` appends. `append('x', 1, null, undefined)` appends four
  nodes, with `null` and `undefined` becoming their string forms — `x1nullundefined`
  — rather than being skipped.
- `getElementsByTagName('')` and `getElementsByClassName('')` answer an empty
  collection rather than throwing; `removeAttribute('nope')` is a no-op.
- `document.cloneNode(true)` answers a document of nodeType 9.
- `new DOMException('m')` is named `Error` with code 0 — not a `SyntaxError`, and the
  default a page sees when it constructs one itself.
- `DOMException.NOT_FOUND_ERR` … `NAMESPACE_ERR` are 8, 3, 12, 1, 5, 9, 14, and
  `DOMException.prototype.constructor` is `DOMException`.

## The one exclusion

`setPointerCapture(99)` — a `TypeError` in jsdom, which has no pointer capture, and a
`NotFoundError` in Blink. jsdom is not refusing differently, it is missing the
method, so the lane excludes the shape and does not ask it.

## Five clean lanes, and a hypothesis retired

881 (walkers), 913 (the objects a tree hands out), 925 (a dispatch), 945 (a form)
and this. Twenty-two thousand answers.

The phrase ten findings used to point the next lane here — *the strictness of a
refusal* — turns out to describe the engine's strongest surface, not its weakest:
it refuses what the standard refuses, with the same name, the same `DOMException`
and the same code, and it stays silent where the standard is silent.

So the hypothesis is retired. The rows this project has opened came from **values**
(a computed length, a serialised declaration, a resolved percentage) and from
**methods that do not exist** (`Selection.extend`), not from refusal paths. The next
lane should aim at a value the engine computes, or at a method it does not have.

## Rows

None. Nothing here is fixed or opened.
