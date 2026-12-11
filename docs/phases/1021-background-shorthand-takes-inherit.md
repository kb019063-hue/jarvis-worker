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
