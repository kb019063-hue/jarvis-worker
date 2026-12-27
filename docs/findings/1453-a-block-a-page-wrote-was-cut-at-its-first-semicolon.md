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
level, so the declaration is dropped and `color: red` stands — `color: red;`
and a length of one at every door a page writes through, measured to agree
before and after. Inside a *sheet* rule the object model still differs: its rule door
reads `#r { top: {a; b}; color: red }` as a nested rule whose prelude `top:` ends
in a colon and serialises the rule as empty, where both references answer
`color: red;`. The cascade behind layout, which is the same text read by
`CssParser`, gets it right — the paragraph computes `rgb(255, 0, 0)`. That is
finding 1203's "the declaration written into a selector", and it stays open.

## Two cascades read the same attribute

The cut was not in one place. The engine has two cascades, and each has its
own parser of a declaration list: the object model's, which reads the attribute
through `parse_declarations` above, and the one behind layout, which wraps the
attribute as `* { … }` at `src/css/StyleResolver.cpp:8788` and hands it to
`CssParser::parse`. Fixing the first left the second answering the same
questions wrongly, and its answers are the ones a page sees:

| Written | jsdom 31 | Chromium 158 | Litebird, first patch |
|---|---|---|---|
| `style="--x: {a; b}; width: 25px"` | `25px` | `25px` | `784px` |
| `style="--x: {color: red; width: 30px}"` | `auto` | `784px` | `30px` |
| `#r { --x: {a; b}; width: 25px }` | `25px` | `25px` | `784px` |

A declaration was lost after a block and a declaration was applied from inside
one — the second parser's value loop tracked `paren_depth` and `bracket_depth`
and broke on a `{`, so the remainder of the block came back as new declarations.
This is the shape finding 1203 named ("the sheet's own parser and the cascade's
are two parsers, and the second is more permissive"), and the same file had
already been given the right helper for it: `declaration_end` counts `(`, `[`
and `{` together, and no caller asked it.

`CssParser::parse_declaration` now counts a `block_depth` beside the other two
and breaks on `;` or `}` at zero of all three. Inside a rule an unmatched `{`
swallows the rule's closer, which is what tokenization does and what the
object model's shield already did, and no sheet depends on the old cut: the
1,246 suites, the four differentials, and the layout lane against Chromium all
stand. It is not a general repair of `CssParser`, and it
claims nothing about the brace with nothing open: in the wrapper that brace
closes a rule, and it still ends the value there. Measured, the answers agree
with the written door anyway — `--x: a} b; color: red` computes
`rgb(255, 0, 0)`, `--x` empty, and `--x: a} b; margin-top: var(--x)` computes
`0px`, as both references answer all three.

## What this does not close

Two doors still answer differently, both measured on jsdom 31.0.0 and
Chromium 158.0.0 while this was written.

*The object model's rule door.* `#r { top: {a; b}; color: red }` is a
declaration whose value opens with a brace, and the scanner that splits a
rule's block reads `top:` as a selector and the block as a nested rule: the
rule's `cssText` comes back empty here, where jsdom 31 and Chromium 158 both
answer `color: red;`. The layout read of that same rule agrees with both — the
paragraph computes `rgb(255, 0, 0)` — so the divergence is in what the object
model says the rule holds, and it is finding 1203's "the declaration written
into a selector".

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
