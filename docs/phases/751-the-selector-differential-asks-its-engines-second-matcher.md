# Phase 751 — The selector differential asks its engine's second matcher

**Finding:** [`docs/findings/751-the-marker-pool-is-what-the-corpus-measured.md`](../findings/751-the-marker-pool-is-what-the-corpus-measured.md)
**Supersedes a refusal:** [Phase 733's task, Note](../tasks/733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md)
recorded the cascade as the one column the new differential would *not* ask, and
[finding 735](../findings/735-the-nearest-language-and-the-forty-six-names.md)
carried that refusal forward as a deliberate limit. It was the right limit for a
lane whose first job was to exist. It stopped being the right limit as soon as
the lane was green, because the reason for it — that `getComputedStyle` would
drag value computation into a selector oracle — turns out to be an objection to
*asking what value came back*, not to asking *which elements the cascade marked*.
The second question costs one property per selector and no value judgement at
all, and it is the only way this lane can see its own engine's second matcher.

## Why this column and not another selector test

The engine answers a selector twice, from two pieces of code.
`SelectorList::matches` in [`../../src/dom/Selector.cpp`](../../src/dom/Selector.cpp)
answers `querySelectorAll`, `matches` and `closest`; `match_selector_impl` in
[`../../src/css/StyleResolver.cpp`](../../src/css/StyleResolver.cpp) decides which
rules apply to which element, with its own dispatch over the pseudo-classes. What
they share today is a specificity call, the `:not()`/`:is()`/`:has()` argument
match, and — since Phase 735, and only because 735 made it so — the two helper
functions `element_language`/`language_range_matches` and `attribute_value_folds`,
each declared in `include/litebird/dom/Selector.hpp` and called from both files
(at `StyleResolver.cpp:1266` and `Selector.cpp:509` as this is written). Phase 735 fixed `:lang()` *twice*,
once in each matcher, in one commit: a rule written in two places is a rule that
can be fixed in one.

That leaves a shape of regression this lane could not previously see: a change
that makes one of the two matchers wrong while the other stays right. Graded on
the DOM API alone, it reads as agreement. [Finding 735](../findings/735-the-nearest-language-and-the-forty-six-names.md)
is the proof it is worth the machinery — the `:lang()` fix landed in the resolver
first, and `Selector.cpp` needed its own change, in the same commit, by hand.

## What the column asks

Per case, per selector: which elements of the tree have *this selector's own*
marker property at `7px`.

* `gen_cases.py` gives every selector in the case a rule of its own
  (`<selector> { <one property from MARKER_POOL>: 7px }`) inside one `<style>`,
  over a `* { <every pooled property>: 0px }` base. One property per selector, so
  two rules never compete for an element and each selector's answer is separately
  visible; a `*` base so nothing inherits a mark it was not given.
* The same program, in all three engines, walks the ids in document order and
  answers `getComputedStyle(el)[prop] === '7px'`, printing the ids that said yes
  in a fourth field, `styled`.
* Two canaries ride in every page — `.canary` carries a rule and must read `7px`,
  `.canary-missing` carries none and must not — and the answer is printed once per
  page as `CANARY=`. A page whose canary did not read is a page the stylesheet
  never reached, so its `styled` column is **excluded** for that implementation and
  the engine's own case is **refused**. `ORDER` is checked before any of this:
  the tree has to agree first, or the cascade is being asked about two documents.

Two properties of the design are worth keeping in mind when reading the numbers.
`styled` is graded like any other column — against what the two references' own
cascades say, only where those two agree with each other, and only for references
whose canary read. And the column is checked *against the same engine* as well:
for every selector, the engine's `matches` ids and its `styled` ids must be the
same list. That second comparison needs no reference, so it survives exactly where
the differential goes blind — the references disagreeing, or one engine's cascade
not answering at all.

## The control, and what it took to make it mean something

`--mutation` used to perturb one thing. It now perturbs two, and the second is the
one the column exists for:

* `alpha` renamed in the engine's page, so the tree the references describe is not
  the tree the engine reads — a difference the three DOM columns must catch.
* the case's **first marker rule retargeted at a class the tree does not have**.
  The tree does not move, the `ORDER` line does not move, the three DOM columns do
  not move. Only `styled` moves, and only `drift` sees it without a reference.

The control therefore requires the second kind by name: of the differences the
harness reports, it counts those that are cascade-only, fails if any is missed,
fails if any is reported without naming `styled` in the reason, and fails unless
the drift check named the same set independently. Proven by subtraction, one witness at a
time. With the `styled` field taken out of the per-field grading, the tree
perturbation drops from `57 of them are in the harness's failure list` to
`26 of them …; MISSED 31` — the 31 that go missing are exactly the cascade-only
ones — and the control exits 1. With only the drift comparison disabled, all 31
are still reported and still named as `styled`, and the control *still* exits 1, on
`the reference-free drift check named 0 of them too`. Neither half is decoration,
which is the whole point of requiring both. With both gone, the fourteen in-repo
controls fall to ten before a case is graded.

That is the fourth time this lane has been checked against its own ability to
notice. The controls are fourteen, up from ten, and the three that exist for this
column are: a cascade-only difference is reported *and says so*; one reference's
instrument failing costs one field and not the selector; and drift stands as a
failure where no reference could reach. The fourteenth pins the policy behind the
last of those, which is the only part of this that is a judgement rather than a
measurement — see the finding.

## Numbers

`python3 tools/selectors/diff_selectors.py`, 400 cases, seed 1, on
`47404510`:

```
  3160 selectors, 12640 answers graded: 3160 agree, 0 disagree; 0 cases refused;
  not graded: 0 because the references differ among themselves, 0 because the
  generator wrote something nobody can parse
  cascade drift (this engine's two matchers, one page): 0 selector(s), 0 of them
  on a selector the references could not grade
      the cascade and the script side answer the same, on every selector asked
```

Four answers per selector where all four are answerable, 12,640 graded, every one
agreeing, and the drift line empty on the unmutated engine — which is what a
column whose *only* job is to be able to fail should look like before it is
believed. `make diff-selectors-write` was run once and rewrote the ledger's
summary line to the new counts; the file still has no `case ::` entry, and drift
lines are not written there at all, for the reason in the finding.

The corpus did not move, which is worth checking rather than hoping: the
generator now writes a `<style>` into every page and adds one class, so the
question is whether the answers it is about are still the same answers. They are —
the 400 selector lists and 400 id lists at seed 1 are identical to the ones
[finding 733](../findings/733-the-engine-never-matches-lang-and-reads-html-attribute-values-byte-for-byte.md)
was counted over, and the one change in the trees is that the first element
carries the class `canary` alongside its own, which no generated selector can key
on. The 22 `case :: selector` lines of that ledger are all still generated, so the
`22 → 0` fall of Phase 735 and the `26 → 57` growth of the mutation control here
are counts over comparable material, and a reader does not have to wonder whether
the numbers moved because the questions did.

The canary keeps properties of its own, one the tree must satisfy and one it must
not, and it was moved during this phase for the reason the finding records: it
read `text-underline-offset`, which is a propagating decoration property and
therefore could have read `7px` on an element for a reason other than its own
rule. `translate` cannot. Both halves were then tested by sabotage rather than by
inspection — strip the `<style>` out of a generated case and the engine's answer
for that page is refused, `the cascade instrument did not read here:
CANARY=pos-miss,neg-ok`, with nothing graded and nothing passed.

## What this lane still will not ask

The 733 Note named three refusals; one is now closed, and the other two stand
unchanged, restated so a reader does not re-litigate them from the diff:

* **which rule wins**, not which rules apply. Every selector gets its own
  property precisely so that no two rules compete; specificity ties and cascade
  order are not what the `styled` column measures. That is still open, and it is a
  different shape of page — see [the task this opens](../tasks/751-ask-the-cascade-which-selector-wins.md).
* **value computation**. `outline-width` and the four `border-*-width` were tried,
  are dropped, and the reason is measured rather than assumed; so were the logical
  sizes. The finding is the record.
