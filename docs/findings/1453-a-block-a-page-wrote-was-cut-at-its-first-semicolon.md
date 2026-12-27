# A block a page wrote was cut at its first semicolon

**Finding 1453.** `style="--x: { a: b; c: d }"` was not one declaration. The
attribute read back whole — it is an attribute — but `cssText` answered
`--x: { a: b;`, `getPropertyValue('--x')` answered `{ a: b`, the count was one
where the list held one, and `c: d }` went with the text after it:
`style="--x: { a: b; c: d }; color: red"` was read as three declarations, the
second a `c` that names nothing. jsdom 31.0.0 and Chromium 158.0.0 both answer
`--x: { a: b; c: d };` and `{ a: b; c: d }`, and both count one.

The sentence CSS Syntax 3 §5.4.2 uses to say why is the definition of
*consume a declaration*: a semicolon ends the list item "at node top-level",
and top-level means "not inside a block, a function, or a list of any kind" —
the same nest level §5.3.7 gives to `(`, `[` and `{` together. A semicolon
inside `{ }` is a token of the value. The rule the parser applies to
`--x: f(a; b)` — which this engine already kept whole — is the rule for
`--x: {a; b}`, and a declaration list does not become a different list because
the page wrote it into a `style` attribute rather than into a `<style>`.

The engine knew this. `parse_declarations` has had a `block_shield` argument
all along, and the sheet's own read of a block passes it: the scanner that
finds a rule's declarations turns `{` and `[` on, because `--x: { a: b }` in a
sheet must not be mistaken for the start of a nested style rule, and the
guard `nested_rule_open_brace` knows that a prelude ending in `:` before a
custom name is a declaration and not a selector. What was missing was the
doors on the other side. `apply_declarations` — which is the `style` attribute
of an element, a `cssText` write on any `CSSStyleDeclaration`, and
`setInlineCSSStyleDeclaration` — called `parse_declarations` with the default
`false`, as did the cascade's own read of the attribute. One function, two
nest levels, depending on who asked.

## The one answer that is not the same at both doors

A `}` with nothing open. Inside a rule the character is the rule's own closer:
`#r { --x: a} b; color: red }` ends the declaration holding `--x: a`, and both
references serialise the rule as `--x: a;`. In a list a page wrote there is no
rule for the brace to close, so the token stream is the parse error that
§5.4.4 hands back to the list, the declaration is dropped, and the rest of the
list is read: `--x: a} b; color: red` answers `color: red;` in both references,
one declaration, `--x` empty. Reusing the sheet's `block_shield` for the
written door would have kept `--x: a` there and answered two declarations,
which is neither reference. The fix therefore turns on the nest level *and*
changes what an unmatched closer means, with `inline_list` a separate argument
rather than a second meaning of the first.

`top: {a; b}; color: red` is the same question from the other side. A brace
opening a non-custom property's value is a parse error whatever the nest
level, so the declaration is dropped and `color: red` stands — three answers
of `color: red;` and a length of one at both written doors, measured to agree
before and after. Inside a sheet rule it does not: the scanner reads
`#r { top: {a; b}; color: red }` as a nested rule whose prelude `top:` ends in
a colon, which is finding 1203's "the declaration written into a selector",
and that remains open.

## What this does not close

Three doors still answer differently, all measured on jsdom 31.0.0 and
Chromium 158.0.0 while this was written.

*The parser behind layout.* `src/css/StyleResolver.cpp:8788` wraps the
attribute as `* { … }` and hands it to `CssParser::parse`, whose value scan
tracks `paren_depth` and `bracket_depth` but treats a `{` as the end of the
value. So `style="--x: {color: red; width: 30px}"` applies `width: 30px` —
`getComputedStyle(e).width` answers `30px` and the box is 30 px wide — where
Chromium answers the paragraph's own `784px` and jsdom `auto`; and
`style="--x: {a; b}; width: 25px"` loses the `width: 25px` the two references
apply. This is not a regression from this phase: both answers measured
identically on the parent `625bc86c4`, and the CSSOM doors this phase fixed
are the doors the lane grades. The two references agree on the answers, so the
lane will be able to grade them as soon as that parser reads the list at the
same nest level.

*The value a `setProperty` is given.* `--x: a} b; color: red`,
`--x: {a}; color: red`, `--x: [a; b] }` and `--x: red /*c*/ !important` are all
refused by both references when passed as a value, and stored by this engine.
That is the value parser, not the list, and it is the same cause finding 1203
records for a semicolon inside a `var()` fallback: `--x: var(--y, 1px; 2px)` —
the references refuse the declaration, this engine keeps it, at the written
door and in a sheet alike.

*Comments inside a custom value.* The references keep `--x: 1px/**/2px` and
`--x: { /*c*/ a: b }` verbatim; this engine strips the comment. That is
`docs/tasks/1315-comment-token-boundaries.md`.

Phase: `docs/phases/1453-a-block-a-page-wrote-keeps-its-semicolons.md`.
Task: `docs/tasks/847-a-declaration-list-parsed-and-serialised.md`.
