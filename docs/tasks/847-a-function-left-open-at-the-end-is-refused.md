# A function left open at the end of a declaration list is refused

**Done in Phase 865.** The consumer now closes a function at the end of the
input: `parse_func_call` accepts a `(` that is never closed and takes
everything after it as the argument list, so `color: rgb(1,2,3` reads back as
`color: rgb(1, 2, 3);` the way both references read it. See
[the phase](../phases/865-a-function-left-open-at-the-end-is-closed.md) and
[the finding](../findings/865-closed-at-the-end-is-not-closed-with-the-arguments.md).
The 44 answers of Phase 847's differential are off the declaration ledger.

The other ends of a list were measured before claiming them and needed no
change: `width: calc(` and `width: min(` are dropped by all three
implementations, `background: url(` becomes `url("")` in all three, and
`color: var(`, `color: min(`, `color: clamp(` with a missing argument are
refused as colors by all three — closed at the end is not closed with the
arguments, and only the color functions the corpus writes were wrong here.

**Still open:** the causes beside this one on the same ledger — an
unterminated string (`content: "unclosed`, cause 2, its own row),
`calc()` term order (cause 8), escapes, vendor prefixes, shorthands,
`!important`, empty custom properties. `color: color-mix(` left open is
kept as written by the references and serialised as the resolved `color()`
here; no corpus text asks about it.

## Files

`src/common/Color.cpp` (the function consumer every color value goes
through), with the Phase 865 suite as the check. The row originally named
`src/css/CssParser.cpp`; the style-attribute path does not enter it, and
both paths meet at `parse_func_call`.

## Described in

CSS Syntax 3 §4.3.9 (consume a function to EOF), §9 (parse errors at EOF),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 4)

## Note

`color: rgb(1,2,3` is also a serialisation question — the references write
the commas with spaces — and the serialiser was already canonical: closing
the function was the whole of it. The row's Files line said the tokeniser;
the answers said `Color.cpp`.
