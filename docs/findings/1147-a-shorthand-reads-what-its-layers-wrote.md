# A shorthand reads what its layers wrote

A shorthand's declared read-back is not a second copy of the text that was
written. It is the longhands, put together again — and the putting-together
is where layered properties get interesting, because the longhands are lists
and the text is layers.

Write `background: url(x.png),url(y.png) red` and the engine stores seven
lists and a colour: `url("x.png"), url("y.png")`, `repeat, repeat`,
`scroll, scroll`, `0% 0%, 0% 0%`, `auto, auto`, `padding-box, padding-box`,
`border-box, border-box`, and `blue`. Chromium 158 and jsdom 31 agree on what
the declared `background` then reads — `url("x.png"), url("y.png") blue` —
and the shape of that answer is a rule, not a memory of the text: one layer
per image, the components that are not their initial value, position before
repeat, the colour riding the final layer. The rule is what survives an edit:
change the colour to `blue` and the layers do not move; write the longhands
one at a time and the declared read is empty, because no shorthand was
written, while the computed read composes just the same. A shorthand that
kept its written text could not do either.

The computed read is where the two references disagree, and the disagreement
is the one Phase 934 settled for a single layer: Chromium answers the full
form, each layer every component in its grammar's order —
`url("…/x.png") repeat scroll 0% 0% / auto padding-box border-box` — with the
colour prefixed to the last layer only, and always, even the transparent one;
jsdom writes a shorter form and loses the per-layer components. The full form
is the only answer that carries the layers, and it composes from nothing but
the longhands — a `background: red` on a style attribute computes the same
full form with `none` for its image, because the computed values are the same
however the colour was written.

`border-image` is the same finding with a grammar. Its longhands were always
stored; what the shorthand never did here was read back, and its grammar has
a shape a component dump does not: the slice, then `/ width / outset`, then
the repeat, the slash group written after the slice and the omitted width and
outset standing for `1` and `0`. Chromium 158's declared
`border-image: url(img.png) 30` is `url("img.png") 30 / 1 / 0 stretch` — the
initials filled in, the slashes always written — where jsdom writes the
shorter form. The computed read is the same composition from the computed
longhands, and an element with no declaration at all answers `none`, because
all five longhands are at their initials exactly then. The lesson of the
slash tail is the finding: the shorthand's read-back is its grammar's
serialization, and the grammar knows slots (`round space` is one value with
an axis word each, `30/10` is two tokens and a slash) that a list of stored
strings does not.

What a shorthand must not do is compose from nothing. Longhands written one
at a time give no declared shorthand in either reference — the shorthand was
never written — and an element with no declaration gives no composed text,
only the `none` the references answer. The rule that survives every case in
the graded table is: compose what was written, from the longhands it wrote,
in the grammar's shape; answer nothing where nothing was written.
