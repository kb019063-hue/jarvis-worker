# `all` resets nothing

**`all` resets nothing** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

CSS Cascade 5 §2: `all` sets every property it covers — everything but `direction` and
`unicode-bidi` — to the value the keyword names. In this engine it sets nothing that survives a
cascade: an element with `<style>#e { margin-top: 5px; color: #123456; display: flex }</style>` and
`style="all: initial"` still reads `margin-top: 5px`, `color: rgb(18, 52, 86)` and `display: flex`,
where both references read `0px`, `rgb(0, 0, 0)` and `inline`. `all: unset` and `all: inherit` are
the same: 20 answers of Phase 806's differential.

**Still open:** The keyword applied where the cascade's winner is decided, not in the read-back path: an
`all` declaration has to be expanded into one declaration per longhand while declarations are being
collected, or the winner has to be computed from it. `initial`, `unset` and `inherit` already work
one property at a time (Phase 806 measured all three through a single property and they agree), so
what is missing is the expansion, not the three values.

## Files

`src/css/StyleResolver.cpp` (the cascade), `src/js/DomStyleBindings.cpp`

## Described in

CSS Cascade 5 §2,
`docs/findings/806-what-three-implementations-answer.md` (cause 3)

## Note

The three keywords reach different rooms of the cascade — `inherit` and `unset` read the
parent, `initial` does not — so the expansion has to keep the keyword, and a fix that computes one
value for all three passes one of the nine answers.
