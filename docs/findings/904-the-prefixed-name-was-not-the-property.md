# The compatibility name was not the property, so the clip it asked for was dropped

**Finding 904.** `-webkit-background-clip: text` is the name pages have written
for years, and every browser reads it as `background-clip`. This engine had two
halves of that and neither reached the cascade: an alias table in
`src/js/DomStyleBindings.cpp` that did not list this property, and no alias step
at all in `src/css/StyleResolver.cpp`, whose `apply_declaration` matches the
property name against the shorthands and the longhands as written.

So a `<style>` or `style=` declaration under the prefixed name matched nothing.
It was not refused — a declaration that names an unknown property is simply one
the cascade has no branch for — and `background-clip` kept its initial
`border-box`. On the recipe the prefix exists for, that is a visible failure:

```css
background: rgb(200, 0, 0);
-webkit-background-clip: text;
color: transparent;      /* the glyphs are the background's window */
```

Before: 35,000 red pixels, the whole 700×50 box, and no letters. After: 1,896
red pixels, the glyphs, and the box's corner unpainted — the same picture as the
plain name, to the byte.

**Why the alias table alone would not have been enough.** `webkit_aliases()` is
the declaration API's (`element.style`, a `style` attribute, `setProperty`);
the cascade that decides what a page looks like reads `CssDeclaration`s from the
stylesheet parser and never asked it. The fix therefore puts the canonical name
where the cascade decides — in `apply_declaration`, before `expand_shorthand` —
so the prefixed and the plain declaration are one property, and the later one
wins. A table entry alone would have made the script API answer while the page
still painted the box.

**The measurement that pinned it.** The task recorded the failure; the suite
this phase adds records the cure. It renders the no-clip control (35,000 red
pixels), the plain name (1,896) and the prefixed name (1,896), compares all
480,000 pixels of the last two, and checks that the corner is painted in the
control and bare in both clips. It also pins the cascade order in both
directions, the refusal of a value the grammar does not take, and the script
API's write, read, serialisation and computed answer. With the two source edits
stashed it fails at `!is_red(prefixed.get_pixel(2, 2))`.

**Seen and not fixed here** (both older than this change, both equal under the
two names): `@supports (background-clip: text)` is false because
`CssParser::supports_declaration`'s property list has neither name; and a
`background-clip` written beside a `background` shorthand reads an empty
computed value and serialises inside the shorthand. Neither is the prefixed
name's fault, and neither is widened by the alias.

Task: `docs/tasks/868-webkit-background-clip-text-is-not-read.md`. Phase:
`docs/phases/904-webkit-background-clip-is-the-plain-name.md`.
