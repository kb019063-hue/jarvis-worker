# Finding 1721 — the url's brace was a block opener

**Phase 1721.** CSS Syntax 3 consumes an unquoted `url(` as one token:
after the `(` every character is the url's text until the matching `)`
(section 4.3.6), so a `{`, `[`, `(` or `;` inside it opens nothing and
ends nothing. Three of this engine's four declaration scans did not
know the token existed. Layout's `parse_declaration` counted the url's
`{` into its block depth, so the `;` that ends `--x: url(a{b);` sat at
depth 1 and the declaration ate the rest of the rule; `declaration_end`
did the same with its single shared depth and also sliced the CSSOM's
declarations wrong. The CSSOM's own `parse_declarations` kept a proper
bracket stack but pushed the url's `{` onto it, then read the url's `)`
as a closer that fit nothing — the declaration came out unmatched *and*
the stack never emptied, so the following declarations went into the
same dropped value. The sheet reader that carves rule bodies out of a
sheet pushed the same brace, and the rule's own `}` spent itself
closing the url's phantom block: everything after the rule inherited
the skew.

The tell that the token, not the brace, is the unit: `url(a(b)` is
kept whole by Chromium 158 — the declarations after it apply — because
the first `)` ends the token whatever stands inside it; and `myurl(a{b)`
and `url (a{b)` are lost whole there, because neither is the token.
Phase 1721 teaches all four scans that reading (an exact `url` ident
before the bracket, escapes as text), and `nested_rule_open_brace` and
`matching_close_brace` with it, so a nested block holding `url(a{b)` is
skipped or delimited as written. What it does not teach is the
serialiser: the bad-url token `url(a(b)` still reads back as its source
text here where Chromium serialises it to nothing — named open in the
task file.
