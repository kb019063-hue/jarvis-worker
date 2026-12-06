# `display`'s inline-`*` keywords read `block` — **done in Phase 848**

**`display`'s inline-`*` keywords read `block`** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse.

CSS Display 3 §2 makes `display` two keywords, and the single-keyword values are
shorthands for a pair: `inline flex`, `inline grid` and `inline flow-root` are an outside `inline`
and an inside `flex`, `grid` and `flow-root`. All three read back `block` here, where jsdom 31 and
Chromium 158 read `inline-flex`, `inline-grid` and `inline-block`. Nine answers of Phase 806's
differential. The row guessed the read-back was at fault, "which has a single keyword to answer
with and picks the outside one"; Phase 848 measured it and found the declaration was never stored
at all, so `block` was the initial value.

**Done in Phase 848** ([phase 848](docs/phases/848-a-computed-display-is-the-pair.md),
[finding 848](docs/findings/848-the-display-that-was-never-stored.md)): the two-keyword value is
read back in full. Measuring it first found that the declaration had never been *stored* — the
keyword set had the legacy names only — so `block` was the initial value and not the outside
keyword. The fourteen pairs of CSS Display 3 §2 are now a grammar, `display_serialisation` maps a
computed pair onto its §2.7 name (`inline flex` → `inline-flex`, `block flow-root` → `flow-root`,
`block flow` → `block`), `block ruby` and `inline list-item` stay two keywords because no legacy
name exists for them, and `StyleResolver` lays the pair out as the box the legacy name reached.

**Still open, and not this row:** ruby generates no ruby boxes (the inside keyword is answered,
the outside half is laid out), and `flow-root` is a block because the engine models no
formatting-context boundary. The eight remaining `display` lines in the ledger are `all:`
declarations, which is cause 3 and another row.

## Files

`src/css/CssParser.cpp` (`css_keyword_value_is_valid`), `src/js/DomStyleBindings.cpp`
(`display_serialisation`, `computed_longhand`), `src/css/StyleResolver.cpp` (`display`),
`tests/computed/ledger.txt`

## Described in

CSS Display 3 §2 and §2.7,
`docs/findings/806-what-three-implementations-answer.md` (cause 7),
`docs/findings/848-the-display-that-was-never-stored.md`

## Note

`display: contents`, `list-item` and `table` all agree today and must keep agreeing: the
fix is in the serialisation of the pair, not in the keyword table. The suite asserts all three,
and two refereed nonsense values, because a keyword set that has stopped accepting anything is
what a "pairs are refused before, accepted after" test cannot see.
