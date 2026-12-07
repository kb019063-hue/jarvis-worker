# An empty value is not no value

The two gates that dropped `--x: ` were both written correctly for every
property that has a grammar: a declaration with nothing after the colon is
invalid, so the splitter would not push it and `normalize_value` would not
take it. The defect is entirely in the *order* of the questions. Both
gates asked "is the value empty?" while the name was already in hand and
one line away from saying that emptiness is allowed. CSS Variables 1 §2 is
the one property with no value grammar at all — any token sequence,
including none — so the name has to be asked first. A guard placed before
the branch it must not apply to is the same shape as a check that runs
before the type it is checking: right everywhere except the one case the
language deliberately makes an exception for, and the exception is the
whole row.

Two things made this one worth more than its twenty answers:

**A dropped declaration and an empty-valued one answer identically from
outside.** `length` 0 and `getPropertyValue` `''` are what a page sees both
when the declaration never existed and when it exists with the empty token
sequence. The tell was `cssText`: both references wrote `--x: ;` — a
serialisation that cannot come from a block that does not hold the entry —
so the disagreement named the layer that was wrong (the parser's refusal)
rather than the layer that merely showed it.

**One text, three entries, two gates.** The same `--x: ` reaches a block
from a style attribute, from a `cssText` write, and from a sheet's rule
loaded into its `CSSStyleDeclaration`. All three funnel through
`parse_declarations` (or its sheet twin) and then `normalize_value`, so
fixing either gate alone would have fixed exactly the entries that go
through it and left the others dropping — a fix in the sheet parser would
have fixed only the sheet. The probes in the phase write-up ask all three
on purpose.

And one measurement to keep straight: jsdom's raw
`getPropertyValue('--x')` for the empty value is a single space while
Chromium's is the empty string. The lane strips each answer's line before
comparing, so the three "agree" there — the agreement is a property of the
harness, not of the raw values. The spec's serialisation of an empty token
sequence is the empty string; that is what the suite pins, and the
divergence is recorded rather than smoothed over.
