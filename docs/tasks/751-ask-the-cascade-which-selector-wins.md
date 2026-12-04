# Ask the cascade which selector wins

**Opened by Phase 751 ([phase](../phases/751-the-selector-differential-asks-its-engines-second-matcher.md),
[finding](../findings/751-the-marker-pool-is-what-the-corpus-measured.md)).**
[Phase 733's task](733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md)
refused the cascade column outright; Phase 751 built it. This is the rest of what
that column cannot ask, and it is a smaller gap than 733's was: the machinery, the
corpus, the canary, the controls and the ledger are all in
[`tools/selectors/`](../../tools/selectors/) already, and this is a change to what
the generator puts in the `<style>`.

**Done in Phase 773 ([phase](../phases/773-the-selector-differential-asks-which-of-two-rules-wins.md),
[finding](../findings/773-a-rule-that-loses-on-the-base-value-is-not-visible.md)).**
A case now carries one to three pairs — two selectors built from one element of the
tree, one property written twice, `7px` then `3px` — and every engine is asked which
elements read each of the two marks, so an element both rules reach answers
specificity and declaration order. 400 cases ask 794 pairs, 686 of them contested,
and every one of them agrees across Litebird, jsdom and Blink. A failing pair is
classified against this engine's own `Element.matches` as *what applied* or *which
rule won*, and the perturbed-page control proves the pair column can fail and that
the reference-free check beside it cannot see a wrong winner. The corpus did not
move: the 3,160 solo selectors and 400 trees are byte-identical to `main`'s.

**Still open:** a pair is built from tag, class, attribute and ancestry, so
`:nth-child()`, `:is()` and `:has()` never appear in one; cascade layers,
`!important` and inline styles are outside the lane, which asks only about
specificity and order; and the value questions finding 751 measured —
`outline-width` on 64 selectors, `inset-block-start` on 22, `scroll-margin` behind
the parser's "no renderer support yet" line — belong to the CSS lane, not here.

## 1. What the column could not see, and why

The mark was read one-property-per-selector precisely so that no two rules compete
for an element — which is what made each selector's answer separately visible and
what made `styled` comparable with `matches` at all. The cost was that the answer
was *"did the cascade select these elements"*, never *"which of the selectors that
did select it won"*. Everything about specificity and declaration order — the two
things a style cascade is actually for — was outside it. `#e3.alpha` and
`div:is(.beta, .gamma) > em:only-of-type` are both in the corpus, and the lane knew
which elements each matched; it did not know which of the two a browser would honour
where they hit one element, which is the question an author files a bug about. And
the material was already in the corpus, which was counted rather than imagined: over
the first 60 cases, 22 pairs of selectors hit the same element — 12 of the 60 cases
have at least one such pair — including pairs whose winner is the whole point of
specificity. In `case-0015`, `section` and `.big` both picked out `e11`, and
`em.alpha:nth-last-child(2)` and `.big` both picked out `e24`.

## 2. The shape that was built

* **Two rules, one property, one element.** A pair is two selectors and one
  property, both rules setting that property, the first at `7px` and the second at
  `3px`, and each engine is asked for the elements carrying each mark. Where the two
  rules apply to different elements the answer is the union; where they overlap it is
  specificity-and-order, and it is checkable in every engine with no new API. The
  canary carries a pair too — `.canary { text-indent: 3px }` and
  `.canary.canary { text-indent: 7px }` — and asserts only that the element read one
  of the two, never which: a real specificity bug has to be graded, not refused.
* **Two marks, not a mark and the base value.** The shape this task was opened with
  had the loser at `0px`, which is the base every element starts on; that makes "the
  losing rule applied here" and "nothing applied here" one reading, and the report
  cannot then tell a did-it-apply difference from a which-rule-won difference. Both
  marks are lengths of their own and both were measured reading back exactly in the
  three implementations (finding 773 §3).
* **`MARKER_POOL` keeps its meaning.** A pair property is drawn from a second pool
  that shares no property with it, because a pair rule and a solo rule touching one
  property would make both answers unreadable. The case grows by its pairs rather
  than by trading solos for them, so the DOM columns still ask the full grammar.

## 3. What had to be true afterwards

The new answers join the graded fields, so every field the grading touches is one
more place the controls have to say something about: a case where the two references
agree on the winner and this engine does not is a failure naming that field, and a
winner disagreement is distinguishable from a did-it-apply disagreement in the
report. Both hold: controls 15 to 18 in `--self-test` (18/18) pin them, and the
perturbed-page control's 137 pure winner differences are all named as winners and
none of them is named by the reference-free check.

## Files

`tools/selectors/gen_cases.py`, `tools/selectors/diff_selectors.py`,
`tests/selectors/ledger.txt` (which may only fall), and the `Makefile` and
`ci.yml` wording that says what the column asks.

## Note

The pair semantics did not become a third oracle. No expectation is recorded
anywhere: the winner is whatever two engines that ship say, and the ledger holds
only what this engine owes. A case where the references disagree about the winner
is *excluded*, the same as anywhere else in this lane — it is not a hint about which
one to trust.
