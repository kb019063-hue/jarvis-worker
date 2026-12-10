# Phase 933: `text-decoration` expands to four longhands, and the review of the row

Row 26 (`docs/tasks/814-text-decoration-misses-its-thickness.md`), the row
Phase 838's phase doc left open "for its own full review": the shorthand
sets three longhands where both references set four, with its reset value
and its place in the shorthand's serialisation to settle, and a check that
the serialisation writes no thickness nobody set.

## What the references answer

Every value below was measured in jsdom 31.0.0 and Chromium 158.0. The two
agree on each one, and this phase's suite pins the declaration side;
Phase 838's suite pins the computed side.

| written | both references read back |
| --- | --- |
| `text-decoration: underline` | `underline` — cssText `text-decoration: underline;`, four longhands, thickness `auto` |
| `text-decoration: underline 2px solid red` | `underline 2px red` (the initial `solid` is omitted) |
| `text-decoration: 2px underline`, `2px dotted red underline` | `underline 2px`, `underline 2px dotted red` |
| `text-decoration: overline underline line-through wavy` | `underline overline line-through wavy` |
| `text-decoration: underline solid currentcolor auto` | `underline` (a written initial component is still set, then omitted) |
| `text-decoration: underline 2.0px` | `underline 2px` |
| `text-decoration: none 2px` | `2px` (`none` takes the line slot and is the one initial part omitted) |
| `text-decoration: red`, `2px`, `wavy` | `red`, `2px`, `wavy` |
| `text-decoration: underline 3px` then `text-decoration: none` | `none`, every longhand reset |
| `text-decoration: underline 2px` then `text-decoration-color: red` | `underline 2px red` (written through to the shorthand's text) |
| `text-decoration: underline 2px red dotted` then `text-decoration-thickness: 3px` | `underline 3px dotted red` |
| `text-decoration: underline 3px !important` | cssText `text-decoration: underline 3px !important;`, value `underline 3px` |
| `text-decoration-line: underline; text-decoration-thickness: 2px` (longhands alone) | the longhands as written; `getPropertyValue('text-decoration')` empty; computed `underline 2px` |
| the four longhands written separately, in any order | cssText re-forms `text-decoration: underline 2px dotted red;`; `item()` keeps the written order |
| `text-decoration-line: line-through underline` | `underline line-through` — in cssText, the longhand read and the computed value |
| `text-decoration-line: blink line-through overline underline` | `underline overline line-through blink` |
| `text-decoration-line: spelling-error` / `grammar-error` | kept, alone |
| `text-decoration: grammar-error` | cssText `text-decoration: grammar-error;`, four longhands, computed `grammar-error` |
| `text-decoration: spelling-error 2px red`, `2px spelling-error` | `spelling-error 2px red`, `spelling-error 2px` |
| `spelling-error grammar-error`, `spelling-error underline`, `underline spelling-error`, `spelling-error none`, `spelling-error grammar-error 2px` | refused (nothing stored) in the longhand and the shorthand both |
| `underline 2px 3px`, `underline bogus`, `underline none`, `red blue`, `underline underline` | refused |

The shape of the rule the two agree on: the shorthand sets four longhands
and serialises in line, thickness, style, colour order, omitting initial
components and writing `none` when none is left; the line words carry one
canonical order (`underline overline line-through blink`), whatever order
they were written in, in the longhand as much as in the shorthand; and
`spelling-error` and `grammar-error` are alternatives to the line list,
each alone in the line slot, free to share the shorthand with the
thickness, style and colour slots.

## What the engine did, and what changed

Phase 838 had already fixed the expansion (four longhands, resets
including `auto`) and the computed serialisation, and healed the three
declaration-API length answers the row was filed on. This review found
what remained, all in the line longhand's own grammar:

- `src/js/DomStyleBindings.cpp`, `normalize_text_decoration_line`: the
  longhand echoed the lines in the written order where both references
  write the canonical order (`line-through underline` read back as
  written; it reads `underline line-through`). The longhand now sorts by
  the same order `canonical_decoration_lines` gives the shorthand — one
  order, the two paths.
- the same function took `spelling-error` and `grammar-error` beside any
  other line word (`spelling-error grammar-error`, `spelling-error
  underline` were stored where both references refuse the value whole).
  An error keyword now takes the line slot alone.
- the shorthand's `text-decoration` parser refused an error keyword
  anywhere (`text-decoration: grammar-error` was left unstyled where both
  references store four longhands). It now takes one in the line slot,
  alone there and free beside the other slots.

`tests/suites/837-a-value-the-grammar-does-not-take-is-not-stored.cpp`
pinned the written order (`overline underline` read back as written) and
follows the references now, on purpose. The row's own checks — the reset
value, the serialisation's order and omissions, and the shorthand writing
no thickness nobody set — are pinned in
`tests/suites/933-text-decoration-expands-to-four-longhands.cpp`, three
documents, the declaration side alongside 838's computed side.

Two questions the measurements exclude, with the two references disagreeing
on each: the longhand read of a component the shorthand left at its
initial value (Chromium answers `initial`, jsdom answers the initial
value), and the `cssText` left after `removeProperty` of one longhand of a
set shorthand (jsdom writes `solid`/`currentcolor`, Chromium writes
`initial`). The engine answers as jsdom does on both.

## What is left

Of this row: nothing. The style-API differential's remaining disagreement
debt is two neighbouring rows of the table: a vendor-prefixed property is
stored and its value never checked (`docs/tasks/814-a-vendor-prefix-gets-past-the-guard.md`),
and the `font` shorthand sets six longhands where both references set
nineteen (`docs/tasks/814-font-sets-six-longhands-not-nineteen.md`).

## Described in

CSS Text Decoration 3 §2 (`text-decoration` and its longhands), CSSOM
§6.6.1 (a value that does not parse is not added),
`docs/findings/814-what-a-style-declaration-does.md` (cause 4),
`docs/phases/838-text-decoration-computed-serialization.md`
