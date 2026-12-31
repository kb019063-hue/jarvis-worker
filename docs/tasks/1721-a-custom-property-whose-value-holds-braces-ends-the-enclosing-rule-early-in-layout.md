# A custom property whose value holds braces ends the enclosing rule early in layout

A declaration value may hold a `{...}` block whole
(`--x: { a: b };` — CSS Syntax 3 section 5.4.2 ends a declaration at a
semicolon at the top level, and a block is one component value from the
declaration's own point of view). Phase 1453 (finding 1453) gave both
parsers that reading for the balanced block. What neither layout's
`parse_declaration` nor the script-facing scans read whole was a brace
inside an unquoted `url(` token — `--x: url(a{b); width: 40px` — and an
escaped brace, `--x: \{; width: 40px`. Inside `url(`s parentheses every
character but `)` is the token's text (CSS Syntax 3 section 4.3.6), so
Chromium 158 keeps the rule and the declarations after it; here the `{`
was counted as a block opener, no `;` ever ended the declaration, and
the rest of the rule — in the sheet reader, the rules after it too —
was lost. The 1120 file recorded the balanced case as already fixed and
left this one to "its own task and pull request"; this is that task
(ROADMAP.md row 14 names it).

**Done in Phase 1721**
([phase](../phases/1721-a-custom-property-whose-value-holds-braces-keeps-its-rule.md),
[finding](../findings/1721-the-urls-brace-was-a-block-opener.md)): the
three value scans — layout's `parse_declaration` and `declaration_end`
in `src/css/CssParser.cpp`, `parse_declarations` and the sheet body
carve in `src/js/DomStyleBindings.cpp` — read an unquoted `url(` as one
token (its first `)` closes it; `(`, `[`, `{`, `}` and `;` inside are
text) and an escaped character as text. `nested_rule_open_brace` and
`matching_close_brace` take the same reading, so `\{` opens no nested
rule and a nested block holding `url(a{b)` is skipped whole as written.
Suite 1721 asks layout and the script cascade the same pages.

**Still open:** the readback of a bad-url value. `--x: url(a(b)` — the
inner `(` ends the token at the first `)` in Chromium, the declarations
after it live in both engines, but Chromium answers an empty
`getComputedStyle(el).getPropertyValue("--x")` (a bad-url token
serialises to nothing) where this engine answers the source text
`url(a(b)`. Holding the token model that distinction needs is a
serialiser's work, not a scanner's.

## Files

`src/css/CssParser.cpp` (`url_open_bracket`, `nested_rule_open_brace`,
`matching_close_brace`, `declaration_end`, `CssParser::parse_declaration`),
`src/js/DomStyleBindings.cpp` (`parse_declarations`, the sheet body carve
in `parse_stylesheet`'s rule loop).

## Described in

CSS Syntax 3 section 4.3.6 (consume a url token), section 5.4.2
(consume a declaration), section 5.3.7 (consume a list of declarations);
CSS Nesting 1 (a nested rule's block); ROADMAP.md row 14 (Selectors
level 4); `docs/tasks/1120-nested-at-rules-in-a-style-rule-are-dropped.md`
(the brace bug it left, in its own words).

## Note

Phase and finding are this task's pull request's number.
