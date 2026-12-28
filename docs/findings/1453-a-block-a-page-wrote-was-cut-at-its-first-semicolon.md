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
before and after. Inside a *sheet* rule the same list met a third reading, because the door that
decides what a rule holds asks a different question first — is this item a
nested rule? — and it answered yes before it knew. That is the next section.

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
1,246 suites this branch ran before it took in `origin/main` — 1,268 after — the
four differentials, and the layout lane against Chromium all stand. It is not a general repair of `CssParser`, and it
claims nothing about the brace with nothing open: in the wrapper that brace
closes a rule, and it still ends the value there. Measured, the answers agree
with the written door anyway — `--x: a} b; color: red` computes
`rgb(255, 0, 0)`, `--x` empty, and `--x: a} b; margin-top: var(--x)` computes
`0px`, as both references answer all three.

## The nested rule that was never a rule

A rule's block is read by a scanner that asks, at every item, whether a `{`
opens a nested rule; when it does, everything after that item stops belonging
to the rule and becomes CSS Nesting's nested-declarations rule of its own. The
question was asked in the wrong order: the item was declared nested as soon as
a brace was found, and the prelude was resolved afterwards — and a prelude is
not always a selector.

Both references answer the same for these four, and this engine answered an
empty rule for the first three:

| `#r { … }` | jsdom 31 and Chromium 158 | Litebird, before |
|---|---|---|
| `top: {a; b}; color: red` | `color: red;` | `` |
| `.9x { color: red }; width: 5px` | `width: 5px;` | `` |
| `@nope { color: red }; color: blue` | `color: blue;` | `` |
| `color: green; .9x { color: red }; width: 5px` | `color: green; width: 5px;` | `color: green;` |
| `a:hover { color: red }; width: 5px` | `` | `` |

`top:` ends in a colon, and no selector ends in a colon: the item is a
declaration whose value is a block, invalid for `top`, and it is dropped with
its block. `.9x` is not a selector at all. An `@nope` is an at-rule this engine
knows nothing of, dropped with its block. None of the three is a nested item,
so the run that follows stays where it was written — and the fifth row is the
control that says when it must not: a prelude that *is* a selector really does
push the following run into a rule of its own.

The mark of a nested item is now set only once the item is one — after the
at-rule's name is known in `split_nested_style_rules`, and after
`SelectorList::parse` succeeds, with the same reorder in
`CssParser::parse_rule_body`, which is the second parser again reading the same
sheet text. What had been hidden is that the layout read was already right:
`#r { top: {a; b}; color: red }` computed `rgb(255, 0, 0)` before this, because
the run that went into a rule of its own carried the rule's own selectors and
matched anyway. The cascade was correct and the object model lied about what
the rule held — which is why no painted test and no differential of painted
answers ever caught it. Finding 1203's "the declaration written into a
selector" is the same cause named from the other side.

## What this does not close

Three doors still answer differently, all measured on jsdom 31.0.0 and
Chromium 158.0.0 while this was written.

*The nested rules a style rule holds.* `#e { a:hover { color: red }; width: 5px
}` is two rules in both references — the nested one and the nested-declarations
rule the trailing run became — and `cssRules.length` on the style rule answers
2 there and 0 here. The engine resolves the cascade correctly and simply does
not expose the objects; that is row 10's ledger, not this row's, and no answer
in this phase's suite depends on it.

*The value a `setProperty` is given.* `--x: a} b; color: red`,
`--x: {a}; color: red`, `--x: [a; b] }` and `--x: red /*c*/ !important` are all
refused by both references when passed as a value, and stored by this engine.
That is the value parser, not the list, and it is the same cause finding 1203
records for a semicolon inside a `var()` fallback: `--x: var(--y, 1px; 2px)` —
the references refuse the declaration, this engine keeps it, at the written
door and in a sheet alike. Both were closed in Phase 1514,
`docs/findings/1514-a-var-argument-list-was-stored-verbatim.md`, which found the
same refusal at the attribute, at a `cssText` write and in a `<style>` rule.

*Comments inside a custom value.* The references keep `--x: 1px/**/2px` and
`--x: { /*c*/ a: b }` verbatim; this engine strips the comment. That is
`docs/tasks/1315-comment-token-boundaries.md`.

Phase: `docs/phases/1453-a-block-a-page-wrote-keeps-its-semicolons.md`.
Task: `docs/tasks/847-a-declaration-list-parsed-and-serialised.md`.
