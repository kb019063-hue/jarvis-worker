# Ask the cascade which selector wins

**Opened by Phase 751 ([phase](../phases/751-the-selector-differential-asks-its-engines-second-matcher.md),
[finding](../findings/751-the-marker-pool-is-what-the-corpus-measured.md)).**
[Phase 733's task](733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md)
refused the cascade column outright; Phase 751 built it. This is the rest of what
that column cannot ask, and it is a smaller gap than 733's was: the machinery, the
corpus, the canary, the controls and the ledger are all in
[`tools/selectors/`](../../tools/selectors/) already, and this is a change to what
the generator puts in the `<style>`.

## 1. What the column cannot see, and why

The mark is read one-property-per-selector precisely so that no two rules compete
for an element — which is what makes each selector's answer separately visible and
what makes `styled` comparable with `matches` at all. The cost is that the answer
is *"did the cascade select these elements"*, never *"which of the selectors that
did select it won"*. Everything about specificity and declaration order — the two
things a style cascade is actually for — is outside it. `#e3.alpha` and
`div:is(.beta, .gamma) > em:only-of-type` are both in the corpus, and the lane
knows which elements each matches; it does not know which of the two a browser
would honour where they hit one element, which is the question an author files a
bug about. And the material is already in the corpus, which was counted rather
than imagined: over the first 60 cases, 22 pairs of selectors hit the same
element — 12 of the 60 cases have at least one such pair — including pairs whose
winner is the whole point of specificity. In `case-0015`, `section` and `.big`
both pick out `e11`, and `em.alpha:nth-last-child(2)` and `.big` both pick out
`e24`. Today those two get two different properties, are both marked, and nothing
asks which one a browser honours.

## 2. The shape of the change

* **Two rules, one property, one element.** Give a case one *pair* of selectors
  and one property, both rules setting that same property to different marks (a
  winner at `7px`, a loser at `0px`), and ask each engine for the elements whose
  computed value is the winner's. Where the two rules apply to different elements
  the answer is the same as today's; where they overlap, the answer is
  specificity-and-order, and it is checkable in every engine with no new API.
  The canary carries a pair too: two rules on `.canary`, the later-and-more-specific
  one must win.
* **`MARKER_POOL` stops being a per-selector budget.** With one property per *pair*
  rather than per selector, the pool's size stops capping the case length (the
  generator caps `6..12` selectors because there are 13 properties;
  `gen_cases.py` says why). That is a side benefit and should be taken, not
  traded for the pair semantics.
* **Nothing about the properties changes.** The finding's table is the reason:
  a property that vanishes against layout (`height`, `width`, `block-size`,
  `inline-size`), that spreads to descendants (`text-underline-offset`,
  `text-decoration-thickness`), or that this engine does not store
  (`scroll-margin-top`, `inset-block-start`, and `outline-width` on 64 selectors
  of 400 for a reason nobody established) is unusable for a *winner* question for
  all the same reasons, more so — a winner test needs the loser to be visible too.

## 3. What has to be true afterwards

The new answers join `FIELDS`, so every field the grading touches is one more
place the controls have to say something about: at minimum, a case where the two
references agree on the winner and this engine does not must be a failure naming
that field, and a winner disagreement must be distinguishable from a
did-it-apply disagreement in the report — the two are different bugs and one line
per selector is not enough to tell them apart, so the report needs to name which
of the pair it thinks went wrong.

The value questions the 751 finding measured but did not chase — `outline-width`
on 64 selectors, `inset-block-start` on 22 — belong to the CSS lane, not here. The
`scroll-margin`/`scroll-padding` one is already in the source as a TODO
([`../../src/css/StyleResolver.cpp`](../../src/css/StyleResolver.cpp), the
"no renderer support yet" line in the declaration parser) and this task is not
where it gets closed.

## Files

`tools/selectors/gen_cases.py`, `tools/selectors/diff_selectors.py`,
`tests/selectors/ledger.txt` (which may only fall), the `Makefile` and
`ci.yml` wording that says what the column asks.

## Note

Do not let the pair semantics quietly become a third oracle. The value of the lane
is that no expectation is recorded anywhere: the winner is whatever two engines
that ship say, and the ledger holds only what this engine owes. A case where the
references disagree about the winner is *excluded*, the same as anywhere else in
this lane — it is not a hint about which one to trust.
