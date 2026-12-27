# A `var()` argument list was stored verbatim

**Finding 1514.** `style.setProperty('--x', 'var(--y, 1px; 2px)')` stored
`var(--y, 1px; 2px)`. `getPropertyValue('--x')` answered it back, `length` was 1,
`cssText` was `--x: var(--y, 1px; 2px);`, and the cascade substituted the
fallback: a paragraph styled `width: var(--y, 1px; 2px)` computed `1px`. jsdom
31.0.0 and Chromium 158.0.0 both answer the empty string, `0` and nothing at all —
the declaration is not written, and the width is the one the page has without it.

The same text through the other three doors was stored the same way, and the same
is true of the call that names nothing to substitute: `--x: var()`, `var(,)`,
`var( )`, `var( , 1px)`, `calc(var())`, `[var()]` and `url(var())` are all refused
by both references and kept by this engine, at the `style` attribute, at a
`cssText` write, in a `<style>` rule read back through `cssRules[0].style` and
through `setProperty` alike. It is not a custom-property matter either:
`width: var(--y, 1px; 2px)` and `margin-top: calc(var(a; b))` are refused by both
references as well, and the second is a declaration this engine applied to the
box.

## Why the semicolon is not part of the value

CSS Variables 1 §3 defines the call as

> `var() = var( <custom-property-name> , <declaration-value>? )`

and the fallback it carries is a *property value*: the same production the
declaration itself is checked against. A semicolon is not a token of a value —
CSS Syntax 3 §5.4.2 ends a declaration at one, and §5.3.7 puts a value's tokens
inside the brackets that hold them — so `var(--y, 1px; 2px)` is a value that ends
at the semicolon and a declaration that never was completed. A call with nothing
before its first comma does not match the production at all: there is no
`<custom-property-name>` to substitute, so no value comes of it.

This engine's scan of a declaration value knew about brackets in the sense of
"do not split the declaration here", which is row 8's `declaration_end` and is
right: `--x: var(--y, 1px; 2px); color: red` must not be cut at the semicolon
inside the call, and the reference behaviour is not to keep the first declaration
either. The scan did not know that the bracket it was holding open was a
*variable*, whose contents are a value rather than a token soup. One nest, two
questions: where the list splits, and whether the declaration that came out of it
is one.

## Where the cause reaches, and where it does not

The row's four lists — a semicolon at the top level of the value, a `!` at it, an
unmatched `}` in it — are refused by both references at the `setProperty` door
alone. Measured at the three list doors, the engine already answers as the
references do: `--x: {a}; color: red` is two declarations, both kept, and
`--x: red; blue`, `--x: red !important` and `--x: a} b` are the split or the drop
the list makes of them. They are a *value* parser's business, not a list's, and
CSSOM §5.2 says so: the second argument of `setProperty` is "the value to set",
which is parsed as a value and not as a declaration list. The `!` belongs to the
method's third argument, which is why `red !important` is refused however the
page spells the property.

The two `var()` rules are the opposite case, and that is what makes them one
change and not four. They are refused wherever a declaration is parsed — including
in a sheet, by `CssParser::parse_declaration`, which is the parser behind layout.
So the fix is one function in `CssParser` called from the three places that read a
value, the same shape row 8 chose for `declaration_end`.

The nest has to be the innermost one, and the frame has to be a `var`. Measured,
both references agree on every one of these: `func(a; b)`, `calc(1px; 2px)`,
`(a; b)`, `[a; b]`, `{a; b}` and `--x: { a: b; c: d }` are kept — a plain function,
a parenthesis, a bracket and a block are not a variable's argument list — while
`(var(a; b))`, `{ var(a; b) }`, `[var(a; b)]` and `url(var(a;b))` are refused,
because at the semicolon the frame the scanner closes is the variable's. The name
is ASCII case-insensitive (`VAR(a; b)` and `Var(a;b)` are both refused) and has to
be exactly `var`: `varx(a; b)`, `myvar(a; b)` and the escaped `va\72 (a; b)` are
ordinary text. `url(` is a url token rather than a function, which is why
`--x: var(--y, url(a;b))` is kept: inside a url token the semicolon is a character
of the url, and the variable's own argument list has no semicolon in it.

## What the two references do not agree on

Three shapes were measured and are held by nothing, because the oracles split:

* `--x: var(--y, {a; b})` and `--x: var(--y, var(z; 1))` — jsdom 31.0.0 refuses,
  Chromium 158.0.0 keeps. The inner frame is a block and a variable, not the
  variable whose fallback is being read.
* `--x: var(a\; b)` — jsdom keeps the escaped semicolon and the declaration,
  Chromium 158.0.0 refuses. (An escaped mark *outside* a `var()` is kept by
  everybody: `red\;blue` and `red \!important` are values in all three.)
* `--x: red /*c*/` and the comment token streams of
  `docs/tasks/1315-comment-token-boundaries.md` — row 9's, not this row's.

The empty call has one sibling of its own: `--x: var(--a, var())`, where jsdom
keeps the declaration and Chromium drops it. This engine follows the scan, which
sees an empty call and refuses, so it stands with Chromium there; the case is not
in a corpus or an expectation, and it is named here so the next reader measures it
rather than rediscovering it.

## What the door is for

`getPropertyValue` on a custom property returns the value as it was written, and a
value that never was written returns the empty string. `style.length` counts the
declarations there are, `cssText` serialises them, and the cascade resolves the
one that is not there into nothing at all — which is the difference between a
paragraph `784px` wide and one `1px` wide. All four are graded by the `style_api`
lane and the declarations lane, and every case below is in one of them.

Phase: `docs/phases/1514-a-variables-semicolon-ends-the-value.md`.
Task: `docs/tasks/847-a-declaration-list-parsed-and-serialised.md`.
