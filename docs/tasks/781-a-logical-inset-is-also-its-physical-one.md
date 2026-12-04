# A logical inset is also its physical one

**The logical insets read back as their physical partners in both references, and this engine stores only the logical value.** Measured in Phase 781 ([phase](../phases/781-three-computed-values-the-differential-can-ask.md), [finding](../findings/781-a-pool-nobody-drew-from-is-a-decoration.md)) while the logical longhands were being given a computed value of their own, and left open because it is a second property and not the one the lane fixed:

```
#p { inset-block-start: 7px; inset-inline-start: 3px }
                  jsdom 31 / Chromium 158      engine
inset-block-start   7px                        7px
inset-inline-start  3px                        3px
top                 7px                        auto
left                3px                        auto
```

The longhand keeps its own declaration *and* the physical longhand is the mapped one; the pair is not one value written twice. Under `writing-mode: horizontal-tb` the mapping is the obvious one — block-start is `top`, inline-start is `left` for an `ltr` box and `right` for an `rtl` one — and nothing was measured about a vertical writing mode, because this engine has none and neither reference was asked.

The differential does not see this today: a case asks one property per selector, so no page ever asks `inset-block-start` and `top` about the same element. It would see it the day a pool carries `top`, or a differential of *declared* versus *computed* physical offsets is written.

## Files

`src/js/DomStyleBindings.cpp` (`computed_value` / `resolved`: a physical inset would have to consult the logical ones and the element's `direction`, which the computed-value path already reads for other properties)

## Described in

CSS Logical 1 §4 (the logical-to-physical mapping) and §2 (which axis each side is on); CSS 2.1 §9.3.1 (`direction` and where the inline axis starts); `tests/suites/781-three-values-the-differential-could-not-ask.cpp` (the assertions that pin the logical values, which a fix here must not move)

## Note

**The measurement is four lines and it is the whole task.** `getComputedStyle(el).top` beside `getComputedStyle(el).insetBlockStart` on one element in jsdom and in Chromium, and the same page run through `build/litebird --run-script`. Nothing about the mapping needs a layout: both references answer it before anything is laid out.
