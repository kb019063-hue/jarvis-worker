# Phase 1021 — the `background` shorthand takes `inherit`

**Finding:** [`docs/findings/1021-the-background-shorthand-refused-inherit.md`](../findings/1021-the-background-shorthand-refused-inherit.md)

`background: inherit` was refused. The shorthand expander returned nothing for
it, so the child kept the initial value of every layer. The longhands
`background-image`, `background-position`, `background-size`,
`background-repeat` and `background-attachment` refused `inherit` in the same
way; Phase 942 fixed `background-clip` and `background-origin`.

Now the shorthand, given `inherit` as its whole value, copies every group it
sets from the parent, and each of those longhands copies its own group when
given `inherit`. `initial` and `unset` are unchanged.

The colour is the one exception to the pattern, and it is recorded as a gap.
`background-color: inherit` is left as it was: the cascade's copy is what makes
the `currentcolor` pairs in `css-color/` agree, and an explicit copy of the
resolved colour turned 17 of them into disagreements. The shorthand copies the
resolved colour, which is right for a parent colour that is not `currentcolor`.

Suite `tests/suites/1021-background-shorthand-inherit-takes-the-parents-layers.cpp`
checks each `inherit` page against the same page with the parent's values
written out, pixel by pixel, in inline and sheet form.

**Flat tree.** A summary of `details`, its content, and a light child of a
shadow host are assigned to a slot, which is their parent for inheritance, and
the slot has no background. `inherit` on such an element now keeps the initial
value, as the browser shows: see finding 1021, which records the measurements
and what is not covered.

**The rule, one step wider.** `inherit` takes the computed background of the
parent in the flat tree, whether or not that parent makes a box. Three changes:

- A child of a `display: contents` element takes that element's computed style.
  The layout builds those children against the grandparent's box, so the element
  is passed to the resolver as the flat parent (`resolve_style(..., flat_parent)`,
  read by `background_inherit_parent()`), through `t_flat_parent_style`.
- The fallback content of a `<slot>` takes the slot's computed style.
- A child of `marquee` or `object` takes the initial value: the browser assigns
  it to a slot of a shadow tree it makes itself, and that slot has no background.

The suite checks the `display: contents` case with and without a background of
its own, and the `marquee` and `object` children. The slot fallback needs a shadow
root built by script, which the suite's helper does not run; it was checked with a
page of its own (`inherit` against `none`, six cases of Lander's note, all equal).

