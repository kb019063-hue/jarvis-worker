# What a vendor prefix names

A vendor prefix on a property name is one of three things, and which one is
not guessable from the name. It is an alias for a base property — the value
is the base's and is checked as the base's grammar, and `cssText` writes the
base name. It is a property of its own that happens to be prefixed. Or it is
nothing at all, and every value is refused like an unknown property.

This engine treated the third class as the first: `-moz-appearance`,
`-moz-user-select` and `-webkit-overflow-scrolling` sat in
`known_properties()` because `el.style.MozAppearance` and its like looked
like accessors a page uses, and a write of them was stored. Both references
refuse every value of all three, and the camel accessor is an expando in
both — `d.style.MozAppearance = 'none'` reads `none` back and serialises
nothing. The second class was split in half: `-webkit-user-select` and
`-webkit-text-size-adjust` were kept prefixed where both references route
them (`cssText` says `user-select: text` and `text-size-adjust: auto`), and
the four `-webkit-border-*-radius` corners were refused outright where both
take them (`border-top-left-radius: 5px;`, one longhand). And the first
class's values were never checked: the routing sent `-webkit-box-shadow` to
`box-shadow`, and `box-shadow` had no grammar in `normalize_value`, so
`7px` was stored where both references refuse it — for the plain spelling
too.

The table, one row per prefix, measured in jsdom 31.0.0 and Chromium 158.0
(they agree on every entry but the two marked):

| Prefix name | What it names | Value grammar |
| --- | --- | --- |
| `-webkit-box-shadow` | `box-shadow` | `<shadow>#` (checked here; its written text is its own row) |
| `-webkit-border-radius` | `border-radius` | the four-corner grammar |
| `-webkit-border-top-left-radius` (and the other three corners) | the base corner | `<length>` |
| `-webkit-transform` | `transform` | (its grammar is its own row) |
| `-webkit-transition` and its four longhands | the base names | (ditto) |
| `-webkit-animation` and its eight longhands | the base names | (ditto) |
| `-webkit-appearance` | `appearance` | its keywords |
| `-webkit-user-select` | `user-select` | its keywords |
| `-webkit-text-size-adjust` | `text-size-adjust` | `auto \| none \| <percentage>` |
| `-webkit-text-fill-color` | itself | a colour |
| `-webkit-box-orient` | itself | `horizontal \| vertical \| inline-axis \| block-axis` |
| `-webkit-line-clamp` | itself | `none \| <integer ≥ 1>` |
| `-webkit-tap-highlight-color` | itself (jsdom refuses the name — only the refusals are agreed) | a colour |
| `-moz-appearance`, `-moz-user-select`, `-moz-box-shadow`, `-moz-border-radius`, `-ms-flex`, `-ms-transform`, `-webkit-overflow-scrolling`, `-webkit-margin-collapse`, `-webkit-border-{top,left,bottom,right}-radius` | nothing | — every value refused |
| `-webkit-user-modify` | (Chromium keeps it, jsdom refuses it — only `bogus`'s refusal is agreed) | — |

The shape that generalises: an alias is admitted only where it names a
property the engine has, and then the value is checked as that property's
grammar — the same check for either spelling, from one code path. A name
that names nothing is refused like an unknown property, however much it
looks like a property a page uses.

Kept open by the review that wrote this down, each its own row: a shadow's
written text (`0 0 2px red` comes back `red 0px 0px 2px` in both references
and echoed as written here); `transition`'s fifth longhand
`transition-behavior`; the computed value of a `-webkit-` property of its
own (`initial` computes to `horizontal` on `-webkit-box-orient`, and
`inline-axis` to `horizontal`); and the base grammars of transform,
transition and animation, where `transform: 7px` and friends are still
stored.
