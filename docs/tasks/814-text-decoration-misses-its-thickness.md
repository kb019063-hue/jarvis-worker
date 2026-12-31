# `text-decoration` sets three longhands where both references set four

**`text-decoration` sets three longhands where both references set four** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md),
[finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 814 built the
declaration-API differential — one script of operations on `element.style`, run by this engine, by
jsdom 31.0.0's cssstyle and by Chromium 158.0.0, graded only where the two references agree — and
this is one of the four causes it found behind the 69 answers both references refuse.

**Done in Phase 838 and closed by the review of
[Phase 933](../phases/933-text-decoration-expands-to-four-longhands.md)
([finding](../findings/933-one-canonical-line-order-in-two-paths.md)).** Phase 838 made the
inline and computed expansion set all four longhands (the reset values are `auto`, `solid` and
`currentcolor`) and serialise the shorthand in line, thickness, style, colour order, omitting
initial components and writing no thickness nobody set — and left this row open for its own full
review. The review measured jsdom 31.0.0 and Chromium 158.0 on the whole shorthand story —
expansion, resets, serialisation order and omissions, write-through of a later longhand,
`removeProperty`, `!important`, `item()`, the values the grammar refuses — and fixed what it
found: the line longhand echoed the written word order where both references write the canonical
`underline overline line-through blink`; `spelling-error` and `grammar-error` were accepted beside
other line words where both references refuse the value; and the shorthand refused an error
keyword alone where both references take one. The row's own checks are pinned in
`tests/suites/933-text-decoration-expands-to-four-longhands.cpp` (the declaration side) beside
`tests/suites/838-text-decoration-computes-its-shortest-shorthand.cpp` (the computed side).

**Still open:** nothing of this row. The declaration-API differential's remaining disagreement debt
is two neighbouring rows: `docs/tasks/814-a-vendor-prefix-gets-past-the-guard.md` and
`docs/tasks/814-font-sets-six-longhands-not-nineteen.md`.

## Files

`src/js/DomStyleBindings.cpp` (`text-decoration`'s shorthand table and its serialisation;
`normalize_text_decoration_line`), `tests/computed/style-ledger.txt` (Phase 838 removed the row's
three lines as they began to agree)

## Described in

CSS Text Decoration 3 §2, `docs/findings/814-what-a-style-declaration-does.md` (cause 4),
`docs/findings/806-what-three-implementations-answer.md` (cause 8),
[Phase 933](../phases/933-text-decoration-expands-to-four-longhands.md)
