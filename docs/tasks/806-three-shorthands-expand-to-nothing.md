# `transition`, `place-items` and `background` expand to nothing when they are read back

**`transition`, `place-items` and `background` expand to nothing when they are read back** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

A shorthand sets every longhand it covers, and `getComputedStyle` has to be able to read
those longhands back. This engine expands `place-items` (CSS Box Alignment 3 §6) and
`transition-property` (CSS Transitions 1 §2.4) in `src/css/StyleResolver.cpp` for a stylesheet, but
the read-back path — `resolved()` in `src/js/DomStyleBindings.cpp` — decomposes only the shorthands
in its own table, and these three are not in it. `transition: opacity 1s` leaves both
`transition-property` and `transition-duration` as the empty string (their initial values read back
as nothing at all), `place-items: center` leaves `align-items` and `justify-items` empty, and
`background: #123456` leaves `background-repeat` empty where both references read `repeat`. 33
answers of Phase 806's differential, both references agreeing on every one.

**Still open:** The decomposition in the read-back path: either `resolved()` consults the resolver's
expansion, or the shorthand's longhands are computed at declaration time and stored as such. The
second is what the references do and what makes `el.style` and the computed style agree; the first
is smaller.

## Files

`src/js/DomStyleBindings.cpp` (`resolved()`, the shorthand table),
`src/css/StyleResolver.cpp` (`place-items` at 4072, `transition-property` at 4906)

## Described in

CSS Transitions 1 §2.4, CSS Box Alignment 3 §6, CSS Backgrounds 3 §2.3,
`docs/findings/806-what-three-implementations-answer.md` (cause 2)

## Note

The three are graded separately — `transition-duration`, `align-items` and
`background-repeat` are three different rows of the ledger — so a fix to one leaves the other two
failing, which is what the ledger is for.
