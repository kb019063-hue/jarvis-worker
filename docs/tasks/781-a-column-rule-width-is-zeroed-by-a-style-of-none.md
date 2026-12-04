# A column rule's width is zeroed by a style of `none`

**`column-rule-width` is zeroed when no `column-rule-style` is drawn, which both references do not do.** Measured in Phase 781 ([phase](../phases/781-three-computed-values-the-differential-can-ask.md), [finding](../findings/781-a-pool-nobody-drew-from-is-a-decoration.md)) beside the `outline-width` rule it shares a branch with, and left open because it is a second property:

```
                              jsdom 31 / Chromium 158      engine
column-rule-width: 7px        7px                          0px
column-rule-style: solid;
column-rule-width: 7.4px      7px                          7px
```

CSS Multi-column 1 §4's computed-value line says `0` when the style is `none`, which is what this engine keeps, and neither reference keeps it — the same shape as `outline-width`, where Phase 781 took the references' answer. The rule in the computed-value code is now "a border that is not drawn has no width"; the column rule is still under it, and `outline-width` is the exception that was carved out. A fix narrows the same condition — a border is the only width the drawn style decides — and `tests/test_suite.cpp`'s `computed_style_answers_for_every_property` gains the column rule beside the two it already holds.

## Files

`src/js/DomStyleBindings.cpp` (`resolved`'s `-width` branch: `const bool drawn_decides = name != "outline-width";` is where a third decision goes), `tests/test_suite.cpp`

## Described in

CSS Multi-column 1 §4 (`column-rule-width`, computed value), CSS UI 4 §2.1 (`outline-width`, the same rule where it was already overruled); jsdom 31.0.0 and Chromium 158.0.0, measured through `tools/selectors/diff_selectors.py`'s probes

## Note

**The measurement and the fix are one condition.** Neither reference resolves the `medium` default to anything but `3px`, so the control is a drawn rule beside an undrawn one on the same page, and the assertion that must not move is the border's: `border-top-width: 7px` with no style is `0px` in all three implementations.
