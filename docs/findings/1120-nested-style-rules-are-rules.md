# Finding 1120 — a nested style rule was read as the declarations of its parent

A style rule written inside a style rule is a rule of its own under CSS Nesting,
selecting within the rule that holds it. Here it was not: the block was read as
the parent's declarations. Two parsers read rule blocks in this engine, the one
that lays out the page (`src/css/CssParser.cpp`) and the one that answers
`getComputedStyle` and `cssRules` (`src/js/DomStyleBindings.cpp`), and both had
the gap. The layout parser's result was measured directly:
`.p { width:40px; height:40px; .c { width:10px; height:10px; background:red } }`
painted `DrawRect [0, 0, 40, 10]` red for `.p` and no rectangle for `.c`.

With nested rules split out, the nested page paints the same as the flat page
for every shape tested (bare, `&.r`, `.c &`, selector list, declaration after a
nested rule, deeper nesting). The script-facing cascade reported `min-width`
and `max-width` as `auto` and `none` for a nested child whose layout was already
`50px` and `90px` in a flat rule: layout and script had to be fixed together.

The script-facing parser also put each nested rule into the sheet's `cssRules`,
which moved the sheet's indexes, and it put declarations written after a nested
rule into the parent's `style`. Both are fixed: nested rules are kept in the rule
that holds them, and `style` holds only declarations before the first nested
rule, while the cascade still applies the later ones to the parent. A `--x:
{ a: b }` written after leading white space is now read as a declaration.
Lander's probe (`nest`) counted the sheet's rules on `main` and with this change:
they agree on every sheet tried, and the widths that the nested rules set now
match the flat rules.

**Still open, measured.**
- An at-rule nested in a style rule is dropped with its block. `.p { width:40px;
  height:40px; @media (min-width: 1px) { .c { … red } } }` paints no child. A
  nested `@media { background: blue }` on `.p` paints no blue. `@supports` and
  `@container` nested the same way paint nothing.
- A custom property whose value holds braces, `.p { --x: { a: b }; width:40px;
  height:40px; background: blue }`, paints no rectangle in the layout parser
  (`--dump-paint`: 0 DrawRect), while `getComputedStyle` reports `width` `800px`
  and `background-color` `rgb(0, 0, 255)`. This also happens on a rule with no
  nesting, so it predates this phase. It is a separate task.
