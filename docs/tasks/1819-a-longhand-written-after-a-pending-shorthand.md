# A longhand written after a pending shorthand leaves an empty declaration block

**Found while measuring Phase 1819**
([phase](../phases/1819-a-pending-shorthand-lists-its-covered-longhands.md),
[finding](../findings/1819-only-one-pending-shorthand-was-listed.md)),
the phase that made a declaration whose value holds a `var()` list the
longhands its shorthand covers. Its 204-read browser trial pinned one shape it
deliberately did not claim, and this row is that shape.

On `main` `6fe8e8b6`, a `cssText` write of
`margin: var(--v); margin-top: 1px;` leaves this engine with `length` 0, no
`item()` names and an empty `cssText`, while `getPropertyValue('margin-top')`
still answers `1px`. jsdom 31.0.0 and Chromium 158.0.0 agree on all four of
the other answer and on the three reads the engine gets wrong:

| read | both references | here |
| :--- | :--- | :--- |
| `style.length` | `4` | `0` |
| `item(0..3)` | `margin-right,margin-bottom,margin-left,margin-top` | nothing |
| `style.cssText` | `margin-right: ; margin-bottom: ; margin-left: ; margin-top: 1px;` | `''` |

The same parse with the longhand **before** the pending shorthand
(`margin-top: 1px; margin: var(--v);`) already agrees at every read, as do a
pending shorthand duplicated by another pending shorthand, an `!important`
one, `setProperty`, a style attribute and a sheet rule. Phase 1819's
`tests/suites/1819-a-pending-shorthand-lists-its-covered-longhands.cpp` holds
those doors and leaves the three `longhand-after-*` reads out of its 196
pinned answers, because the defect is in the store a parse leaves and not in
`listed_count`/`listed_name`, which that phase changed.

**Still open:** make a later longhand of a pending shorthand remove the
whole-shorthand record without losing the declaration list, so the remaining
covered longhands and the written longhand are listed and serialised as the
two references do. Where the references split nothing is claimed: the
`!important` ordering and `background`/`mask` enumerations of Phase 1819's
trial stay recorded there, not here.

## Files

`src/js/DomStyleBindings.cpp` (`Block::set`, `set_while_parsing`,
`apply_declarations`), `docs/tasks/1256-duplicate-declarations-keep-their-first-index.md`,
`tests/suites/1819-a-pending-shorthand-lists-its-covered-longhands.cpp`

## Described in

CSS Variables 1 §3.1 (a value whose `var()` is not substituted yet stays as
written), CSSOM §6.6.1 (the declarations a CSSStyleDeclaration lists),
[Phase 1819](../phases/1819-a-pending-shorthand-lists-its-covered-longhands.md).

## Note

The reproduction needs only a style object, not a rendered page. Measure the
same shape at the cssText, style-attribute, `setProperty` and sheet-rule
doors against both references before changing `Block::set`: the enumeration
rule is already right, and a change that only moves `item()` names cannot mend
an empty `cssText`.
