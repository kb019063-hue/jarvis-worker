# A logical inset is also its physical one

**Done in [Phase 789](../phases/789-logical-insets-compute-their-physical-partners.md), [finding 789](../findings/789-a-logical-inset-has-a-physical-computed-partner.md):** the logical insets now also supply their mapped physical computed values in `horizontal-tb`, without changing their own computed values. When the physical counterpart has no declaration, block-start/end map to `top`/`bottom`; inline-start/end map to `left`/`right` for `ltr` and `right`/`left` for `rtl`. The regression suite checks both directions, the `inset` shorthand, and a direct-only physical-value control against jsdom 31 and Chromium 158.

The original four-line finding was measured in Phase 781 ([phase](../phases/781-three-computed-values-the-differential-can-ask.md), [finding](../findings/781-a-pool-nobody-drew-from-is-a-decoration.md)) while the logical longhands were being given a computed value of their own, and was left open because it concerned a second property:

```
#p { inset-block-start: 7px; inset-inline-start: 3px }
                  jsdom 31 / Chromium 158      engine before Phase 789
inset-block-start   7px                        7px
inset-inline-start  3px                        3px
top                 7px                        auto
left                3px                        auto
```

Under `writing-mode: horizontal-tb`, block-start/end are `top`/`bottom`. The inline mapping follows the element's computed `direction`: start is `left` for `ltr` and `right` for `rtl`. No vertical writing-mode mapping is claimed: the engine does not support it, and neither reference was measured there.

The selector differential still does not exercise this pairing: a case asks one property per selector, so the logical and physical values on one element are covered by the Phase 789 suite instead.

## Files

- `docs/phases/789-logical-insets-compute-their-physical-partners.md` (the change, its verification, and what remains outside scope.)
- `docs/findings/789-a-logical-inset-has-a-physical-computed-partner.md` (the before/after CSSOM mismatch and its reference evidence.)
- `src/js/DomStyleBindings.cpp` (`computed_longhand`: a physical inset with no declaration consults its mapped logical longhand and the computed `writing-mode`/`direction`.)
- `tests/suites/789-logical-insets-compute-their-physical-partners.cpp` (jsdom 31 and Chromium 158 reference-backed assertions for LTR/RTL, all four physical sides, and preserved logical values.)
- `tests/suites/781-three-values-the-differential-could-not-ask.cpp` (existing logical-value assertions remain unchanged.)

## Described in

CSS Logical 1 §4 (the logical-to-physical mapping) and §2 (which axis each side is on); CSS 2.1 §9.3.1 (`direction` and where the inline axis starts).

## Note

The original measurement was four lines and did not need layout: both references answered before anything was laid out. The Phase 789 regression suite expands that evidence to the block end and both inline directions. It deliberately makes no claim about vertical writing modes.
