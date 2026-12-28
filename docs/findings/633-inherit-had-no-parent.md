# Finding 633 — `inherit` on the decoration longhands read no parent

Status: **resolved**. Phase 633, `docs/phases/633-text-decoration-inherit.md`.

## The finding

`text-decoration-line`, `-style`, `-color`, `-thickness` and the shorthand each
kept their initial value under `inherit`. The cascade set them from
`apply_longhand`, which had only the element's own style, so the parent's
value was not reachable. A child of an underlined parent that said `inherit`
painted nothing.

## Why nothing noticed

Undeclared, these longhands take their initial value, which is also what a
wrong `inherit` produces. The one case that differs is a child that explicitly
says `inherit`, and no test before Phase 633 declared that. The Phase 611 suite
checked the painted rectangles of the element's own declaration and never
looked at a child.

## The rule it breaks

CSS Cascade 4 §7.3: `inherit` takes the computed value of the parent for every
property, inherited or not. The decoration longhands are not inherited by
default, so `inherit` is the only way a child picks up its parent's line, and
it must work.

## The fix

The cascade now records its parent (`m_inherit_parent`) for the duration of a
resolve, the same way it records the em base. See the phase document, section 2.
