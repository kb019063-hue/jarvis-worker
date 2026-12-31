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
be exactly `var`, which an escape can spell: `varx(a; b)` and `myvar(a; b)` are
ordinary text, while `va\72 (a; b)` is `var(a; b)` — the hex escape takes the one
whitespace written after it, so the name reaches the bracket whole — and both
references refuse it. `url(` is a url token rather than a function, which is why
`--x: var(--y, url(a;b))` is kept: inside a url token the semicolon is a character
of the url, and the variable's own argument list has no semicolon in it.

## What an escape does to the name, which the first draft got wrong

The trial against Chromium 158.0.8127.0 that the watch ran on the head found three
declarations this phase first dropped and should have kept: `--x: a\var()`,
`--x: a\var(--y; 1px)` and `--x: foo\2d var()` all write `--x` in jsdom 31.0.0 and
Chromium 158.0.0 (`a\var()`, `a\var(--y; 1px)` and `foo\2d var()`, with
`color: red` after them in both). CSS Syntax 3 §4.3.4 makes an escaped character a
name character of the ident token it stands in, so `a\var(` is the one function
`avar(` and `foo\2d var(` is `foo-var(` — the hex escape takes the single whitespace
after it as part of *itself*, not as a boundary. Reading a function's name therefore
cannot be done by walking backwards from the bracket, because a backward walk stops
at the backslash and at the whitespace, and finds the suffix `var` where the token
says `avar`. The scan walks forward from the last boundary instead, decoding each
escape into the name it contributes, and takes the name apart before comparing it
with `var`.

The same walk reads the other direction correctly, which is the half worth holding:
`\76 ar(a; b)` *is* `var(a; b)`, `\76\61\72()` *is* `var()`, and `va\72 (a; b)` is
`var(a; b)` too — all three are refused by both references, at the value door and at
the three list doors alike. And `foo\2d  var()` with a *second* space is the variable
after a name that ended, because the escape took only the first one: refused. Both
spellings are in the suite and in the declaration corpus.

## The substitution scanner, which is not this row's cause

`--x: foo\2d var()` has a second half, and it belongs to the cascade rather than to
the parser. The declaration is written as both references write it — `cssText`,
`length` and `getPropertyValue` agree — but the *computed* read answers nothing here
where jsdom 31.0.0 and Chromium 158.0.0 both answer `foo\2d var()`. The substitution
scanner finds a variable by the substring `var(` (`src/css/StyleResolver.cpp:7806`,
`:7836`, `:4980`, `:9399`, `:9502`, `:9611`, `:9685`, and `src/css/CssParser.cpp:1337`
for the pre-filter), so it reads the name `var` after the whitespace a hex escape
took, tries to substitute an empty call, and the custom property comes back with
nothing in it. Measured on the branch base `7ecdc91` exactly as it is measured on this
head: the same empty answer, so this phase neither caused it nor mended it. It is why
`--x: foo\2d var()` is held back from both corpora, next to the comment that says so,
and it is what a row about the substitution scanner should start from: the same rule,
`function_name` in `CssParser`, in the ten places that ask it.

**Closed by [Phase 1555](../phases/1555-a-var-reference-is-found-by-its-token.md).**
The scanner is one function now, `css_variable_call_at`
(`include/litebird/css/CssText.hpp:448`), read by every place that asks it — **72 lines in
`src/` on the landed tree (50 in `DomStyleBindings.cpp`, 13 in `StyleResolver.cpp`, 5 in
`SvgRenderer.cpp`, 4 in `CssParser.cpp`), of which **57 were literal `find("var(")`
pre-filters** (43, 11 and 3) and the rest asked in their own words (#1613, measured with `git grep -c` on `main`); an escaped
spelling substitutes, a `var` inside a longer token does not, and the name a reference
gives is decoded. `--x: foo\2d var()` is in both corpora, and the site list above is
gone from `src/` with it.

## What the two references do not agree on

**#1752 measured the shapes this finding left open after Phase 1555 and found the
references did agree on most of them** (it is the row first landed as #1656, reverted with #1691
in `3cd387b45` and re-landed here). `--x: url(var(--y))` and twenty-one siblings are
refused by both, at the attribute, in the computed read, in `cssText`, in a sheet rule and
through `setProperty`, because a url token whose text holds a `(` is bad (§4.3.6) and
§5.4.1 gives no `<declaration-value>` to a declaration that holds a `<bad-url-token>` —
whether or not a `)` follows it, which is a reading this row had to correct. The probe
(`tools/computed/1752-bad-url-token-probe.py`, 45 shapes at 8 doors) counts
**116 of 346 graded reads** where the references agreed and this engine did not, and **2**
after it. Three changes close them: `css_holds_bad_url_token` is asked at the four doors that
keep a declaration, `css_url_token_end` reads an escape as the one character §4.3.8 gives it,
and the two scanners that find where a declaration ends ask `css_ends_in_url_function` — the
last of those was the larger half, because a `(` counted as a frame swallowed the `;` after
`--x: var(--nope, url(a(b))` and the declaration written after it with it. The 2 left are
`margin-top: var(--y` unclosed at the end of an attribute, which is the next row:
`docs/tasks/1752-a-url-token-that-holds-a-paren-is-refused.md`.
The finding's own claim that `--x: url(var(--y))` was a split — that "an escaped
parenthesis is content of the url token and the two references part company over the
unterminated one" — was measured wrong: `tools/watch/try.sh` on #1613's page and jsdom
both refuse it, and the empty answer this engine gave for `--x: url(a\28 b)` came from
`css_url_token_end` reading a hex escape as two characters instead of one.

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
