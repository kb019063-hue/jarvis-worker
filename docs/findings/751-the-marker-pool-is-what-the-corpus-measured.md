# Finding 751 — the marker pool is what the corpus measured, and the drift check is what read it

**Severity:** no defect of its own. [Phase 751](../phases/751-the-selector-differential-asks-its-engines-second-matcher.md)
added a fourth answer to the selector differential — which elements the *cascade*
marks with a selector — and the column is only as good as the property it is read
through. This is the measurement that chose those properties, the four that failed
it, and the one check that found all of that without a reference in sight. It is
written down because the alternative is a reader of `MARKER_POOL` seeing thirteen
ordinary length properties and concluding that any thirteen would do. None of it
was assumed: every number below is the generated corpus, run whole, against
jsdom 31.0.0 (nwsapi) and Blink.

## 1. What the column is, in one paragraph

Each selector of a case gets a rule of its own — `<selector> { <property>: 7px }`
— drawn one-per-selector from `MARKER_POOL`, over a `* { <every pooled property>:
0px }` base. Every engine then answers, for that selector, which id-carrying
elements read `7px` for that property. The question is *did the cascade select
these elements*, never *what did it compute*, and the one-property-per-selector and
zero-everything-first base exist so that no rule competes with another and no mark
arrives by inheritance. A `CANARY=` line, printed once per page from two rules that
must read `7px` and must-not, says whether the page's stylesheet was seen at all;
where it was not, the column is refused for that implementation instead of graded.

## 2. The candidate pool, measured over 400 cases

Thirteen properties were tried and are not in the pool. The arrangement is the
one the column uses: property *i* is the marker for selector *i* of each case, so
a row is a property *in a slot*, and the numbers are over 400 cases at seed 1.
That matters — see the last bullet — because what a property does depends on which
selector carries it as well as on the property. The table is the run: the number
of cases whose selector list was long enough to reach that pool slot (`asked`),
how many of those each engine answered non-empty, how often the two references
disagreed with *each other* on that column, how often this engine disagreed with
both references where they agreed, and how often the reference-free drift check
fired on it.

| property | asked | engine / blink / jsdom marked | references differ | engine differs | drift |
| --- | --- | --- | --- | --- | --- |
| `outline-width` | 400 | 400 / 400 / 400 | 0 | **64** | 64 |
| `border-top-width` | 400 | 400 / 400 / 400 | 0 | 0 | 62 |
| `border-right-width` | 400 | 400 / 400 / 400 | 0 | 0 | 63 |
| `border-bottom-width` | 400 | 400 / 400 / 400 | 0 | 0 | 75 |
| `border-left-width` | 400 | 400 / 400 / 400 | 0 | 0 | 60 |
| `text-underline-offset` | 400 | 400 / 400 / 400 | 0 | 0 | **383** |
| `text-decoration-thickness` | 334 | 334 / 334 / 334 | 0 | 0 | 0 |
| `scroll-margin-top` | 230 | 230 / 230 / 230 | 0 | **40** | 40 |
| `inset-block-start` | 126 | 126 / 126 / 126 | 0 | **22** | 22 |
| `block-size` | 56 | 56 / 56 / 56 | 0 | 0 | 0 |
| `inline-size` | 11 | 11 / 11 / 11 | 0 | 1 | 0 |
| `width` | 3 | 3 / 3 / 3 | 0 | 0 | 0 |
| `height` | 0 | 0 / 0 / 0 | 0 | 0 | 0 |

Three readings, and they are different kinds of reading:

* **A mark that most elements never carry is not a test.** `height` marked nothing
  anywhere; `width`, three times in 400 pages; `block-size`, 56. These are the
  properties whose computed value a browser actualizes against layout — and
  jsdom, having no layout, answers `auto`. A column that reads "nothing marked"
  for 400 cases is a column with no answer in it: an oracle of silence. This is
  `block-size`, `inline-size`, `width` and `height` went out of the *shipped*
  pool for what they did to the differential: with them in it, the run reported
  `1 … not graded because the references differ among themselves on the styled
  field (jsdom=-; chromium=e1,e10)` — one selector of 3,160 excluded because a
  *size* read differently in the two references, which is a disagreement about the
  instrument and not about any selector. Appending those four to the end of the
  pool instead of interleaving them gives 0 exclusions on the same 400 cases, and
  that is the part worth remembering: an unusable marker does not fail the column
  the same way twice, so the count to act on is the column's, not the property's.
* **A mark that spreads is worse than a mark that vanishes**, because it looks
  like an answer. `text-underline-offset` fired the drift check in 383 of 400
  cases: the cascade marked elements its own selector does not match. It did so
  *identically in Blink* — same ids, same order — so this is not Litebird
  misbehaving, it is what `getComputedStyle` reports for a text-decoration
  property on an element whose ancestor is decorated (the engine's own
  [`../../src/css/StyleResolver.cpp`](../../src/css/StyleResolver.cpp) copies
  `text_underline_offset` from the inherit parent it keeps for the purpose, at
  line 4175 as this is written; CSS Text Decoration propagates the decoration
  properties to in-flow descendants for painting). Any
  property that can arrive from a parent, or be adjusted by the parent's
  decoration, is unusable here no matter how well all three engines agree on it.
  The `* { …: 0px }` base is what makes the rest of the pool safe, and it is not
  enough for these. It is also why the canary was moved off `text-underline-offset`
  and onto `translate` before this was merged: an instrument that has to prove its
  own sheet applied must not be readable for a reason that has nothing to do with
  the rule it is checking.
* **A mark that reads differently here than in both references is a finding, and
  the lane chose not to keep it.** `outline-width` (64 selectors),
  `scroll-margin-top` (40) and `inset-block-start` (22): the two references agree
  with each other on every one of them, and this engine does not. For
  `scroll-margin-top` the reason is in the source and is not a matcher bug —
  [`../../src/css/StyleResolver.cpp`](../../src/css/StyleResolver.cpp), in the
  declaration parser at line 2483 as this is written, says: *"scroll-margin /
  scroll-padding have no renderer support yet"*, and the declaration is consumed
  without being stored.
  For `inset-block-start` and `outline-width` the mechanism was **not**
  established, and is not claimed: the counts are the claim. What is certain
  either way is that in each of those cases the engine's two matchers disagreed
  with each other as well — the drift column equals the engine-differs column for
  all three rows — which is the localisation the column is for: not "Litebird
  differs from browsers" but "Litebird's cascade denies what Litebird's
  `Element.matches` grants".

## 3. What the shipped pool is, and what that buys

Thirteen properties: `outline-offset`, the four paddings, `margin-left`,
`margin-top`, `min-width`, `max-width`, `tab-size`, `column-gap`,
`letter-spacing`, `word-spacing`. Nothing inherited, nothing the resolver
actualizes against layout or zeroes for lack of a style to border, all of them
`<length>`-typed so the `7px` that was written is the `7px` that reads back.
On that pool the whole lane reads:

```
  3160 selectors, 12640 answers graded: 3160 agree, 0 disagree; 0 cases refused;
  not graded: 0 because the references differ among themselves, 0 because the
  generator wrote something nobody can parse
  cascade drift (this engine's two matchers, one page): 0 selector(s), 0 of them
  on a selector the rules above could not grade
```

and both references' canaries read `pos-ok,neg-ok` in all 400 pages, which is the
fact that makes the zero above worth anything: the instrument worked, everywhere,
for every engine, on the first run. So the exclusion rule the lane was built to
avoid — *"the references disagree"* is a fact about the references — is what kept
three real disagreements out of the ledger, and that is the right outcome for
*this* oracle and the wrong one to leave unrecorded. The value questions are in
[the task this opens](../tasks/751-ask-the-cascade-which-selector-wins.md);
they are not selector findings and this lane will not carry them.

## 4. The one judgement in the design, named

Drift is reported in two halves: everything the differential also failed is called
context, and only drift on a selector the references could not grade is a failure
of its own. That is a choice, not a measurement, so it is a control
(`drift already named by the differential is not counted twice, and the rest is`)
rather than a comment, and its reason is this: a line that repeats a failure above
it trains the reader to skip the line, and a line nobody skips cannot be
tolerated. The cost is real and it is stated — drift that *is* also a differential
failure no longer fails the run by itself, so if the per-field grading were ever
broken the drift line would go quiet too. That is why `--mutation` requires both
witnesses on the cascade-only perturbation, and it was measured rather than
argued: removing the `styled` field from the grading loses the 31 in the report
(`26 of them are in the harness's failure list; MISSED 31`) and removing the drift
comparison loses them in the reference-free half
(`the reference-free drift check named 0 of them too`), and *each of those two on
its own* exits 1. Neither witness is a copy of the other; the drift one is the
only that works where the references could not be asked, which is where the
column's whole reason for existing is.

A ledger line means "this engine answers differently from two that agree", and a
self-contradiction is not that. So `--write` records no drift line at all, even
when a run was red for nothing else — there is no third opinion for a recorded
drift entry to be caught up to, and a drift entry in the ledger would mean a
future `--write` could launder it into an accepted difference.
