# `font: inherit` on a `button` is not applied by the layout: the user-agent font stays

**Done in Phase 1193** ([phase](../phases/1193-inherited-font-values.md),
[finding](../findings/1193-inherited-font-values.md)): explicit inherited
font values now replace the layout's lower-tier user-agent font. The focused
suite checks shorthand and longhands, order, importance and unitless line-height.
The phase records unrelated remaining shorthand and input-sizing limitations.

**Still open:** other CSS-wide values of the layout's `font` shorthand,
including `initial` and `revert`, are not fully implemented. For example a
button with `font:initial` in an italic 18px parent remains 15px high here
where Chromium gives 19px. These are not covered by the inherited-font fix.

Before the fix, `<button style="padding:0;border:0;font:inherit">host</button>`
in `font: 16px/20px monospace` is `29.33px` by `15px`, `2.59px` from the top,
in the engine, and `38.53px` by `20px` at the top in Chromium 158.0.8127.0; in
a `20px/30px serif` parent, `29.33px` by `15px` against `43.23px` by `30px`.
`font-family: inherit; font-size: inherit`, a class rule and `!important` give
the same `15px`; longhands with values take
(`font-size:16px;line-height:20px;font-family:monospace` is `38.53px` by `20px`
in both), and `getComputedStyle(button)` says `monospace 16px/20px` in both.
The layout's user-agent sheet gives `button` `Arial 13.3333px/15px`, and
`inherit` does not replace it. Measured on 11 December 2026 on this pull
request's head and on `main`.

## Files

`src/css/StyleResolver.cpp` (`apply_declaration`: `font`, `font-family`,
`font-size`, `line-height` and the `inherit` keyword), `tests/suites/`

## Described in

CSS Cascading and Inheritance 4 §7.1 (the `inherit` keyword); CSS Fonts 4 §2.2
(the `font` shorthand);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the `button` host of the landing session's page, which asks for
`font: inherit`: it is wrong on `main` as here, and 1,324 of that host's 2,352
lines on the widened page differ from Chromium. Start from the tier the
declaration is given in the cascade, and from what `apply_declaration` does
with the keyword.
