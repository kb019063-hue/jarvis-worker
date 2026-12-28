# calc() terms already serialise in canonical order

Phase 847's declaration-list differential graded `calc()` term order only where jsdom 31.0.0's cssstyle and Chromium 158 agree, and cause 8 of its differential said this engine wrote `calc()` terms back in the order the page wrote them instead of the canonical order CSS Values 4 §10.1 prescribes: numbers, then percentages, then dimensions by unit (ASCII-CI alphabetical), then `min()/max()/clamp()` in source order; joined with ` + `; zero terms preserved; subtraction rendered as ` + -` → ` - `.

## What was wrong

The row said "Nothing is fixed yet" and asked for "a value model rather than a stored string for `calc()`, or a canonicaliser applied at store time." That canonicaliser is already in the tree: `normalize_length` (src/js/DomStyleBindings.cpp) calls `canonicalize_calc_folded` at store time. It landed at Phases 932 and 1142, both of which assert canonical order.

## What changed

Nothing in the engine. This phase records that the work was already done and strikes the row.

## How it was verified

Anyone can run:

- `make suite SUITE=a_calc_in_a_declaration_is_echoed_in_canonical_form` → `1 suite(s) passed, each alone: a_calc_in_a_declaration_is_echoed_in_canonical_form`
- `make suite SUITE=a_calc_sum_writes_its_products_as_parenthesized_terms` → `1 suite(s) passed, each alone: a_calc_sum_writes_its_products_as_parenthesized_terms`

A declaration `width: calc(10px + 2em)` read back through `style.getPropertyValue('width')` returns `calc(2em + 10px)` and `style.cssText` returns `width: calc(2em + 10px);`. `getAttribute('style')` returns the raw source `width: calc(10px + 2em)`; jsdom and Chromium disagree on plain `getAttribute('style')` (raw source vs canonical `cssText`), so those answers are excluded from Phase 847's grading — the eighteen graded cause-8 answers (the `getPropertyValue`/`cssText` reads) already pass.

## What is still open

`getAttribute('style')` reflects the raw HTML source rather than the canonical `cssText`. That is a separate, references-disagree question and is out of scope for this row. `margin-top: calc(2em + 10px)` (already canonical) continues to agree.
