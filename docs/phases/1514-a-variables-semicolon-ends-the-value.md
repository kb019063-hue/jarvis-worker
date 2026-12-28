# A variable's semicolon ends the value

**Phase 1514** closes the `setProperty` value parser that row 8 left open, and the
semicolon inside a `var()` fallback that finding 1203 recorded: a `var()` call's
argument list is now read as the value CSS Variables 1 §3 says it is, so
`--x: var(--y, 1px; 2px)`, `--x: var()`, `--x: calc(var())` and `--x: (var(a; b))`
are no declaration at all — at the `style` attribute, at a `cssText` write, in a
`<style>` rule and through `setProperty` alike, which is what jsdom 31.0.0 and
Chromium 158.0.0 answer for every one of them.

## One scan, three callers

`CssParser::variable_call_invalid` (`src/css/CssParser.cpp:2614`) walks a value
with a stack of the brackets it has opened, remembering for each whether it is a
`var(` call, and answers two questions about it. A semicolon is refused when the
innermost frame open at it is a variable's, so `func(a; b)`, `calc(1px; 2px)`,
`(a; b)`, `[a; b]` and `--x: { a: b; c: d }` keep their semicolon and
`(var(a; b))`, `{ var(a; b) }`, `[var(a; b)]` and `url(var(a;b))` do not: the
frame that closes there is the variable's. A call is refused when nothing stands
before its first comma, wherever it is nested, which is `var()`, `var( )`,
`var(,)`, `var( , 1px)`, `[var()]` and `url(var())` — while `func()` and
`var(--a,)` are ordinary text, one because it is not a variable and one because
its first argument is there and only its fallback is empty.

The scan skips an escape, a string and a comment the way row 8's
`declaration_end` does, so `red\;blue` and `red \!important` are values in all
three implementations; it reads the name case-insensitively, so `VAR(a; b)` is
refused and `Var(a;b)` with it; and it insists on the name `var` exactly, so
`varx(a; b)` and `myvar(a; b)` are untouched. A name an escape spells is read
as the name it decodes to, which is what the walk of `function_name` is for, and
what the trial sent the first draft back for. `url(` is a url token
and not a function, which is why `--x: var(--y, url(a;b))` is kept whole — and why
`url(var(a;b))` is not, the variable being the innermost frame at the semicolon.

The three callers are the three that row 8 established:
`CssParser::parse_declaration` (`src/css/CssParser.cpp:3581`, the parser behind
layout, which clears the declaration it holds), `parse_declarations`
(`src/js/DomStyleBindings.cpp:8323`, which is the `style` attribute, a `cssText`
write and `setInlineCSSStyleDeclaration`, and declines to push the declaration),
and `StyleState::set_value` (`src/js/DomStyleBindings.cpp:16973`, which returns
before it touches the block). Sharing one function is the point: the cause is the
argument list of a variable call, and every door that reads a value reads that
list, so a fix written at one of them would leave the other three to diverge
again.

## The name an escape makes, which the first draft read backwards

The trial the watch ran against Chromium 158.0.8127.0 (19 lines, `mended 9`,
`left 0`, `LOST 3`) found the one thing the first draft got wrong: reading a
function's name by walking backwards from the `(` stops at a backslash and at the
whitespace a hex escape takes, so `--x: a\var()`, `--x: a\var(--y; 1px)` and `--x: foo\2d var()`
were read as the variable and dropped. CSS Syntax 3 §4.3.4 makes an escaped character a name
character of the token it stands in, so those two are the functions `avar` and
`foo-var`. `decoded_escape` and `function_name` (`src/css/CssParser.cpp:2602`,
`:2633`) walk the token forward from the boundary before it, decoding as they go, and
the name is compared only once it is whole. The direction says something both ways,
and the cases that say it are in the suite and the corpora: `\76 ar(a; b)`,
`\76\61\72()` and `va\72 (a; b)` *are* `var(a; b)` and `var()`, refused by both
references; `foo\2d var()` is `foo-var()`, kept; and `foo\2d  var()` with a second
space is the variable after a name that ended, refused — the escape takes one
whitespace, not two.

That trial measured the half this row does not reach too: the computed read of
`--x: foo\2d var()` answers nothing here where both references answer the text,
because the substitution scanner finds a variable by the substring `var(`
(`src/css/StyleResolver.cpp:7806`, `:7836`, `:4980`, `:9399`, `:9502`, `:9611`,
`:9685`, and `src/css/CssParser.cpp:1337`). Measured the same on the branch base
`7ecdc91` as on this head, so this phase neither caused it nor mended it; the list is
held back from both corpora, next to the comment that says why, and the finding names
it as a row of its own: the same rule, read in the ten places that ask it.

## The value door's own three rules

A top-level semicolon, a top-level `!` and an unmatched `}` are refused through
`setProperty` and the property setter and *not* through a declaration list:
`--x: {a}; color: red` is two declarations, and both references keep both, while
`setProperty('--x', '{a}; color: red')` is a value that holds a semicolon and
neither reference writes it. Measured at all three list doors, this engine already
answered those four lists as the references do, so they belong to no shared scan:
`script_value_refused` (`src/js/DomStyleBindings.cpp:8551`) is a static beside
`apply_declarations` and is called only from `set_value`. It counts the same nest,
skips the same escapes, strings and comments, and refuses a closer with nothing
open, a `;` or a `!` at zero depth. The `!` is on its own because the important
flag is the method's third argument, which the second does not carry — that is why
`red !important`, `red!important` and `red ! important` are all refused here
whatever the property.

`StyleState::set_value` is what the JS property setter calls too, so the refusal
moves the setter with `setProperty`, which is what both references do:
`s.color = 'var(--y, 1px; 2px)'`, `'a} b'` and `'var()'` write nothing, and
`s.color = 'var(--y, 25px)'` writes its value. A custom property has no named
accessor — `s['--x'] = 'func(a; b)'` writes nothing in jsdom 31.0.0 and
Chromium 158.0.0 either — so the suite holds that as the equality of what it did
not change rather than as a refusal this row caused.

## The layout consequence, which was the reason

Row 8's phase recorded what the cut block did to a box; this is the same shape
with the same cause. A paragraph styled `width: var(--y, 1px; 2px)` computed
`1px`: the engine had stored the declaration and substituted the fallback, where
Chromium 158.0.0 lays out the paragraph's own `784px` because it has no width
declaration at all. `width: calc(var())` was painted the same way. Both now
compute the width the page has without them, at the attribute and from a `<style>`
rule, while `width: var(--nope, 25px)` still computes `25px` and
`width: var(--y)` still reads `--y` — the substitution that is a variable's whole
point is what the refusal must not touch.

`make reference-diff` measures the boxes: 36 pages, 321 boxes, none disagreeing.

## What the corpora hold

`tools/computed/style_api.py` has a `VARIABLES` group of 23 values, written
through `setProperty` on a custom and an ordinary property and through the
camelCase setter: the row's list, its nesting, its case spellings and its cut
short form, the five controls (`func(a; b)`, `{a; b}`, `[a; b]`, `()`,
`var(--a,)`), the four value-door lists (`red; blue`, `red !important`,
`a} b; color: red`, `{a}; color: red`) and the two escaped marks, and the four
names an escape makes. That takes the `set-read` group from 43 operations to 89 and
the pool from 212 to 281; the 200-case run samples 1,105 operations, of which 191
carry a `var()` call, an escaped name or one of the value door's own rules.

`tools/computed/declarations.py` takes fourteen block-, variable- and escape-valued
lists into `CUSTOM_BOUNDARIES`, 18 to 32 and the pool 131 to 145: `--x: var(--y, 1px; 2px)`
with its neighbours, `--x: var()`, `--x: calc(var())`, `--x: (var(a; b))`,
`--x: url(var(a;b))`, `--x: a\var(--y; 1px); color: red`,
`--x: \76 ar(a; b); color: red`, `color: var(--y, 1px; 2px); width: 25px`, and the controls
next to the lists they refuse.

Neither lane owes a new line: both ledgers are empty and stayed empty. The three
shapes the two references do not agree on — `var(--y, {a; b})`,
`var(--y, var(z; 1))` and `var(a\; b)` — joined neither corpus, which is what the
excluded counts are for.

## The numbers

| Check | Result |
|---|---|
| `make test` | All 1,297 engine test suites passed; the cross-origin suite 114 checks, 0 failures |
| `make diff-style-api` | 4,394 graded answers, 78 excluded, 0 disagreements; ledger 0 lines |
| `make diff-style-api-mutation` | 200 perturbed, the engine moved in 168; the corpus before this phase moved 164, so the additions are not inert |
| `make diff-declarations` (200, seed 1) | 6,009 graded, 116 excluded, 0 disagreements; ledger 0 lines |
| `make diff-declarations` (400, seed 3) | 11,796 graded, 299 excluded, 0 disagreements; ledger 0 lines |
| `make diff-declarations` (1,000, seed 2) | 29,722 graded, 688 excluded, 0 disagreements; ledger 0 lines |
| `make diff-declarations-mutation` | 200 perturbed, the engine moved in 200, none silent |
| `make diff-values` | 5,626 graded, 0 excluded, 0 disagreements; ledger 0 lines |
| `make diff-computed` | 2,646 graded, 36 excluded, 0 disagreements; ledger 0 lines |
| `make reference-diff` | 36 pages measured, 321 boxes graded, 0 disagree |
| `make wpt` | 12,082 of 12,630 subtests pass in 476 files; 548 fail as listed, **0 fail and are not listed** — the same figures as the branch base |
| `make diff-trees` | 3 × 1,500 random pages equal to parse5 8.1.1 corrected, 0 differ |
| `make conformance` | DOM tree construction 1,973/1,973 |
| `make js-conformance`, `dom-conformance`, `url-conformance`, `xml-conformance` | all pass |
| `make diff-xml` | 3,000 trees, 3,000 come back the same as Expat, 0 do not |

| Same corpora against the branch base `7ecdc91` | the base fails **445** of the style-api run's 4,394 answers and **268** of the declaration run's 6,009; 0 here |

`make fuzz` and the sanitizer builds are CI's and are not run in the sandbox, as
AGENTS.md directs; they run on the lot before the merge.

The last line is the one that says the corpora were written for this cause and not
relabelled: the branch's two binaries differ in the scan and in `set_value` alone,
and the same 200 cases of each lane grade the same 4,394 and 6,009 answers. Both
ledgers held no line before it and hold none after, which is what the row asked for.

`tests/suites/1514-a-variables-semicolon-ends-the-value.cpp` is the suite: the
value door's twenty refusals, each checked against a property the element already
held; the ten values the scan must not refuse; the same value on an ordinary
property; the list doors and the rule door; the setter; and the cascade behind
layout, read both from an attribute and from a `<style>`. Every expectation was
measured on jsdom 31 and Chromium 158, and the two agree on all of them.

Finding: `docs/findings/1514-a-var-argument-list-was-stored-verbatim.md`.
Task: `docs/tasks/847-a-declaration-list-parsed-and-serialised.md`.
