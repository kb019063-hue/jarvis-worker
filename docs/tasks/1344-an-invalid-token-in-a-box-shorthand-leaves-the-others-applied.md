# An invalid token in a box shorthand leaves the others applied

**An invalid token in a box shorthand leaves the others applied** (found in Phase 1344, [phase](docs/phases/1344-a-multi-value-border-color-is-one-declaration.md), [finding](docs/findings/1344-the-invalid-value-colours-the-edges-that-parse.md)): `border-color` is `<color>{1,4}` (CSS Backgrounds 3 §2.1) and is one declaration, so an invalid value invalidates it whole (CSS Syntax 3 §4.1.4) — Chromium 158 paints `currentcolor` on all four edges of `border-color: red 5px` and keeps an earlier declaration standing under it. Phase 1344 fixes exactly that property in its two expansion doors. The same one-to-four split in `expand_shorthand` handles `margin`, `padding`, `border-width`, `border-style` and `inset` with no group validation at all, and the `border` shorthand's `expand()` takes the last width and the last colour it sees where Chromium rejects two of either.

Measured against Chromium 158 on 22 December 2026 (probe pages under `/tmp/rt1344`, harness kept with the finding): `margin: 1px red` and `margin: 1px 2px 3px 4px 5px` are pixel-different from Chromium while their computed values agree (the read path expands on demand and hides the split — 1,974 differing pixels over the margin/border-width/border-style probe page); `padding: 1px red` and `border: 1px solid red 2px` / `border: 1px 2px solid red` differ in paint while `getComputedStyle` agrees (3,136 pixels over the padding/inset/border page); `inset: 1px red` differs in the computed value itself — Chromium reads `left: 100px; top: 10px` (the `1px` alone), the engine `left: 0px; top: 1px` (the `red` dropped as a length and the `1px` read as the top). The CSSOM's global-keyword-alone check, which Phase 1344 widened to `border-color`, still names only `margin` and `border-color`, so a keyword beside another component of `padding`, `border-width`, `border-style` or `inset` is not measured either.

**Still open:** group-validate each of the five one-to-four shorthands in `expand_shorthand` (1–4 components, each valid for its longhands, a CSS-wide keyword only alone, `return false` dropping the whole value) and in `expand()`'s `FourSides` case, extend the global-keyword-alone gate to the family, and make the `border` shorthand's `Side`/`Border` expansion reject a second width or a second colour instead of taking the last. Every door must be measured as pixels: the computed read hides the cascade's partial apply.

## Files

`src/css/StyleResolver.cpp`, `src/js/DomStyleBindings.cpp`, `tests/suites/`, `tests/render/reftests.json`

## Described in

`docs/phases/1344-a-multi-value-border-color-is-one-declaration.md`, `docs/findings/1344-the-invalid-value-colours-the-edges-that-parse.md`, CSS Backgrounds 3 §2.1, CSS Syntax 3 §4.1.4

## Note

The probe pages and the pixel-diff harness (`diff.py`) that measured the numbers above are the ones Finding 1344 kept; re-run them against Chromium in `build/reference` before changing the split, and re-measure each shorthand's own door — computed, cssRules and paint — because they hide different halves of the defect.
