# Finding 1339 — the parser kept the keywords it knew, and the canvas never asked who was contained

- **Phase:** [1339 — `contain` reads the standard's grammar, and a contained body stays off the canvas](../phases/1339-contain-reads-the-standards-grammar.md)
- **Task:** [Background images paint `url()` bitmaps since Phase 662 …](../tasks/general-vertical-margin-collapse-is-done-phase-376-full.md)
- **Date:** 2026-12-22

## Root cause

`StyleResolver::apply_longhand`'s `contain` branch looped over the value's
tokens, matched the five keywords it knew, ignored everything else and stored
the result unconditionally. Two consequences, neither of them a crash:

- `contain: paint bogus` — a value the grammar refuses — painted as
  `contain: paint`. A reader who asked for the computed value saw a
  containment the author had not written. The same branch read `val`, not
  `val_lower`, so `contain: PAINT` fell through and painted nothing, and
  `inline-size` was not in the list at all.
- `LayoutTree::build`'s canvas propagation asked whether the body had a
  background and whether it was `display: none`/`contents`, and never asked
  whether the root or the body was contained. `contain: paint` on either
  element — the one case CSS Backgrounds 3 §2.14.2 names — still put the
  body's colour on the canvas.

Both were invisible to the reftest corpus, which held one pair
(`background-color-body-propagation-008`) for the canvas rule and no pair at
all for the grammar; that pair was already failing and ledgered.

## The fix

`src/css/StyleResolver.cpp` tokenises `val_lower` and applies
`none | strict | content | [ size || layout || style || paint || inline-size ]`:
`none`/`strict`/`content` stand alone, `size` and `inline-size` are one
choice of axes, no keyword repeats, an unknown token refuses, and a refused
value leaves the style unchanged. `Containment::InlineSize` is a bit of its
own (`include/litebird/css/StyleResolver.hpp`) so the canvas test can see it
without it implying `layout`, `paint` or `style`.

`src/js/DomStyleBindings.cpp`'s `normalize_contain` (the style-attribute path)
refuses `size` with `inline-size` and stores the standard's order
`size|inline-size layout style paint`, so the two paths answer the same
string.

`src/layout/LayoutTree.cpp` adds `const bool contained = html_style->containment != 0
|| body_style.containment != 0;` to the propagation guard, with the
twelve-case measurement in a comment.

## Bite proof

`tests/suites/1339-contain-reads-the-standards-grammar.cpp` fails on `main`
at its first containment assertion — `canvas("html{contain:layout}
body{background:green}").first == white` — and passes with the fix. The
updated `tests/suites/244-a-function-is-a-grammar-too.cpp` fails on `main` at
`accepts("contain", "paint layout inline-size", "inline-size layout paint")`.

Against Chromium 158 at 800x600, the engine and the reference agree on the
canvas pixel for all 23 `contain` values probed (13 inline, 10 declared) and
on the body-box pixel for every one except `strict` and `size style paint
layout`, where Chromium's size containment empties the body's box. `make
reftests` is 134 pairs (was 135) with `background-color-body-propagation-008`
fixed; `make -j2 test` runs 1169 suites and 114 cross-origin checks, 0
failures.

## What is still open

Size containment itself — the zero-height body box — is unimplemented and is
why the two cases above differ inside the body's box. `-009`'s 2 px and
`-003`'s `html::before` are separate defects. Row 775's gradients remain.
