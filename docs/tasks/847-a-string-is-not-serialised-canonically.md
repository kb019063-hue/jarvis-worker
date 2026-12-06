# A string is not serialised canonically

**A string is not serialised canonically** since Phase 847 ([phase](docs/phases/847-a-declaration-list-parsed-and-serialised.md),
[finding](docs/findings/847-what-a-declaration-list-parses-to.md)): Phase 847 built the
declaration-list differential — the text a `style` attribute holds, read back as `cssText`, `length`,
the attribute, the declared value and the computed value by this engine, by jsdom 31.0.0's cssstyle
and by Chromium 158.0.0, graded only where the two references agree — and this is one of the six new
causes behind the 498 answers both references refuse. Nothing is fixed yet.

`content: "\22 x"` is `content: "\""x";` in both references — the escaped quote decoded and
then re-escaped for the serialisation — and `content: 'x'` is `content: "x";`, a single-quoted string
becoming a double-quoted one (CSSOM §6.2 serialises a string with double quotes, escaping any inside).
This engine keeps the source text in both cases. And `content: "unclosed`, a string closed by the end
of the list, is closed by both references (CSS Syntax 3 §4.3.4 makes EOF a parse error but still a
string token) and is left open here. Phase 847's differential found 129 answers of this shape.

**Still open:** The string token carrying its decoded value rather than its source text, and the serialiser
writing it back with the escapes it needs — the same defect reached from two ends, since a decoded
value that is never re-escaped is as wrong as a source text that is never decoded.

## Files

`src/css/CssParser.cpp` (string tokens), `src/js/DomStyleBindings.cpp` (the serialiser)

## Described in

CSS Syntax 3 §4.3.4 (consume a string token), CSSOM §6.2 (serialise a string),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 2)

## Note

Phase 814 already has a row for `quotes` being echoed as written (its cause 5, closed by
Phase 818 for the computed value); this is the same defect one layer down, where it is not a
serialisation of a computed value but of the declaration itself.
