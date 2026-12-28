# An escape decodes to what it spells, except where the spelling is not an identifier

**Finding 993.** Phase 944 decoded every escape in a declaration. CSS Syntax 3
§4.3.8 does that for an identifier, and the answer for an identifier that begins
with a digit is not the same as for a plain one: `\31 px` is the identifier
`1px`, which a length cannot be, and `\31 23` is an identifier, which
`animation-name` keeps as written. Chromium 158 keeps the escape in both, and
drops a value that is invalid once the escape is kept.

Three other rules come from the same section. A backslash that ends the text
or is followed by a newline is not an escape (§4.3.7), so the value or the name
it ends is invalid. A colon that a backslash escapes is part of the name. And a
custom property's value is not an identifier at all (CSS Variables 1 §2), so its
source is kept.

## Where the rule lives

Within `css_decode_escapes` (the one decoder), the digit rule is one check on
the decoded character, applied only where a token starts, so that `a\31`
(which spells `a1`, a plain identifier) still decodes. The colon and the
custom-value rules are the callers' (`parse_declarations`, `set_value`, and the
stylesheet parser), each of which already tests for a grid property.

## What is still open

Nothing in task 957. The grid properties still keep their source, as Phase 944
set them.
