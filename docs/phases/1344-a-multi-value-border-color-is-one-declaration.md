# A multi-value `border-color` is one declaration

Phase 1344 closes row 1's open clause **multi-value `border-color` parse** (this file's number is the pull request's). `border-color` is `<color>{1,4}` (CSS Backgrounds 3 §2.1) and is one declaration, so a value that is not one to four colours invalidates it whole (CSS Syntax 3 §4.1.4): Chromium 158 paints `currentcolor` on all four edges, keeps an earlier declaration of the same property standing, and stores nothing in the style object. The engine split the value into four longhands and let each parse on its own, on three doors — and the computed read hid two of them, because `computed_value` expands the shorthand on demand through the same first-four-tokens code and answers the same thing the browser does while the border rings differ.

## What was pinned

All against Chromium 158.0.0 (`build/reference`), 800x600, `color: #336699` on the element, measured 22 December 2026 with the probe pages kept alongside the finding (`/tmp/rt1344`, `diff.py` decoding both PNGs):

- **The cascade.** `border-color: red 5px` painted the top and bottom edges red (minimal page: (400, 10) is `(255, 0, 0)` where Chromium paints `(51, 102, 153)`); `border-color: red green blue yellow black` painted four colours where Chromium paints `currentcolor` — **2,420** differing pixels on the quartet page; `border-color: blue; border-color: red 5px` let the invalid second declaration paint `red` over the blue on two edges (part of **1,974** on the family probe page).
- **The style objects.** `border-color: red inherit` — Chromium's rule stores `[]` and the element reads `currentcolor` on all four edges; the engine stored four longhands with `red` on top and bottom and answered `red` from `getComputedStyle` (the probe page's single computed divergence). `tools/computed/1344-multi-value-border-color.py` reads eight cases' four longhands, the rule's `cssText` and the style-attribute read-back from both engines.
- **The controls.** Four values, `currentcolor` among colours, lone `inherit`, lone `initial`, and the inline read-back of `red green blue yellow` were identical in both engines before the change (probe 3 of the harness) and stay identical.

## The fix

Three sites, one rule — a CSS-wide keyword is the whole value, never one component of it, and an invalid component is the whole declaration's invalidity:

1. `src/css/StyleResolver.cpp`, `expand_shorthand`'s one-to-four branch: before the split, `border-color` is group-validated — 1–4 components, each accepted exactly where `apply_longhand` would accept it alone (`currentcolor`, and `Color::try_parse`, which resolves system colours such as `CanvasText`), a CSS-wide keyword (`inherit`/`initial`/`unset`/`revert`/`revert-layer`) only as the sole component; anything else returns false and `apply_declaration` drops the whole declaration as parse-invalid, so an earlier `blue` still stands.
2. `src/js/DomStyleBindings.cpp`, `expand()`'s `FourSides` case: the global-keyword-alone gate, which named `margin` alone, now names `border-color` too.
3. `src/js/DomStyleBindings.cpp`, `expand_inline_shorthand`: the same gate, widened the same way.

The validation mirrors the cascade's own acceptance (`try_parse`), so no value the engine could apply before is refused after — a valid `red CanvasText` still applies — and the invalid ones now take the whole declaration with them, which is what the browser does.

## What holds it

- `tests/suites/1344-multi-value-border-color-parses-as-one-declaration.cpp` — seven boxes on exact mid-edge pixels: the valid four-value split, `currentcolor` among colours, `red 5px`, the fifth value, `red green notacolor`, `red inherit`, and the blue under the invalid `red 5px`, every expected pixel the browser's.
- The reftest `border_multi_value_parse_invalidates_the_declaration` in `tests/render/reftests.json` — the same page plus the lone-`inherit` box, 22 exact assertions, each measured in Chromium before it was written.
- `tools/computed/1344-multi-value-border-color.py` — the style-object door: computed longhands, rule `cssText` and inline read-back on eight cases, identical in both engines.

## Gates

`make -j2 test` passes **1,184/1,184** engine suites and **114/114** cross-origin checks; `make render-conformance` matches **90/90** (`tools/conformance/render_check.py`, no known failures on main now that the RTL page passes); `tools/ci/check_suites.py`, `tools/ci/check_docs.py --base origin/main` (0 failures; AGENTS.md rules 38,180/40,000 bytes, table 69,027/80,000), `make check-numbers` and `git diff --check` are clean; `make reference-diff` matches **36/36**; the quartet probe page and the seven-case reftest page are pixel-identical to Chromium (**0** differing pixels each, from 2,420 and from the pre-fix divergence).

## Filed beside it

Two defects the probes found while pinning this one are not fixed here; each is a new row under row 1 with its own file: **An invalid token in a box shorthand leaves the others applied** (`docs/tasks/1344-an-invalid-token-in-a-box-shorthand-leaves-the-others-applied.md` — the same split behind `margin`/`padding`/`border-width`/`border-style`/`inset`, and the `border` shorthand's two-width and two-colour forms, measured at 1,974 and 3,136 pixels plus `inset: 1px red`'s computed divergence) and **A lone `inherit` answers getComputedStyle, not the used style** (`docs/tasks/1344-a-lone-inherit-answers-getcomputedstyle-not-the-used-style.md` — measured at 440, 12,334 and 1,000 pixels on `margin`, `border-width` and `border-color`, computed values agreeing throughout). Also seen and recorded in the finding: `@supports (border-color: red 5px)` answers true against the parser's leniency (an open row of its own), and `light-dark()` acceptance in the two expansion doors is unmeasured.

Still open at task level after this phase: side/direction ties beyond the RTL band fill and the measured corners, text-glyph line breaking/bidi, and complete CSS 2.1 §17.6.2.1 coverage.
