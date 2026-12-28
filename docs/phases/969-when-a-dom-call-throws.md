# Phase 969 — when a DOM call throws, and with what, by three implementations

Every one of the ten lanes before this one ended by saying where the defects had
been found, and the same phrase came back each time: **the strictness of a
refusal**. Phase 853 found `insertRule` accepting a rule it should refuse; Phase
859 found an `Attr` crossing a boundary it should not; Phase 894 found `extend`
refusing with the wrong error for the wrong reason. This is the lane that asks that
phrase directly.

## Three facts, not one

A refusal is three facts, and a page can branch on each of them:

- the **name** of the `DOMException` — `NotFoundError`, `HierarchyRequestError`,
  `SyntaxError`, `InvalidCharacterError`, `NamespaceError`, `NotSupportedError`,
  `InUseAttributeError`, `IndexSizeError`;
- whether it **is** a `DOMException` at all — a `TypeError` is not, and a page with
  `catch (e) { if (e instanceof DOMException) … }` behaves differently depending on
  which one an implementation chose;
- its legacy **code** — 8, 3, 12, 5, 14, 9, 10, 1 — which is what a page written
  before `name` existed reads.

The corpus asks all three of every refusal. It also asks the calls that are
**silent** where a neighbour throws — `insertBefore(node, null)`, `append(null)`,
`getElementsByTagName('')`, `removeAttribute('nope')` — because an implementation
that refuses too much is as wrong as one that refuses too little, and only asking
the throws cannot tell the two apart.

## What is asked

34 question shapes, ten to fourteen per case: a node that is not there
(`removeChild`, `insertBefore`, `replaceChild`), a tree that cannot hold what it is
given (a cycle, a node inside itself, a document inside an element), a name that is
not one (`setAttribute('a b')`, `createElement('<x>')`, `createAttribute('')`,
`setAttributeNS(null, 'p:q')`), a selector that does not parse (`querySelectorAll`,
`matches`, `closest`, `insertAdjacentHTML`'s position), a shadow root attached twice
or with a mode that is not `open` or `closed`, an attribute node moved to another
element, `removeNamedItem` of an attribute that is not there, `splitText` past the
end and at a negative index, `cloneNode` of the document and `importNode` of it, and
`DOMException` itself — its constructor, `name`, `code`, `message`, `instanceof`
and the legacy constants.

Every question builds the nodes it needs, so nothing is shared; every question is
wrapped, so a throw is an answer.

[Finding 969](../findings/969-what-a-refusal-agrees-with.md) records the result:
**4,426 answers graded, 0 excluded, 0 disagreements** — the fifth lane in a row with
nothing to fix.

## The probe

32 questions on one page. jsdom 31.0.0 and Chromium 158.0.0 agreed on 31, and the
answer is three facts every time:

| call | both references |
| :--- | :--- |
| `removeChild(not a child)` | `NotFoundError`, a `DOMException`, code 8 |
| `a.appendChild(a)` | `HierarchyRequestError`, code 3 |
| `b.appendChild(a)` where `b` is `a`'s child | `HierarchyRequestError`, code 3 |
| `insertBefore(b, b)` on a child that is already there | **ok** — and the count is unchanged |
| `setAttribute('a b', 'v')` | `InvalidCharacterError`, code 5 |
| `setAttributeNS(null, 'p:q', 'v')` | `NamespaceError`, code 14 |
| `querySelectorAll('!!')` | `SyntaxError`, code 12 |
| `attachShadow({mode: 'open'})` twice | `NotSupportedError`, code 9 |
| `attachShadow()` with no argument | `TypeError`, **not** a `DOMException`, no code |
| `setAttributeNode` of another element's attr | `InUseAttributeError`, code 10 |
| `text.splitText(99)` | `IndexSizeError`, code 1 |
| `document.cloneNode(true)` | **ok**, nodeType 9 |
| `document.importNode(document, true)` | `NotSupportedError`, code 9 |
| `new DOMException('m')` | name `Error`, code 0 |

That last row is the one worth keeping: a `DOMException` constructed without a name
is named `Error`, which is neither a `SyntaxError` nor a `TypeError` and is the
default a page sees when it constructs one itself.

The single disagreement is a shape the lane **excludes** and the corpus does not
ask: `setPointerCapture(99)` is a `TypeError` in jsdom, which has no pointer
capture, and a `NotFoundError` in Blink. The exclusion is the honest one — jsdom is
not refusing, it is missing the method.

## The run

```
make diff-refusals
200 cases, 4426 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals
ledger    0 line(s); 0 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

`make diff-refusals-mutation` rewrites the one string a question hands to a parser
or an attribute setter — `var SPACE = 'a b'` becomes `var SPACE = 'ab'` — on the
page the engine alone reads: 200 perturbed, the answer moved in 152, and the
control passes with the 48 silent ones counted. A case where neither `setAttribute`
nor `createElement` nor `createAttribute` was sampled moves nothing, which is the
fact.

## Five lanes in a row with nothing to fix

881, 913, 925, 945 and this. Twenty-two thousand answers, and the phrase that ten
findings pointed at — the strictness of a refusal — is the engine's strongest
surface rather than its weakest: it refuses what the standard refuses, with the
same name, the same `DOMException` and the same code, and it stays silent where the
standard is silent.

That is worth saying plainly because it retires a hypothesis. The rows this project
has opened came from **values** — a computed length, a serialised declaration, a
resolved percentage — and from **methods that do not exist**, not from the refusal
paths. The next lane should aim at a value the engine computes or a method it does
not have; a sixth object model, or a second refusals lane, is a floor rather than a
search.

## What it is not

- No `TypeError`s raised by the language layer itself (`element.foo()` on an
  `undefined` property), which the JS corpus covers and this lane's `safe()` would
  flatten.
- No `InvalidStateError`/`AbortError` from the parts of the platform that need a
  network or a user (`XMLHttpRequest` in flight, `MediaRecorder`), and no
  `QuotaExceededError` (storage is a different corpus).
- No pointer capture (excluded above), no `Element.requestFullscreen`, no
  `HTMLDialogElement.showModal` twice — each needs a platform the references do not
  both have.
- No `message` text as an expectation: a browser owns its wording, and the lanes
  here grade `name`, `instanceof` and `code` instead.

## Where it runs

`make diff-refusals`, `make diff-refusals-write`, `make diff-refusals-mutation`,
`make refusals-selftest`. CI's job — *CSS and DOM object models, against two
implementations* — runs all twelve lanes: 2,400 pages, about three minutes.
