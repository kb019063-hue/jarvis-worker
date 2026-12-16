# What is no image is no declaration

A style object does not record what a script wrote to it. It records the
declarations the grammar accepted, and every door reads that record: the
accessor, `getPropertyValue`, `cssText`, the computed value, a copy made from
a text, a rule's own text. So a value the grammar refuses writes nothing —
the property keeps what it held before, and `bogus` is nowhere to be found
afterwards, not as a value and not as a name in `cssText`.

`mask-image` was the door that had no grammar in this engine. Every value was
`ValueKind::Any`'s: `style.maskImage = 'bogus'` wrote it, `style.maskImage`
read it back, and `cssText` said `mask-image: bogus;`. Chromium 158 refuses
`bogus`, `20px`, `red`, `no-repeat`, `"a.png"`, `linear-gradient()` and
`none, bogus`, and answers `none` — or whatever was there — from every door.

The refusal is not a repair of the value. `mask-image` is `<mask-reference>#`
(CSS Masking 1 §7.10): one layer per top-level comma, and each layer `none` or
an `<image>` — `url()`, a gradient, `image-set()`. A list with one good layer
and one bad one is refused whole, as every comma-separated list in CSS is:
`none, bogus` writes nothing at all rather than `none`. A `url()` with nothing
in it is a reference all the same (Chromium reads it `url("")`); a gradient
with no arguments is no image.

The other longhand of the shorthand, `mask-repeat`, already had its grammar
and refused `bogus` before this phase. That is what makes the pair worth
writing down: the two longhands of one shorthand are refused by the same
rule, one because its keywords were listed and one because nothing was.

What the refusal touches is the block, and the block is what `mask` reads. Since
Phase 1100 the shorthand is assembled from its longhands, so a `bogus` kept in
one of them did not merely sit there: it made the shorthand unreadable.
`mask = 'linear-gradient(red, blue) round'; maskImage = 'bogus'` read `mask` as
`"bogus"` before Phase 1100 — the text, whatever its longhands held — and as
`""` after it. Chromium answers `linear-gradient(red, blue) round` either way,
because `bogus` never entered the longhand. The refusal is thus not only about
the line a script asks; it is what keeps the shorthand from losing its own.

`!important` is the same record. `setProperty('mask-image', 'bogus',
'important')` leaves no priority behind, because a priority belongs to a
declaration and there is no declaration; Chromium answers `""` for
`getPropertyPriority('mask-image')` and `0` for `length`, and so does this.

What is refused here is a value's grammar, not its tokens. `url(var(--x))` is
kept by this engine and refused by Chromium 158, and the reason is one step
earlier than any grammar: an unquoted `url(` token may not hold a `(` or a
space, so `url(var(--x))` and `url(a b)` are bad-url tokens and the
declaration is invalid before `mask-image` is asked (`url("a(b)")` is kept,
`url(a\ b)` is read `url("a b")`). This engine does not lex url tokens; that
question is wider than this property and is nobody's row yet.

The one value not checked is the one CSS Variables 1 §3 takes out of the
grammar's hands: a value with a `var()` anywhere is not a value until
computed-value time, so `bogus var(--x)` is kept — as written, not
canonicalized — and computes to nothing later. Chromium keeps it, and a check
that refused it would be wrong in the other direction: `var(--x), none` is a
list a page may legitimately build. `url(var(--x))` is the exception a parser
makes: `url()` has no var() to substitute before it is a token, and Chromium
refuses it.

The same shape, from the other side, is Phase 1134's: a name that stands for a
property is one property under two names, and what one name writes the other
reads. Here it is a value that stands for nothing — and it stands for nothing
through every name of the property, which is why the check sits in
`normalize_value` where the declaration is parsed and not beside one accessor.
