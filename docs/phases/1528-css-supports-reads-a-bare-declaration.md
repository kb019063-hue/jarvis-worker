# `CSS.supports` reads a bare declaration

Phase 1528. `CSS.supports` has two forms, and the engine read half of one of
them. The two-argument form — `CSS.supports('color', 'red')` — reads a pair as
one declaration's text. The one-argument form took the whole argument as a
`<supports-condition>`, and CSS Conditional 3 §3 asks for exactly that *and*
then for a `<declaration>` when the text is not one. So the engine answered
`false` for every bare declaration a page wrote:

```js
CSS.supports('color: red')            // false, and true in Chromium 158
CSS.supports('(color: red)')          // true, the condition around it
CSS.supports('color', 'red')          // true, the two-argument form
```

That is the worst shape a feature test can have: a page that writes a rule and
then asks `CSS.supports` about it takes the branch the engine would not apply,
and the parenthesised spelling of the same question answers the opposite way.

## What changed

One door, in `src/js/DomWindowBindings.cpp`: the argument is read as a
condition, and when it is not one, as a declaration through the reader the
two-argument form already uses (`CssParser::supports_declaration_text`). Nothing
about the condition reader moved — every row of the parenthesised form answers
what it answered before, which is the point: the two spellings of one question
now agree.

## Measured

`tests/suites/1528-css-supports-reads-a-bare-declaration.cpp`, 69 rows, the
engine's answers for both halves:

- **A declaration is a property the engine knows and a value that parses**:
  `color: red` and `COLOR: red` are true, `colour: red`, `bogus: 1`,
  `color: nonsense`, `width: calc(1px + )` and `margin: 1px 2px 3px 4px 5px`
  are false.
- **One declaration and nothing else**: `color: red;`, `;color: red`,
  `color: red)` and `(color: red) extra` are false, where `color:red` and
  `color: red !important` are true.
- **A custom property is always a declaration**: `--x: whatever`, `--x:` and
  `--x: ` are true; `--x` and `--x` alone declare nothing.
- **A comment is not a token boundary the declaration fails on**:
  `margin: 1px/*c*/2px` and `color: red /*c*/` are true.
- **A `;` inside a string is content**: `content: "a;b"` is true.
- **The conditions are unchanged**: `(color: red)` true, `(color: nonsense)`
  false, `not (color: red)` false, `(color: red) and (width: 1px)` true,
  `(color: red` false.

## What is still open on this row

`text-decoration-skip-ink` is absent from the engine altogether, so
`CSS.supports('text-decoration-skip-ink', 'auto')` is false here and true in
Chromium 158 — that is the property, not this form, and it stays open in
[the task](../tasks/1423-three-text-properties-keep-what-they-are-given.md).
The painting side of the three text properties is untouched, as it was before
this phase.
