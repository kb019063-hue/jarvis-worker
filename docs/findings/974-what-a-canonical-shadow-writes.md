# What a canonical shadow writes

**What a canonical shadow writes.** jsdom 31.0.0 and Chromium 158.0 were measured field by
field on `0 0 2px red` and sixty-nine further shapes — every colour spelling, length spelling,
`calc()` and `inset` position — eighteen of them through `setProperty`, `cssText`, the `style`
attribute and the camel accessor, the rest through `setProperty`. The two agree on every
graded field, and the shape they write is this:

**Per comma layer, one entry: the colour first, then the lengths in x, y, blur, spread order,
then `inset`.** A layer with no colour keeps none — no colour is invented. Layers are joined
with a comma and one space.

- **The colour is written back the way a colour is written back**: a named keyword and
  `transparent` stay the lowercase keyword (`RED` is `red`); everything else becomes
  `rgb(r, g, b)` or `rgba(r, g, b, a)` — `#f00`, `#ff0000`, `rgb(255,0,0)`, `RGB(255, 0, 0)`,
  `rgb( 255 , 0 , 0 )`, `hsl(0, 100%, 50%)` are all `rgb(255, 0, 0)`, `rgba(…, 1)` drops its
  alpha to `rgb()`, `hsla(…)` becomes `rgba()`, `50%` and `0.50` alpha are both `0.5`, and
  8-digit hex is its `rgba()`.
- **A length is written back the way a length is written back**: `0` is `0px`, `-0px` is
  `0px`, `2PX` is `2px`, `1.50px` is `1.5px`, `2em` and `2rem` keep their unit, and a
  `calc()` keeps its text — folding and sorting what folds (`calc(2px + 1px)` is
  `calc(3px)`, `calc(2px + 1em)` is `calc(1em + 2px)`) and keeping the text where it cannot
  fold. A `var()` anywhere in the value keeps the whole value as it was written.
- **`inset` comes last**, whatever its written position, and any case becomes `inset`.

The two disagree on three things, which are therefore not questions:

- the third length written `0`: jsdom drops it (`0 0 0 red` is `red 0px 0px`), Chromium keeps
  it (`red 0px 0px 0px`);
- `currentcolor` in a shadow: jsdom drops the token (`0px 0px 2px`), Chromium writes it first
  (`currentcolor 0px 0px 2px`);
- the computed value and `length` of one shadow (jsdom answers five longhands' worth,
  Chromium one).

The `style` attribute keeps the text a page wrote to the attribute itself in both references
and in this engine; it is the declarations written through a style object that give the
attribute its canonical text.

Measured for [Phase 974](../phases/974-a-shadow-is-written-back-as-a-canonical-shadow.md),
which gives the row `docs/tasks/962-a-shadows-value-keeps-its-written-text.md` this form.
