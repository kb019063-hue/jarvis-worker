# `:host(arg)` counts its argument

**Phase 909, finding 909.** The task row "A shadow tree's `:host` rules do not
reach the host element's own style" has three defects. This phase takes the
first: the layout resolver counted `:host(arg)` as one class, where CSS Shadow 1
§3.1 says "the specificity of `:host()` is that of a pseudo-class, plus the
specificity of its argument". The row stays open for the other two (see the
finding).

```css
/* in a shadow root, on <div id=h class="a b"> */
:host{color:rgb(1,1,1)}
:host(.a){color:rgb(2,2,2)}     /* written last */
```

Before: `rgb(1, 1, 1)`, because `:host(.a)` counted (0,1,0), the same as `:host`.
After: `rgb(2, 2, 2)`, because it counts (0,2,0). Chromium 158 and jsdom 31 paint
`rgb(2, 2, 2)` in both orders (recorded in the task row).

## The change

- `PseudoClass` has `argument_specificity`: for `:host(arg)`, the specificity of
  `arg` packed as the script matcher packs it (`most_specific()`), set by the
  parser. Zero for every other pseudo-class.
- `SimpleSelector::specificity()` adds it, so the static count every cascade
  sort reads now has the argument in it.
- The pseudo-element cascade (Phase 799) already added `:host()`'s argument
  through its own count. It now leaves `:host` to the static count, so the
  argument is not counted twice.

- **The context rule (the Lander's mend, 2026-12-08).** With the argument
  counted, a `:host(#h.k)` rule of the shadow tree outranked a normal rule of the
  host's own document on specificity alone, which the standard does not allow:
  CSS Scoping 1 §3.3 compares the tree context first. For normal declarations
  the outer tree (the document) wins whatever the specificity; for `!important`
  the inner tree (the shadow) wins. The sort now compares that before the tier
  and the layer. Rules that are not `:host` rules have the same context and sort
  as before.

## What it measures

- **The suite, four rows, each in both orders.** `:host` against `:host(.a)`
  (the argument decides); `:host(#h)` against `:host(.a.b)` (an id in the
  argument outranks two classes); two equal-specificity `:host(.a)` rules (the
  later one paints); and an argument the host does not match (`:host` stays in
  charge). Before the change the first row gave `b first: 1, want 2`; with it,
  all eight answers are the standard's.
- `make test`: 871/871 suites, including Phase 799's pseudo-element rows.
- `make diff-selectors`: 5,542 answers, 0 disagree; the pair differential has
  0 disagreements about which rule won.
- `make diff-computed`: 2,646 graded answers, 0 disagree; the ledger is exact.
- `make render-conformance`: 77 of 78 pages (the one known failure, as recorded),
  41 of 41 body-origin pages.
- `make reftests`: the ledger is exact at 166 recorded pairs; nothing rose.
- JS 1154/1158, DOM 678/678, test262 37,992 (unchanged, as no test262 directory
  covers `:host`).

Not run: `make reference-diff`, which needs Chromium, and Chromium is not
installed in this sandbox. The Chromium result above is the one recorded in the
task row, not one measured here.

The suite is `tests/suites/909-host-function-counts-its-argument.cpp`.

## What is not in it

- The row's second defect: `getComputedStyle(host)` does not see the shadow
  root's rules at all.
- The row's third defect: a `:host` rule in the document's own stylesheet is
  dropped, and `:host` matches any element with a shadow root, wherever the rule
  is.
