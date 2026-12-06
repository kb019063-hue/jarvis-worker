# A function left open at the end of a declaration list is refused

**A function left open at the end of a declaration list is refused** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phase 847 built the
declaration-list differential — the text a `style` attribute holds, read back as `cssText`, `length`,
the attribute, the declared value and the computed value by this engine, by jsdom 31.0.0's cssstyle
and by Chromium 158.0.0, graded only where the two references agree — and this is one of the six new
causes behind the 498 answers both references refuse. Nothing is fixed yet.

`color: rgb(1,2,3` with no closing parenthesis is `color: rgb(1, 2, 3);` to both references:
CSS Syntax 3 §4.3.9 consumes a function to the end of the input, and the component values it found
are the commas and the numbers, which is a valid `rgb()`. This engine drops the declaration — 44
answers of Phase 847's differential, and the same empty answer for `width: calc(` and `background:
url(`, which the references also accept as complete-enough functions.

**Still open:** The function consumer at EOF, in the tokeniser: a function token at the end of the input is
closed, and what it holds is the value. The three functions the corpus writes are one shape; the ones
it does not (`var(`, `min(`, `clamp(` with a missing argument) want a probe before they are claimed,
because "closed at EOF" and "closed with the wrong arguments" are different answers.

## Files

`src/css/CssParser.cpp` (the function consumer)

## Described in

CSS Syntax 3 §4.3.9 (consume a function), §9 (parse errors at EOF),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 3)

## Note

`color: rgb(1,2,3` is also a serialisation question — the references write the commas with
spaces — so a fix that only closes the function may move the answer without making it right.
