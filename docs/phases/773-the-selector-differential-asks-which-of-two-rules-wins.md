# Phase 773 — the selector differential asks which of two rules wins

[Phase 751](751-the-selector-differential-asks-its-engines-second-matcher.md) taught
the selector differential to ask the engine's *second* selector implementation —
the one in the style resolver — which elements it marks with a selector. It did
that by giving every selector a property of its own, so that no two rules compete
for an element and each selector's answer stays separately readable. That design
buys the column its precision and costs it the thing a cascade is actually for:
the differential can say *which elements a rule reached*, and it cannot say *which
of two rules that both reached an element was honoured there*. Specificity and
declaration order — the two ideas the cascade exists to implement — were outside
every question the lane asked.

[This task](../tasks/751-ask-the-cascade-which-selector-wins.md), opened by Phase
751, counted the material before asking for it: over the first 60 cases, 22 pairs
of selectors hit the same element, in 12 of the 60 cases, including pairs whose
winner is the whole point of specificity. The corpus already held the collisions.
Nothing asked who won them.

## The shape: two rules, one property, two marks

A case now also carries one to three *pairs*. Each pair is two selectors built
from one element of the tree — that element's tag, one of its classes, one of its
attribute values, an ancestor's class — so both of them are certain to select it,
and whether they are contested there is a fact of the page rather than a hope.
**The pair's property is written into the stylesheet twice: the first rule at
`7px` and the second at `3px`,** over the same zero-everything-first base the rest
of the lane uses. Every engine is then asked which id-carrying elements read each
of the two marks. Where both rules reach an element, the mark it reads is the
rule the browser honoured there; that split *is* specificity and order, and it is
read back through `getComputedStyle` with no API that has to be right for the
question to be asked.

The marks are two lengths and neither of them is the base value, which is a
correction to the shape this task was opened with ("a winner at `7px`, a loser at
`0px`"). With the loser on the base value, "the rule that lost applied here" and
"no rule applied here" are the same reading, and the task asks the report to tell
a *did it apply* difference from a *which rule won* difference — two different
bugs, in two different places in the code. Two marks make both visible; finding
773 records what was measured before they were used.

A pair is graded field by field like anything else: `a` against the references,
`b` against the references, and the same "two cascades or none" policy the `styled`
column is graded under, so a pair is graded only where both references' own
instrument read. What is new is that a failing pair is *classified*: the harness
compares what the cascade did with what **this engine's own `Element.matches`**
says the two rules should have reached, and says which of the two it thinks is
wrong —

```
a difference in what applied: this engine's own matcher selects e3, e9 and its
cascade marked e3; selected but unmarked: e9
a difference in which rule won: both rules applied to the elements this engine's
own matcher selects, and the other rule was honoured on e3
```

— which is answerable with no reference in sight, and is the same comparison the
`styled` column's drift check already makes for a single selector.

## What it costs, and what it did not move

`MARKER_POOL` keeps its meaning: one property per *solo* selector, unchanged. The
pair properties are a second, disjoint pool, so a pair rule and a solo rule can
never touch one property. The case grows by its pairs: 400 cases now ask 3,160
solo selectors, 1,588 pair members and 794 pairs — 18,992 answers' worth of
answers — where Phase 751 asked 3,160 selectors.

The corpus did not move, which was checked rather than assumed, because a
generator that consumes randomness in a new order silently renumbers every case.
The pairs are drawn **after** the solo selectors, from facts recorded while the
tree was built and drawing nothing from the generator's stream: at seed 1 the
3,160 selector lists, the 400 id orders and the 400 bodies are byte-identical to
the ones on `main` — the corpus Phase 751 left, which is the one Phase 733 counted
over. What the ledger records is therefore comparable with
what it recorded before, and the growth is 0 → 794 pairs, not "a new corpus".

## How it was verified

`python3 tools/selectors/diff_selectors.py` (400 cases, seed 1, exit 0):

```
Selector differential — 400 cases, 3160 selectors and 794 pairs asked, against jsdom 31.0.0 (nwsapi) and Blink
  5542 questions (3160 selectors, 1588 pair members, 794 pairs), 18992 answers: 5542 agree, 0 disagree;
  0 cases refused; not graded: 0 because the references differ among themselves, 0 because the generator
  wrote something nobody can parse
  pairs: 794 asked, 686 of them with an element both rules selected; 0 disagree about which rule won
  cascade drift (this engine's two matchers, one page): 0 selector(s), 0 of them on a selector the
  references could not grade
```

and `--self-test`, which gates the run, is **18/18 controls pass** — fourteen from
Phase 751 and four for the pair column: an agreed pair is graded (and knows it was
contested), a wrong winner is named as a *winner* and as a field of the pair, a
pair whose rules reached the wrong elements is told apart from one whose winner
moved, and a pair the references disagree about is excluded while this engine's own
two matchers are still answerable for it.

**It was made to fail before it was believed, in both of its halves.** The
perturbed-page control (`--mutation --no-self-test`, 240 cases, exit 0) now renames
one class on every page *and* exchanges the two rules of one tie pair — the
reordering is the perturbation no hand-written case can fake, because each rule
keeps its own mark: every element only one rule selects still reads its own rule's
mark, the union of marked elements does not move, and only the element both rules
select moves from one mark to the other.

```
  265 answer(s) where the two references agree and the engine does not:
      265 of them are in the harness's failure list
  137 pair(s) only the pair column can see, of 137 page(s) whose pair was reordered:
      137 reported, and named as `a`/`b` in 137
  137 of those with the union of marked elements unchanged — a difference in which rule won:
      137 called a wrong winner, 0 mislaid as an applied-set difference
      the reference-free drift check named 0 of them, and must name none: both rules still reach
      elements this engine's own matcher selects, so only a reference can say the wrong one was honoured
```

Two witnesses, and they are not copies of each other: over the same 240 pages the
reference-free check is blind to all 137 of the pure winner differences, and that
is now *required* of a passing run rather than commented on. Both blindings were
run: with the pair fields not graded at all, the control reports
`MISSED 35 … CONTROL FAILED` (60 cases, exit 1); with the pair graded but the
verdict never computed, it reports `0 called a wrong winner` and fails the same
way. A control that needs one of two witnesses has one.

## What is still open

The pairs are built from what the tree can be asked about — tag, class, attribute,
ancestry — so their specificity is exercised through `#id`, `.class`, `[attr]`,
tag compounds and `:not()`, and not through `:nth-child()`, `:is()` or `:has()`.
Cascade *layers*, `!important` and inline styles are outside the lane entirely:
the pairs ask about specificity and order, which is the part every engine agrees
on the grammar of. A pair is still not asked whether the *value* it computes is
right — the value questions finding 751 measured (`outline-width` on 64 selectors,
`inset-block-start` on 22, `scroll-margin` behind the parser's "no renderer support
yet" TODO) belong to the CSS lane.

The ledger is unchanged in kind and empty in fact: no pair, and no selector, gave
an answer the two references do not.
