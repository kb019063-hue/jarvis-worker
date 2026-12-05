# A column rule's width is zeroed by a style of `none`

**`column-rule-width` is no longer zeroed when no `column-rule-style` is drawn, since Phase 790**
([phase](../phases/790-a-column-rules-width-is-not-zeroed-by-its-style.md), [finding](../findings/790-the-zero-was-hiding-a-property-with-no-grammar.md)):
Phase 781 measured it beside the `outline-width` rule it shares a branch with and left it open because it
was a second property; Phase 790 took the references' answer, as Phase 781 had for the outline. A border
is now the only width the drawn style decides, and a column rule's width takes the outline's grammar
(`thin` / `medium` / `thick`, a non-negative length, a global keyword or a function, and nothing else),
which is what both references refuse and accept for it. `7px` with no style, with `none` and with
`hidden` reads `7px`, `7.4px` reads `7px` and `0.4px` reads `1px`; `border-top-width: 7px` with no style
still reads `0px`. The engine had answered `0px` to every value the references refuse whenever no
style was drawn, and the zeroing was hiding that `column-rule-width` was the one property in the branch
with no rule of its own.

**What is still open is not the zeroing.** The computed-style code answers `var()`, `env()`, `min()`,
`clamp()`, viewport units and a negative `calc()` as the text that was written, for any width:
`column-rule-width: var(--x)` reads `var(--x)` and `outline-width: var(--x)` reads the same, where both
references read `3px`; `min(7px, 3px)` reads `min(7px, 3px)` where both read `3px`. The `column-rule`
shorthand is not taken apart, so after `column-rule: 7px solid` its longhands read `""` here and `7px` /
`solid` in both references, and `column-rule-style: bogus` reads `bogus` where both read `none`.
`el.style` reads `-0px` and an unfolded `calc()` back for all three widths. No file of `src/` or
`include/` but `src/js/DomStyleBindings.cpp` names `column-rule`, so nothing else in the engine does
anything with it.

## Files

`src/js/DomStyleBindings.cpp` (`resolved`'s `-width` branch: `drawn_decides` is now
`name != "outline-width" && name != "column-rule-width"`, and `property_rules()`'s `BorderWidth` group
holds `column-rule-width`), `tests/test_suite.cpp`,
`tests/suites/790-a-column-rules-width-is-not-zeroed-by-its-style.cpp`

## Described in

CSS Multi-column 1 §4 (`column-rule-width`, computed value), CSS UI 4 §2.1 (`outline-width`, the same
rule where it was already overruled), CSS Backgrounds 3 §4.1 (`border-*-width`, the rule that does
apply); jsdom 31.0.0 and Chromium 158.0.0, measured on 4 December 2026 with the two installs
`make diff-selectors` uses (`build/jsdom`, `build/reference`)

## Note

**The measurement and the fix were one condition, and one condition was not the whole fix.** Neither
reference resolves the `medium` default to anything but `3px`, so the control is a drawn rule beside an
undrawn one on the same page, and the assertion that must not move is the border's: `border-top-width:
7px` with no style is `0px` in all three implementations. With the condition alone a unitless `0` would
have read `0` where it read `0px` before, because the zeroing happened to be right about it; the
property rule is what keeps it right.
