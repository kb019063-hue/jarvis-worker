# `font: inherit` on a `button` is not applied by the layout: the user-agent font stays

**Done in Phase 1193** ([phase](../phases/1193-inherited-font-values.md),
[finding](../findings/1193-inherited-font-values.md)): explicit inherited
font values now replace the layout's lower-tier user-agent font. The focused
suite checks shorthand and longhands, order, importance and unitless line-height.
The phase records unrelated remaining shorthand and input-sizing limitations.

**Also done in Phase 1213** ([phase](../phases/1213-font-wide-keywords.md),
[finding](../findings/1213-font-wide-keywords.md)): layout applies
`font:initial` and `font:revert` to the implemented longhands, restoring UA
values or inheritance as appropriate. The phase records browser controls.

**Still open:** other font subproperties and `revert-layer` cascade semantics
are not fully implemented, and the independent computed-style cascade does
not consistently reflect the UA font. Input sizing, button baselines and
inline rectangle line-height differences are separate layout gaps.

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
