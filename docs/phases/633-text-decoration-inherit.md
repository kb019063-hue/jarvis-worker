# Phase 633 — `inherit` takes the parent's text-decoration

Task: row 48 of the Open tasks table, the `inherit` clause of "All three
`text-decoration` lines are painted since Phase 217". Finding 633.

## 1. What was wrong

```html
<div style="text-decoration:underline">
  <span style="text-decoration-line:inherit">MM</span>
</div>
```

The span should paint the underline its parent has. Before this phase it painted
nothing. `apply_longhand` set `text-decoration-line` to its initial value when
given `inherit`, because the cascade has no parent in scope. The same held for
`text-decoration-style`, `-color`, `-thickness`, and the `text-decoration`
shorthand (for which `inherit` was a no-op for every longhand it covers).

Phase 611 recorded this as open, and its document said the cause was that the
cascade had no parent to read. That was true of `apply_longhand`, which takes a
`ComputedStyle&` and nothing else.

## 2. The change

`StyleResolver` now has a mutable `m_inherit_parent`, the style `inherit` takes
its value from. It is set for the duration of one `resolve_style` to the
`parent_style` argument, and for one `resolve_pseudo_element` to the element's
own style. A small scope guard restores the previous value on every return, since
`resolve_style` recurses through the ancestor chain. Outside a resolve, it is null
and `inherit` keeps the initial value as before.

This is the same pattern as `m_em_base`, which already gives the cascade the
font size of the element being resolved.

The four branches in `apply_longhand` that read it:

- `text-decoration-line`, `-style`, `-color` (set flag and colour, so an
  inherited `currentcolor` still resolves at paint time) and `-thickness` (kind
  and value) copy the parent's field.
- `text-decoration` copies all six through `copy_text_decoration_from`.

`initial`, `unset` and an undeclared longhand are unchanged. The decoration
longhands are not inherited, and `unset` on a non-inherited property is
`initial`.

## 3. Verification

- `tests/suites/633-text-decoration-inherit.cpp`. Each `inherit` case paints the
  same rectangles as the value written out directly, and is not empty. The cases
  are: the line alone, each longhand, the shorthand (`double red` at 5px), the
  parent's value rather than the grandparent's (overline under underline), and
  a chain with no decoration. The controls are an undeclared longhand, `initial`
  and `unset`. These take no inherited decoration.
- `make test`: 656 of 656 suites pass, this one included.
- Conformance, run after the change:
  - render reftests 71/72, the one known failure as before; 41/41
  - DOM 678/678
  - JS 1153/1158, unchanged
  - WPT: see the note in the pull request.
- Not run: `make asan` and `make deep` (CI's). The suite was not run against the
  reverted cascade.

## 4. What is still open

The rest of the row 48 list is unchanged:

- `text-underline-position` and `text-underline-offset` are not parsed.
- A decoration does not propagate from a block to its inline descendants. The
  span in section 1 gets its underline from its own `inherit`, not from the block.
- Adjacent fragments of one line still get separate rectangles.
- `wavy` is sampled, not drawn as a curve.
