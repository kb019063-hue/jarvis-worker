# Out of flow, a float is no float

A declaration is not a computed value. CSS 2.1 §9.7 says so of `float`
plainly: a box with `position: absolute` or `fixed` is out of flow, and "the
computed value of `float` is `none`". The page may write `float: left` beside
`position: absolute`, and every door that reads a declaration — `cssText`,
`style.getPropertyValue('float')`, the serialized rule — keeps saying `left`.
What the *computed* value says is `none`, and what the layout does is nothing
of the float's: the box is placed at its insets and the line beside it starts
where it would have started without it.

The engine had the declaration and not the rule. `float` was computed as
written, so `getComputedStyle` answered `left`, and `ComputedStyle::float_type`
kept `Left`, so `is_floated()` was true and the layout floated a box that was
already out of flow: in a block of 400px, a box at `left: 300px` with
`float: left` moved the word after it to x = 40, where Chromium 158 leaves it
at 0. It was so for an element, and for a `::before` — which is where Phase
1129 found it, giving 24 lines of the landing session's page `gp` a box that
then floated as the element did.

The rule has to be applied twice, and for one reason each time. The cascade
(`StyleResolver::resolve_style`) ends with the box's own `ComputedStyle`, and
`float_type` is what the layout asks; clearing it there is what stops the
floating. The read path (`computed_value` in the DOM bindings) answers from
the declarations, not from a `ComputedStyle`, and would go on saying `left`
however the cascade feels about it. Phase 940 had the same pair to mend for
`display` — an out-of-flow box is blockified — and this phase's place in
`resolve_style` is the block right after that one, because the two are the
same sentence of the same section.

The order matters, and only in one direction. Blockification asks
`is_floated()` for a box that is *not* out of flow, so the float is cleared
after it; an out-of-flow box is blockified by its position alone and loses
nothing. A generated box's cascade ends in `resolve_pseudo_element`, so the
clear is there too, for the same reason as its blockification.

What the rule does not touch is the declaration, and that is what keeps the
fix small: `float: left` stays in `cssText`, `style.getPropertyValue('float')`
stays `left`, and the rule's text is unchanged. A box that comes back into
flow — `position: static` written over the `absolute` — reads its float again,
`right` in the probe below, because nothing was removed from the cascade;
`float_type` is worked out again from the declarations, as every computed value
is.
