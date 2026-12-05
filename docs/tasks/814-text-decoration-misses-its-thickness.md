# `text-decoration` sets three longhands where both references set four

**`text-decoration` sets three longhands where both references set four** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md),
[finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 814 built the
declaration-API differential — one script of operations on `element.style`, run by this engine, by
jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where the two references agree — and
this is one of the four causes it found behind the 69 answers both references refuse. Nothing is
fixed yet.

`text-decoration` expands to `-line`, `-style` and `-color` here (the table at
`src/js/DomStyleBindings.cpp:1406`) and to those three plus `text-decoration-thickness` in jsdom 31
and Chromium 158. Three answers of Phase 814's differential, and the property is not unknown to
this engine: `text-decoration-thickness` is in the known-property list at line 94 and reads back
correctly when it is written on its own. What is missing is one row of the shorthand's table.

**Still open:** The row, with its reset value and its place in the shorthand's serialisation, and a check
that the shorthand's own serialisation does not then write a thickness nobody set (Phase 806's
cause 8 is the same shorthand expanding too far in the computed style — the two have to agree).

## Files

`src/js/DomStyleBindings.cpp` (`text-decoration` table at 1406 and 3538, the shorthand's
serialisation at 1553), `tests/computed/style-ledger.txt`

## Described in

CSS Text Decoration 3 §2, `docs/findings/814-what-a-style-declaration-does.md` (cause 4),
`docs/findings/806-what-three-implementations-answer.md` (cause 8)

## Note

Phase 806 already has a row for `text-decoration` expanding too far when it is *read*;
this is the other end of the same property, and one fix may close both.
