# Phase 847 — a declaration list, parsed and serialised three ways

Phases 806 and 814 built the two CSS differentials this repository has: what a
declaration *computes to*, and what the `CSSStyleDeclaration` a script writes
with *does*. Neither asks the parser underneath both. A `style` attribute is a
string a page writes, an error-recovery procedure consumes, and a serialiser
writes back canonically — and every step of that has an answer two independent
implementations can be asked for.

This phase is that lane. One case is a page of elements carrying `style`
attributes drawn from a vocabulary of 88 declaration lists, and a program that
reads each one back five ways: the serialisation (`style.cssText`), the count
(`style.length`), the attribute the page wrote (`getAttribute('style')`), the
declaration's own value (`getPropertyValue`), and the computed value. The element
is not otherwise styled, so what the attribute did is the whole of the answer.

The corpus is `tools/computed/declarations.py`, the runner is
`tools/computed/diff_declarations.py`, and the grading is
`tools/computed/grading.py` — the same half Phases 806 and 814 share, now with
three callers.

[Finding 847](../findings/847-what-a-declaration-list-parses-to.md) records the
measurements, and the finding is a different shape from the first two lanes: this
is the part of CSSOM where the engine is **weakest**, not strongest.

## The probe

Before the pull request, 25 lists through all three implementations: jsdom 31.0.0
and Chromium 158.0.0 agreed on **49 of 50** answers, and the agreement is where
the lane's expectation comes from:

| list | both references | |
| :--- | :--- | :--- |
| `width: calc(10px + 2em)` | `width: calc(2em + 10px);` | `calc()` terms in canonical order |
| `background: url(a.png)` | `background: url("a.png");` | the URL quoted |
| `margin: 1px 2px 3px` | `margin: 1px 2px 3px;`, `length` 4 | a shorthand expands |
| `margin: 1px 2px 3px 4px 5px` | `''`, `length` 0 | five values is not a margin |
| `color: red; color: blue` | `color: blue;` | the last one wins |
| `color: red !important; color: blue` | `color: red !important;` | an important one does not lose to a later normal one |
| `color: red !important junk` | `''` | a malformed `!important` refuses the declaration |
| `--x: 7px` | `--x: 7px;` | a custom property survives |

## The first run

```
make diff-declarations
200 cases, 5937 graded answers, 188 excluded, 498 disagreements, 0 unanswered, 0 refusals
ledger    498 line(s); 498 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

Sixteen seconds. **498 of 5,937 is 8.4%**, against 1.6% in Phase 814's lane
(69 of 4,340) and 6.8% in Phase 806's (193 of 2,646 with a wider corpus). The
parser is where this engine is furthest from the two references, and the causes
say why: they are all in tokenisation and error recovery rather than in the
declaration block itself.

| cause | answers | one example | refs | engine |
| :--- | ---: | :--- | :--- | :--- |
| an escape in a property name or a value is not decoded | 124 | `\63 olor: red` | `color: red;` | `''` |
| a string is not serialised canonically | 129 | `content: "\22 x"` | `content: "\""x";` | `content: "\22 x";` |
| a vendor-prefixed property is stored | 91 | `-moz-appearance: 7px` | `''` | `-moz-appearance: 7px;` |
| a function left open at the end is refused | 44 | `color: rgb(1,2,3` | `color: rgb(1, 2, 3);` | `''` |
| a shorthand sets fewer longhands than the references | 46 | `text-decoration: underline dotted red` | `length` 4 | `length` 3 |
| `!important` loses to a later normal declaration | 26 | `color: red !important; color: blue` | `color: red !important;` | `color: blue;` |
| an empty custom property is dropped | 20 | `--x: ` | `--x: ;` | `''` |
| `calc()` terms keep the order they were written | 18 | `width: calc(10px + 2em)` | `calc(2em + 10px)` | `calc(10px + 2em)` |

Two of the eight are rows that already existed — the vendor-prefixed property
(Phase 814's cause 2, which reaches 91 answers here because a `style` attribute
goes through the same accept-the-prefix path) and the shorthand expansion counts
(Phases 806 and 814). Six are new, and each is a row of its own. Nothing here is
fixed by the phase that found it.

The `!important` one is the most surprising, because it is not a parsing defect
at all: `color: red !important; color: blue` — one declaration block, one
important declaration and one normal one after it — keeps `color: red
!important;` in both references and `color: blue;` here. That is CSS Cascade 4
§6.1 read at the wrong moment: importance is compared before specificity and
before order, and this engine's declaration block lets the later normal
declaration win.

## The 188 excluded questions

The references disagree more here than in either earlier lane, and mostly about
the shapes a serialiser decides:

| question | jsdom 31 | Chromium 158 |
| :--- | :--- | :--- |
| `length` after `background: …` (45) | `11` | `9` |
| computed `width` of the element (33) | `auto` | `784px` |
| computed `background`/`list-style`/`color` values (73) | one shorthand text | every longhand |
| computed `background-image: url("a b.png")` (30) | `url("https://example.test/selector-case.html")` | `url("a b.png")` |

The last one is the page's base URL: jsdom resolves a relative `url()` against
the document and Blink's `getComputedStyle` returns what was written. That is a
difference about the *document*, not about the parser, and the lane excludes it
rather than pick a side.

## The controls

Five judgements in `--self-test` about this lane's corpus — every question has a
line and every printed line is a question, both canaries are on every page, every
page can be perturbed and the element to move is on it once, an escaped property
name reads as the property it names, and a page whose three answers agree is
clean. The grading is Phase 806's eleven.

`--mutation` moved one element's declaration list on the page the engine alone
reads, and it needed **two** corrections that the two earlier lanes did not:

1. a question the two references disagree about is excluded and owes no report —
   the second lane learned this, and this one inherited it;
2. an answer may legitimately **stop** being reported inside the element the move
   touched, when the moved list is one the engine gets right and the written list
   was one it got wrong. The control first read that as a lost answer; it now
   fails only on a report that vanishes *outside* the element the move touched.
   Both earlier lanes were corrected with it, because the bug was in the shared
   shape rather than in this corpus.

```
make diff-declarations-mutation
mutation  199 case(s) perturbed; the engine's answer moved in 199, and 0 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

## What it is not

- No `@media`/`@supports` wrappers around a list: a `style` attribute holds a
  declaration list, not a sheet. Phase 806 asks a query's effect on a rule.
- No `CSSStyleSheet` (`insertRule`, `deleteRule`, `cssRules`): still unwritten.
- No base-URL resolution: an excluded question above, because the references
  disagree about the document rather than about the parse.
- Nothing about *when* a declaration is dropped for a reason a computed value
  would show; Phase 806's lane asks that from the other end.

## Where it runs

`make diff-declarations`, `make diff-declarations-write`,
`make diff-declarations-mutation`, `make declarations-selftest`. CI's
`computed-style-differential` job — now *CSS values, declarations and the
parser, against two implementations* — builds once and runs all three lanes'
controls, lanes and controls in that order.

The corpus is 200 cases at seed 1, and the ledger's header records the summary
the run that wrote it printed.
