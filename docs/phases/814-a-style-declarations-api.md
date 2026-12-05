# Phase 814 — the declaration API, written and read back three ways

Phase 806's differential asks what a declaration *in a page* computes to. It does
not ask the other object CSSOM puts in front of a script: `element.style`, a
`CSSStyleDeclaration` with `setProperty` and its `priority` argument,
`removeProperty`, `cssText` in both directions, `length`, `item()`, the camelCase
accessors — an ordered map that a script builds and reads back, and whose answers
are the engine's own serialisation rather than a page's.

This phase is that lane. One case is a page of elements and a script of
*operations* on their styles; the same page and the same script go to Litebird,
to jsdom's cssstyle and to Blink, and an answer is graded only where the two
references agree. The corpus is `tools/computed/style_api.py` (212 operations in
14 kinds), the runner is `tools/computed/diff_style_api.py`, and the grading,
ledger and report are `tools/computed/grading.py` — the half Phase 806 and this
phase share, moved out of `diff_computed.py` so that what "the two references
agree" means is written down once.

An operation is self-contained: its own element, its own writes, its own
questions. A case is four to seven independent operations, not a sequence whose
meaning is in the order. What an ordered sequence does is a real question and it
is asked inside a single operation, where the order is visible in one place —
`cssText` after a shorthand and a removal, `item()` after an insertion.

[Finding 814](../findings/814-what-a-style-declaration-does.md) records the
measurements: what the two references agree about (very nearly everything), what
they do not (six shapes), and the six causes behind the 69 answers this engine
gives that both of them refuse.

## The agreement, which is the surprising part

A probe run before this pull request was opened, over nineteen questions of the
API, found jsdom 31.0.0 and Chromium 158.0.0 answering **the same string every
time** — including

- `cssText` after a shorthand was written: `margin-left: 2px; color: red
  !important; margin-top: 7px !important; margin-right: 2px; margin-bottom:
  1px;`, which is the author order of the longhands the shorthand expanded into,
  with the two `!important` declarations moved up, in the order the writes
  happened;
- `setProperty('margin-top', '7px', 'IMPORTANT')` reading back `important` from
  `getPropertyPriority`;
- `removeProperty` returning the value it removed, and the attribute
  `style="…"` being written as the same text `cssText` gives.

Two independent implementations agreeing on that text is what makes the lane
possible: the text is the expectation, and nothing has to be recorded.

## The first run

```
make diff-style-api
200 cases, 4340 graded answers, 73 excluded, 69 disagreements, 0 unanswered, 0 refusals
ledger    69 line(s); 69 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

Seventeen seconds. The 69 disagreements are six causes, each a task row of its
own; nothing here is fixed by the phase that found it.

| cause | answers | one example | refs | engine |
| :--- | ---: | :--- | :--- | :--- |
| a `<width>` that is not one is stored | 29 | `setProperty('width', 'content')` | *(refused)*: `''`, length 0 | `'content'`, `width: content;` |
| an unknown vendor property is stored | 18 | `setProperty('-moz-appearance', '7px')` | *(refused)* | `'7px'`, length 1 |
| an invalid `flex` value is accepted | 8 | `setProperty('flex', 'display')` | *(refused)* | `flex: 1 1 display;` |
| the `font` shorthand sets 6 longhands, not 19 | 7 | `setProperty('font', 'italic 12px serif')` | length 19 | length 6 |
| a shorthand's value is accepted for its longhand | 4 | `setProperty('text-decoration-line', 'underline dotted red')` | *(refused)* | `'underline dotted red'` |
| the `text-decoration` shorthand sets 3 longhands, not 4 | 3 | `setProperty('text-decoration', '…red')` | length 4 | length 3 |

Three of the six are one shape — *this engine stores a declaration the two
references refuse* — reached through a value no property takes, a property no
implementation knows, and a value the grammar of one property does not take. The
two expansion causes are the mirror: a shorthand that sets fewer longhands than
the references do. Finding 814 has the specification citations and what each
cause says about the parser underneath.

## The 73 excluded questions

The lane does not grade where the references disagree, and here they disagree
about more than in Phase 806 — 73 questions, mostly four shapes:

| question | jsdom 31 | Chromium 158 | why |
| :--- | :--- | :--- | :--- |
| computed `width` of a `div` | `auto` | `784px` | jsdom leaves the keyword, Blink writes the used width |
| computed `margin-top: auto` | `auto` | `0px` | the same, on a margin |
| `length` after `text-align: justify` | `2` (`text-align-all` and `text-align`) | `1` | jsdom knows `text-align-all`, Blink folds it into `text-align` |
| `length` after `background: red no-repeat` | `11` | `9` | the two expand the shorthand into different longhand sets |
| `cssText` of `color: red !important; margin-top: 7px` | important first | source order | jsdom moves an `!important` declaration to the front, Blink keeps the order written |

The last one is why the corpus writes `cssText` with a single declaration as
often as with a list: a list is worth asking only where the two agree about the
order it comes back in, and here they do not.

## The controls

Five judgements in `--self-test`, on this lane's own corpus — every question has
a line that prints it and every printed line is a question; both canaries are on
every page; every page can be perturbed and the text to move is on it once; a
page whose three answers agree is clean; a canary read wrong refuses the page.
The grading itself is Phase 806's, and its eleven controls cover it.

`--mutation` is the end-to-end half, and it is the one that found a bug in the
control itself: one operation in the script the engine runs writes a different
value of the same property, the references run the script as written, and every
answer whose engine value moved must be reported — **except** a question the two
references disagree about, which the lane excludes and therefore owes no report
on. The computed-style lane's control had the same omission, and now both skip
excluded questions; on the committed corpus it never fired there, which is what a
control is for.

```
make diff-style-api-mutation
mutation  200 case(s) perturbed; the engine's answer moved in 160, and 40 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

## What it is not

- No pseudo-elements, and no `CSSStyleSheet` object (`insertRule`, `deleteRule`,
  `cssRules`): a sheet is not a declaration.
- No getters that need a layout: a computed `width` or `margin-top` is excluded
  by the references' own disagreement (above).
- No `CSS.supports`, no `document.styleSheets`, no `matchMedia`: three oracles
  not yet written.
- Nothing about *order across operations*: each operation is its own element, so
  a case cannot say what a sequence of writes on one element does. That is a
  lane of its own, and a shorter one.

## Where it runs

`make diff-style-api` (the lane, against the ledger), `make diff-style-api-write`,
`make diff-style-api-mutation`, `make style-api-selftest`. CI's
`computed-style-differential` job — now *Computed values and the declaration API,
against two implementations* — builds once and runs Phase 806's four targets and
this phase's three in that order. Seventeen seconds for the lane, seven for the
control.

The corpus is 200 cases at seed 1; the ledger's header records the summary the
run that wrote it printed.
