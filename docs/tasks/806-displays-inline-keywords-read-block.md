# `display`'s inline-`*` keywords read `block`

**`display`'s inline-`*` keywords read `block`** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

CSS Display 3 §2 makes `display` two keywords, and the single-keyword values are
shorthands for a pair: `inline flex`, `inline grid` and `inline flow-root` are an outside `inline`
and an inside `flex`, `grid` and `flow-root`. All three read back `block` here, where jsdom 31 and
Chromium 158 read `inline-flex`, `inline-grid` and `inline-block`. Nine answers of Phase 806's
differential. The engine knows the values — a layout of `inline flex` works — so what is wrong is the
read-back, which has a single keyword to answer with and picks the outside one.

**Still open:** The two-keyword value read back in full (`display: block flow`, `display: inline
flow-root` as `inline-block`, `display: block flow-root` as `block`), and the layout that consults
it. That the computed value is the pair's canonical serialisation and not the stored text is the
part to get right; the nine answers are the outside keyword, which is the easy half.

## Files

`src/js/DomStyleBindings.cpp` (`resolved()`, `display`), `src/css/StyleResolver.cpp`
(`display`)

## Described in

CSS Display 3 §2,
`docs/findings/806-what-three-implementations-answer.md` (cause 7)

## Note

`display: contents`, `list-item` and `table` all agree today and must keep agreeing: the
fix is in the serialisation of the pair, not in the keyword table.
