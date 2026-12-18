# An alias is the property it names

A vendor-prefixed property name is not a second property that mirrors the
first, and treating it as one is how it goes wrong. It is the same property:
one entry in the table every door reads, and every door then answers the way
the plain name does — the style object's accessors, `getPropertyValue`,
`setProperty`, `removeProperty`, a declaration text, a style attribute, a
sheet's rule, the computed value.

`-webkit-mask` is `mask`, and `-webkit-mask-image` and `-webkit-mask-repeat`
are its two longhands here. Before Phase 1134 the engine knew none of the three
names: a write by them wrote nothing, a read answered `""`, and a removal by
them removed nothing. The landing session's page `mm` showed what the removal
means once `mask` sets its longhands (Phase 1100): `mask = …;
removeProperty('-webkit-mask')` left the shorthand and its longhands where
Chromium 158 has `cssText` `""` and both longhands empty — eight lines of the
page, on an element and on a rule, for two values.

The removal is the point, and it is why an alias is not a copy. The engine
reaches a property by one name, so `removeProperty('-webkit-mask')` *is*
`removeProperty('mask')`: the shorthand's removal, which takes its longhands
with it and drops the mark that says a `mask` was written. A second property
that answered reads would have had its own removal, its own longhands and its
own mark, and the eight lines would still be lost. The mark of Phase 1100 is
what makes this visible: before it, the longhands read empty after that
removal for the wrong reason — nothing had ever been set.

The same shape is Phase 962's, from the other end: a prefixed name is three
things — an alias for a base property, a property of its own that happens to
be prefixed, or nothing at all — and only the first is a table entry with no
code of its own. `-webkit-mask-mode` and `-webkit-mask-position` are names
Chromium has and this engine has not: they are the aliases of properties that
do not exist here yet (row 91), and adding them before their properties would
make the style object answer `in style` for a name that stands for nothing.

What the alias does not reach is `CSS.supports`, whose list of properties is
kept by hand (row 922): that is not this table's door, and the two answers
differ here — `CSS.supports('-webkit-mask', 'none')` is true in both, and the
parenthesised `'-webkit-mask: none'` form is the supports list's own gap.
