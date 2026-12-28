# A lone `inherit` answers getComputedStyle, not the used style

~~**A lone `inherit` answers getComputedStyle, not the used style** (found in Phase 1344, [phase](docs/phases/1344-a-multi-value-border-color-is-one-declaration.md), [finding](docs/findings/1344-the-invalid-value-colours-the-edges-that-parse.md)): a shorthand's single CSS-wide keyword is the whole declaration (CSS Cascade 5 §2), and the style object resolves it — `getComputedStyle` reads the parent's used value, and the rule's `cssText` keeps `border-color: inherit` exactly as Chromium's does. The cascade never receives that resolution: `expand_shorthand` splits the value into per-longhand declarations and `apply_longhand` parses each one, and a length or colour parser does not know a keyword, so the longhand keeps its initial value while the element's used style diverges from the browser's.

Measured against Chromium 158 on 22 December 2026 (probe pages under `/tmp/rt1344`, harness kept with the finding): `margin: inherit` under a parent with `margin: 11px` computes `11px` in both engines and paints differently — Chromium's box sits at (22, 11), the engine's at (11, 11), 440 differing pixels; `border-width: inherit` under a parent with `border-width: 7px` computes `7px` in both and paints 12,334 differing pixels (Chromium draws the seven-pixel black ring, the engine none); `border-color: inherit` under a parent with `border-color: red` computes `red` in both and paints 1,000 differing pixels (Chromium's ring is red, the engine's `currentcolor`). The computed path and the paint path read two different stores: the style object resolves the keyword when it normalises the declaration, the sheet's cascade applies the raw text.

**Still open:** answer a lone CSS-wide keyword in the cascade before the split — the declaration is the keyword, so the property takes the keyword's cascade meaning (`inherit` copies the parent's used value for that longhand, `initial`/`unset` the initial one) rather than being parsed per side — for every shorthand whose one-to-four split and every longhand whose parser would otherwise drop it, and measure each as pixels: `getComputedStyle` agrees with Chromium while the paint does not, so the read cannot find the defect.~~ **Done in Phase 1388**

## Files

`src/css/StyleResolver.cpp`, `src/js/DomStyleBindings.cpp`, `tests/suites/`, `tests/render/reftests.json`

## Described in

`docs/phases/1344-a-multi-value-border-color-is-one-declaration.md`, `docs/findings/1344-the-invalid-value-colours-the-edges-that-parse.md`, CSS Cascade 5 §2, CSS Values 4 §2

## Note

The three probes above (`inh3`, `inh2`, `inh`) are the measured pages; each is a parent and one child, so the fix can be checked by moving the child's box against its parent's. The cascade's `all: inherit` comment in `expand_shorthand`'s declaration loop (`apply_longhand leaves the value alone`) is where the parent-copy mechanism already exists for `all`; a lone keyword per property wants the same door.
