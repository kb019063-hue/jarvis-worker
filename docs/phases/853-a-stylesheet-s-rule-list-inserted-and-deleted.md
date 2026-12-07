# Phase 853 — a stylesheet's rule list, inserted, deleted and read by three implementations

Phases 806, 814 and 847 ask one element's declaration block three ways: what it
computes to, what the `CSSStyleDeclaration` a script writes does, and what a
`style` attribute's text parses to. All three stop there. The other half of CSSOM
is the sheet — `document.styleSheets`, a sheet's `cssRules` (a live list of rule
objects, each with a `style` of its own), `insertRule` and `deleteRule` — which is
the object model a script rewrites while the cascade reads the same list.

This phase is that lane, and it is the fourth in the family. One case is a page
with one `<style>` element of one to three rules and a program that reads the
sheet and every rule object back, writes to the sheet once (`insertRule` at a
position, `deleteRule`, or an insert whose rule is read through its object), reads
what the write left, and then hands `insertRule` nine rules a sheet cannot take
and reads the error each threw. Nothing on the page is styled by the sheet: the
questions are about the object model, not about a computed value.

The corpus is `tools/computed/rules.py`; the runner is `tools/computed/diff_rules.py`;
the grading is `tools/computed/grading.py`, which now has four callers.

[Finding 853](../findings/853-what-a-stylesheet-s-rule-list-is.md) records what
the first run found, and the shape of it is unlike the other three lanes: **the
two references agree on every one of the 6,370 answers** — no exclusions at all —
and this engine still differs on 1,119 of them.

## The probe

Before the pull request, 18 questions about a `<style>` holding two rules, one
`insertRule` at index 1 and one `deleteRule(0)`, through all three
implementations: jsdom 31.0.0 and Chromium 158.0.0 agreed on **all 18**, down to

| question | both references |
| :--- | :--- |
| `cssRules[0].cssText` with `margin: 0` | `p { color: red; margin: 0px; }` |
| `cssRules[1].cssText` for `div { }` | `div { }` |
| `cssRules[0] === cssRules.item(0)` | `true` |
| `rule.parentStyleSheet === sheet` | `true` |
| `insertRule(text, 1)` | `1` |
| the list after `deleteRule(0)` | the rule that was at index 1 |

Two implementations agreeing on the object model that closely is what makes it an
expectation, and the first run confirmed it at scale: **0 of 6,370 excluded**.

## The first run

```
make diff-rules
200 cases, 6370 graded answers, 0 excluded, 1119 disagreements, 0 unanswered, 0 refusals
ledger    1119 line(s); 1119 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

Fourteen seconds. **1,119 of 6,370 is 17.6%** — the largest of the four lanes by a
wide margin (806: 6.8%, 814: 1.6%, 847: 8.4%), and it is not spread out: three
causes account for 800 of it.

| cause | answers | refs | engine |
| :--- | ---: | :--- | :--- |
| `CSSStyleSheet.media` is not there | 200 | `''` | `none` (undefined) |
| `insertRule` refuses a rule both references take | 400 | no error | `SyntaxError` |
| a misplaced `@import` throws the wrong error | 200 | `HierarchyRequestError` | `SyntaxError` |
| the list the refused rules would have joined | 200 | 4 rules | 2 |
| a group rule's `cssText` is laid out on one line | 66 | `@media print {\n  p { color: red; }\n}` | `@media print { p { color: red; } }` |
| an empty declaration block serialises with two spaces | 39 | `p { }` | `p {  }` |
| an attribute selector keeps the source's quotes | 14 | `[data-x="1"]` | `[data-x='1']` |

Six causes and the list length that follows from one of them, three of the six new in kind for this repository: a **missing property**
(`sheet.media`), a **refusal that should not happen** (`insertRule` throwing on a
rule both references take), and a **wrong error kind** (`SyntaxError` where CSSOM
says `HierarchyRequestError`). The other three are serialisation, and two of those
— the two spaces of an empty block and an attribute selector's quotes — are the
same serialiser Phases 814 and 847 measured from other directions.

Each is a row of its own, and nothing here is fixed by the phase that found it.

## What the two refusals are

`insertRule("p { color: red", sheet.cssRules.length)` — a block left open at the
end of the string — is accepted by both references: CSS Syntax 3 §5.4 ends the
block at EOF, so the rule is `p { color: red }`. And `insertRule("@media { p { color:
red } }")` is accepted too, because an empty media query list means *all* in CSS
Media Queries 4 §3. This engine throws a `SyntaxError` at both, so a script that
inserts a rule and catches a failure to fall back behaves differently here — and
the four rules it should have added are two, which is the 200 answers of the list
length.

The `@import` case is the opposite: all three throw, but `@import` after another
rule is not a syntax error at all — the rule parses and CSSOM §6.4.2 says the
insertion is refused with a `HierarchyRequestError` because an `@import` may only
precede the other rules. A page that branches on `e.name` sees a different
exception here.

## The controls

Five judgements in `--self-test` about this lane's corpus: every question has a
line and every printed line is a question, both canaries are on every page, every
page can be perturbed and the sheet to swap is on it once, the sheet a case says
it holds is the sheet on its page once, and a page whose three answers agree is
clean.

`--mutation` swaps the sheet on the page the engine alone reads for another of the
same shape — same rule count, same `@media` positions, another text — so that a
write's index and the rule a probe reads still mean what they meant:

```
make diff-rules-mutation
mutation  200 case(s) perturbed; the engine's answer moved in 186, and 14 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

Fourteen cases move nothing because their differences are in the sheet-level
answers — `sheet.media`, a bad rule's error, the list's length — which a swap of
the sheet's text does not touch. The control counts those rather than failing on
them, which is the rule the earlier three lanes learned: a silent move is a fact,
not a failure.

Two refinements this corpus needed, both about being able to run at all: every
index read is guarded (`none` rather than a `TypeError`, because a sheet may hold
no rule at an index) and every write is wrapped, so a throw is an answer
(`w:throw`) instead of a case that cannot be graded. A group rule's `cssText`
holds newlines, and an answer is one line, so both sides write them as `\n` — which
is what made the 66 answers of the group-rule layout legible instead of truncated.

## What it is not

- No `CSSStyleSheet` construction (`new CSSStyleSheet()`, `replaceSync`,
  `adoptedStyleSheets`): the sheet is the document's own `<style>`.
- No `@font-face`/`@keyframes`/`@supports` rule objects, and no `@page`: the corpus
  holds style rules and `@media` only, because those are what the two references
  both implement as separate objects.
- No cascade: whether the sheet *applies* is Phase 806's question from the other
  end. This lane asks only what the list says.
- No `<link>` sheets: there is no network in the sandbox and no relative URL that
  both references resolve alike.

## Where it runs

`make diff-rules`, `make diff-rules-write`, `make diff-rules-mutation`,
`make rules-selftest`. CI's `computed-style-differential` job — now *CSS values,
declarations, the parser and rule lists, against two implementations* — builds
once and runs all four lanes' controls, lanes and controls in that order.

The corpus is 200 cases at seed 1, and the ledger's header records the summary the
run that wrote it printed.
