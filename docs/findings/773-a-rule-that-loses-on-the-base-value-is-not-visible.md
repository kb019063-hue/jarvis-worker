# Finding 773 — a rule that loses on the base value is a rule nothing can see

**Severity:** no defect of its own. [Phase 773](../phases/773-the-selector-differential-asks-which-of-two-rules-wins.md)
added the pair question to the selector differential, and this records the three
things that decided its shape: which properties a pair may be written on, why the
losing rule gets a mark of its own instead of the base value the task proposed, and
which of the lane's two witnesses can see which kind of wrong answer. Every number
below is the generated corpus, run whole, against jsdom 31.0.0 (nwsapi) and Blink.

## 1. What a pair asks, in one paragraph

A pair is two selectors and one property, written into the page as two rules —
`<first> { <property>: 7px }` and `<second> { <property>: 3px }` — over a
`* { <property>: 0px }` base. Both selectors are built from one element of the
tree, so both are certain to select it, and the program reads back which elements
carry each mark. An element one rule reaches reads that rule's mark, whatever the
browser thinks of the other; an element both rules reach reads the one the browser
honoured, and that is the answer the column exists for. Nothing is recorded about
who should win: the winner is whatever two engines that ship agree about, and a
case where they disagree with each other is excluded, like every other field of
this lane.

## 2. Why the losing rule does not sit on the base value

The task that opened this lane proposed "a winner at `7px`, a loser at `0px`", with
the loser on the same value the `*` base rule gives every element. That reading is
one mark short. An element that reads `0px` might be an element the losing rule
applied to, or an element neither rule reached — the same value for two different
facts — so the column could report *which elements the winner styled* and could
not separate **"this engine applied a different set of rules"** from **"it applied
the same rules and picked the other winner"**. Those are different bugs in
different code, and the task asked the report to tell them apart. With the loser on
`3px` both are visible, and the classification the report prints (see the phase
write-up) becomes a comparison of the engine with its own `matches`, not an
inference from what is missing.

The second reason is the canary. A page whose stylesheet did not apply reads the
base value everywhere, and the lane refuses such a page rather than grading it. A
pair whose loser sits on the base would make "the sheet applied and the rules
compete" and "the sheet did not apply" differ only in the winner's marks, which is
precisely the thing under test; with two marks the check is independent of who
wins, and a real specificity bug in this engine is *graded* instead of refusing the
page. The canary rule pair is `.canary { text-indent: 3px }` and
`.canary.canary { text-indent: 7px }`, and what the canary line asserts is only
that the element read one of the two — never which one.

## 3. The candidate properties, measured over 400 cases

Eighteen properties were run as the three implementations would use them — every
one of them as the pair's property on one page per case, both marks written, every
element read — and each row is 1,200 measurements (400 cases × the first rule's
marks, the second rule's marks, and anything that read neither). The columns are
the cases where the two references disagreed with each other on that reading, and
the cases where this engine disagreed with Blink where jsdom agreed with it.

| property | measurements | references differ | engine differs | read as something else |
| --- | --- | --- | --- | --- |
| `outline-offset` | 1200 | 0 | 0 | 0 |
| `padding-left` | 1200 | 0 | 0 | 0 |
| `margin-right` | 1200 | 0 | 0 | 0 |
| `margin-bottom` | 1200 | 0 | 0 | 0 |
| `min-height` | 1200 | 0 | 0 | 0 |
| `max-height` | 1200 | 0 | 0 | 0 |
| `padding-inline-start` | 1200 | 0 | 0 | 0 |
| `padding-inline-end` | 1200 | 0 | 0 | 0 |
| `margin-inline-start` | 1200 | 0 | 0 | 0 |
| `margin-inline-end` | 1200 | 0 | 0 | 0 |
| `text-indent` | 1200 | 0 | 0 | 0 |
| `column-width` | 1200 | 0 | 0 | 0 |
| `translate` | 1200 | 0 | 0 | 0 |
| `z-index` | 1200 | 0 | 0 | 0 |
| `order` | 1200 | 0 | 0 | 0 |
| `flex-grow` | 1200 | 0 | 0 | 0 |
| `tab-size` | 1200 | 0 | 0 | 0 |
| `word-spacing` | 1200 | 0 | 0 | 0 |

**Nothing failed, and the table is worth less than finding 751's for exactly that
reason.** There, the table excluded nine candidates by measurement, one of them —
`text-underline-offset` — seen by nothing but the reference-free drift check, which
fired 383 times on it; here every candidate read both marks back exactly, in all
three implementations, on every element of every case. So this table *rules
candidates out* and does not choose between the ones left — the choice was made on
other grounds, and saying which ones: `margin-right`, `margin-bottom`,
`min-height` and `max-height` are the four plainest lengths not already spoken for
by `MARKER_POOL` (a pair property and a solo property must never be the same
property), and `text-indent` carries the canary pair because it is the same kind of
length and is not in either pool. Note also what is *not* in the list: the
properties finding 751 excluded stay excluded — `height` and `width` (jsdom
actualizes them to `auto`), `block-size` and `inline-size`, the four
`border-*-width`, `outline-width`, `scroll-margin-top`, `inset-block-start` and
`text-underline-offset` — because a winner question needs the *loser* to be visible,
and a property that does not read back as written cannot show a loser at all.

## 4. The corpus grew; it did not move

The pairs are drawn after the solo selectors, from facts recorded while the tree
was built (`tag`, `classes`, `attrs`, ancestor ids) and drawing nothing from the
generator's random stream. At seed 1, the 3,160 solo selector lists, the 400 id
orders and the 400 bodies are byte-identical to the corpus on `main`, which is the
corpus Phase 751 left and Phase 733 counted over. What changed is that each page
now also asks 1 to 3 pairs: 794 over 400 cases.

Of those 794, **686 are contested** — an element sits in both rules' selections —
and 188 have more than one element in the overlap. The honour went to the rule
written second on 450 of the contested pairs and to the rule written first on 236,
which is the shape of the generated material rather than an expectation: the first
rule wins where it is more specific (`#e11` before `.gamma`), and the second wins
where the specificity ties and order decides. 75 pairs had no element reading the
first rule's mark at all and 65 none reading the second's, so "a rule selected
nothing" is exercised too; no pair left both marks unread.

## 5. Two witnesses, and which kind of error each can see

The pair column is graded against the references, and it is *also* checked against
this engine's own `Element.matches`, with no reference involved: the marks must
land only on elements the engine's own matcher selects, and between them must cover
exactly what the two selectors select. That check sees an applied-set error and is
blind to a wrong winner, by construction — both marks land on elements both matchers
accept, so nothing about the engine contradicts itself.

The mutation control proves the blindness rather than asserting it. It exchanges the
two rules of one tie pair on the page the engine sees: the union of marked elements
does not move, every answer about the two selectors does not move, and only the
element both rules select moves from one mark to the other. Over 240 pages that
produces 137 pure winner differences, and:

* 137 of 137 reach the failure list, and are named by the field (`a` or `b`) they
  moved in;
* 137 of 137 are called a wrong winner rather than an applied-set difference;
* **0 of 137 are named by the reference-free check** — which is what a passing run
  now requires, because a run where that check *did* name them would mean the
  perturbation had moved more than the winner and the control had proved the wrong
  witness.

The converse is covered too: the same control renames a class on every page, which
is an applied-set difference seen by both witnesses, and every one of the 265
differences over those 240 pages lands in the failure list. Removing either half of
the harness makes the control fail — with the pair fields not graded, `MISSED 35`
and `CONTROL FAILED` at 60 cases; with the pair graded and its verdict never
computed, `0 called a wrong winner` and `CONTROL FAILED` the same way.

## 6. What is still open

Pairs are built from tag, class, attribute and ancestry, so `:nth-child()`,
`:is()` and `:has()` never appear in one; cascade layers, `!important` and inline
styles are outside the lane; and the six properties finding 751 excluded as value
questions are still value questions, not selector questions, and belong to the CSS
lane. None of them is recorded as a number here, because none of them was measured.
