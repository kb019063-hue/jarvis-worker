# `text-rendering` and `quotes` are echoed as written, not serialised

**`text-rendering` and `quotes` are echoed as written, not serialised** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

`text-rendering: geometricPrecision` reads back `geometricPrecision` where jsdom 31 and
Chromium 158 both read `geometricprecision`, and `quotes: '«' '»'` reads back with the single quotes
the source used where both write `"«" "»"`. CSSOM §6.2: a keyword is serialised as its canonical,
lower-case form, and a `<string>` with double quotes around it (and any double quote inside escaped).
Twelve answers of Phase 806's differential, and the shape is one: the value is stored as the text
that was written and never given a canonical form.

**Still open:** Canonicalisation for these two kinds of value where every other kind has it — a keyword list
and a string — and the inventory of which properties the engine still echoes. The lane can say how
many answers the shape reaches; it cannot say which properties are affected beyond the two its
vocabulary asks (`text-rendering` and `quotes`; the rest of the keyword tables agree).

## Files

`src/js/DomStyleBindings.cpp` (`normalize_value()`, the keyword tables),
`src/css/CssParser.cpp` (string tokens)

## Described in

CSSOM §6.2, CSS Text 3 §7 (`text-rendering` is SVG 2 §11.4's property),
`docs/findings/806-what-three-implementations-answer.md` (cause 5)

## Note

`quotes` reaches the child by inheritance and the parent answers the same way, so a fix
has to survive the inherited path too: Phase 806 graded it on both.
