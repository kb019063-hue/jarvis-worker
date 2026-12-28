# A logical inset moves no box, and loses to a physical one written before it

Phase 789 gave `top`, `right`, `bottom` and `left` the computed value of a
logical inset. Tried on 7 December 2026 by the landing session, `main` at
`966c74d`: eight boxes, the computed values against jsdom 31 and the place of
each box against the standard. Six of the eight compute as jsdom. Three things
were open.

**Layout reads none of the logical insets.** The computed value is right and
the box does not move:

| the box | `getComputedStyle` | the box is at | by the standard |
| :--- | :--- | :--- | :--- |
| `position:relative; inset-block-start:7px; inset-inline-start:3px` | `top: 7px; left: 3px` | 8, 8 | 11, 15 |
| `position:relative; inset-block:3px 4px; inset-inline:5px 6px` | `top: 3px; right: 6px; bottom: 4px; left: 5px` | 8, 98 | 13, 101 |
| `position:absolute; inset-inline-end:10px; inset-block-end:5px` in a relative block 40px high | `right: 10px; bottom: 5px` | 8, 58 | 732, 83 |
| `position:relative; inset:5px 6px 7px 8px`, for comparison | `top: 5px; … left: 8px` | 16, 33 | 16, 33 |

**A logical inset written after its physical partner loses.**
`top: 9px; inset-block-start: 2px` computes `top: 9px`, and jsdom says `2px`:
the two name one value, and the later declaration wins (CSS Logical
Properties 1, the logical property groups). The other order,
`inset-block-start: 2px; top: 9px`, is right. Phase 789 maps "when the
physical counterpart has no declaration".

**A vertical writing mode is not mapped.**
`writing-mode: vertical-rl; inset-block-start: 7px; inset-inline-start: 3px`
computes `right: 7px; top: 3px` in jsdom and all four `auto` here. Phase 789
says `horizontal-tb` only.

**Done in Phase 917** ([phase](../phases/917-logical-insets-move-the-box.md),
[finding](../findings/917-a-logical-inset-was-computed-and-never-moved.md)):
all three. The four logical inset longhands and the `inset-block`/
`inset-inline` shorthands map to the physical side their writing mode and
direction name — settled before the block's declarations are applied — and
write the same fields `top`/`right`/`bottom`/`left` always wrote, in cascade
order, so layout moves the box and the later spelling of the pair wins
without the read path having to be asked. `computed_longhand` takes the
margins' rule of Phase 809 (the entry applied last answers both names) and
carries it into every writing mode. `make suite
SUITE=tests/suites/917-logical-insets-move-the-box.cpp` → `1 suite(s)
passed`; with both halves of the fix mutated out it ends on signal 6 at its
first computed assertion.

**Still open:** what the row's measurements did not ask — the engine lays
every writing mode as horizontal (the `vertical-rl` box moves as the
references move it, its text does not turn: the writing-mode row, not this
one); a percentage or `calc()` through a logical spelling reaches the same
fields the physical one writes and no reference measured it; and logical
`margin-*`/`padding-*` still do not reach layout at all, which wants its own
measurement before it wants a fix.

## Files

- `include/litebird/css/StyleResolver.hpp`: the `writing_mode` member.
- `src/css/StyleResolver.cpp`: `inset_physical_side`, the logical inset
  branch beside the physical one, `writing-mode` in `apply_longhand`,
  `expand_shorthand`'s `inset-block`/`inset-inline`, the box-length list,
  the pre-settlement of `writing-mode`/`direction` in `resolve_style`, the
  parent copy, `inherited_only`, `hash()` and `all_longhands`.
- `src/js/DomStyleBindings.cpp`: `inset_partner` and the cascade-order
  block in `computed_longhand`.
- `tests/suites/917-logical-insets-move-the-box.cpp`.

## Described in

- [A logical inset is also its physical one](781-a-logical-inset-is-also-its-physical-one.md),
  the task Phase 789 did.
- `docs/phases/789-logical-insets-compute-their-physical-partners.md`.

## Note

Found by the landing session's trial of #789. The original three were the
computed read (`781`/`789`), the cascade order and the writing mode; the
layout gap was invisible until something placed a box. The side table is
`margin_padding_partner`'s, without the prefix — Phase 809 wrote it once
for the margins and this phase needed it twice more.
