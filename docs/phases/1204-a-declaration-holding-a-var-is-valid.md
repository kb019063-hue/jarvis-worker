# A declaration whose value holds a `var()` is valid when it is parsed

## What was wrong

Junco's escaped-token page (`near`, 3,457 answers over 576 declaration pairs,
Chromium 158) differs from `main` `03dbc40f` on 951 graded readings. The
largest single cause is a declaration the engine's grammar refuses because of
a value the browser never asks the grammar about:

| the declaration | `main` | Chromium 158 |
| :--- | :--- | :--- |
| `color: url("x") var(--x)` | refused | kept, reads back `url("x") var(--x)` |
| `display: var(--x) nonsense` | refused | kept, reads back `var(--x) nonsense` |
| `width: calc(10px + var(--x))` | refused | kept, reads back as written |
| `color: var(--x) !IMPORTANT` | refused | kept, reads back `var(--x)` |
| `counter-set: var(--x, url(a))` | refused | kept, reads back as written |

CSS Variables 1 §3.1: a declaration whose value contains a `var()` function is
valid when it is **parsed**; the grammar is applied to the value after
substitution, at computed-value time. Only a value that is a bare `var()` was
let through — `is_function_value(lower, "var")` in the style object's
`normalize_value`, and the same whole-value test in the sheet's
`css_keyword_value_is_valid` — so a theme's token standing beside a word of the
property's own (`url("x") var(--x)`, `var(--x) nonsense`) was refused by both
doors.

## What changed

- `include/litebird/css/CssText.hpp`: `css_holds_var_function`, a scan for a
  `var()` function token anywhere in a value — an ident `var`, escapes decoded,
  whose `(` closes (`css_paren_closes`). A quoted string is not a token of the
  value's own, so `content: "var(--x)"` holds no function; and a `var(` whose
  `)` an escape takes away (`var(--x\) extra`) is not a function the value
  completes, which is what Chromium 158 refuses.
- `src/js/DomStyleBindings.cpp`: `normalize_value` accepts a value that holds
  one and keeps it as the declared value; the bare-`var()` tests in the two
  keyword tables read the same scan.
- `src/css/CssParser.cpp`: the sheet's gate (`css_keyword_value_is_valid`)
  reads it too, so a rule's declaration list and the style object agree.
- `src/css/CssParser.cpp`: a `@supports` condition must balance **before** its
  escapes are decoded (`supports_raw_balanced`), and `supports_unit_valid`
  reads an escape as shielding the next character. Without that,
  `(color: var(--x\) extra)` was decoded to a condition holding a complete
  `var(--x)` and answered true where Chromium answers false.

## How it was verified

Junco's page, Chromium 158, `main` `03dbc40f` against this head:

```
near: 3457 answers; main wrong 951, this head wrong 857; mended 94, LOST 0
```

The unit suites and the two declaration lanes:

```
make -j2 test                       All 1083 engine test suites passed
make diff-declarations              0 disagreements, ledger exact
make diff-values                    0 disagreements, ledger exact
tests/suites/1204-a-declaration-whose-value-holds-a-var.cpp   PASSED
```

## What is still open

- **`counter-set: var(--x, url(a))` is still refused.** `counter-set` is
  neither a longhand the style object knows nor a name in the keyword table, so
  the declaration is dropped before any value is read: a declaration for a
  property the engine does not implement is a cause of its own. See
  [task 1204](docs/tasks/1204-a-declaration-whose-value-holds-a-var.md).
- **`setProperty('color', 'var(--x) !important')`** keeps the priority inside
  the value and answers no priority; Chromium 158 takes it out of the value and
  answers `important`. The setter's own priority parsing, measured but not
  mended here.
- The other causes of the page's 857 remaining readings — comments stripped from
  a custom property's declared value in a rule, escapes decoded where the
  browser keeps them, `!important` inside a `var()` fallback — are untouched
  and are named in the task.

## What the watch's probe found, and what it mended (Virel, 09:44 UTC)

Virel's `p1204` (230 lines over five doors, plus `getComputedStyle`) measured
this head at `eac900d`: `main` 77 wrong, head 79 wrong, mended 36, **LOST 38** —
all 38 in the first cut of the two new functions. Five causes, each one the
tokenizer's, and each mended here:

1. **A condition's comments hold no brackets** (8): `(color: red) /* ( */` is a
   condition and both references answer it true. `supports_raw_balanced` now
   skips `/* … */`, as `css_paren_closes` and the value scan already did.
2. **`--var(` is not `var(`** (9): the scan started an ident at the first
   letter, so `-var(--c)` and `--var(--c)` matched. An ident now starts at its
   own first character (`-`, `--`, an escape or a letter), so `-var(--c)` is
   refused as Chromium refuses it. A function whose name *is* a dashed ident
   (`--x(--c)`, `--var(--c)`) is kept: Chromium 158 keeps those declarations
   and refuses `-x(--c)`, and the second dash is the difference.
3. **A `url()` is one token whose text is opaque** (14): `url(var(--c))` is a
   bad-url token and `url(http://example.com/var(--c))` a url token; neither
   holds a `var()`. The scan skips a `url(` token whole.
4. **A comment holds no `var()`** (2): `12px /* var(--c) */` and
   `bogus /* var(--d) */` are refused, as both references refuse them.
5. **The value must still be a `<declaration-value>`** (5):
   `css_is_declaration_value` refuses a top-level `;` and a bracket that closes
   before it opens, so `var(--c); extra` (in the setter and in `CSS.supports`)
   and `var(--c) ]` are refused. A rule's `;` ends the declaration, so the rule
   keeps `var(--c)` there and reads it back — as both references do.

Measured after the mends: Virel's cases answer as Chromium 158 answers them,
except two the page records as this engine's older causes (an unterminated
string at the end of a value, and a comment kept in a declared value), which
`main` has too; and Junco's `near` is unchanged at **94 mended, 0 LOST**.
`make -j2 test` 1,084 suites, the five declaration lanes exact.

## The second return (Virel, 18:59 UTC, head `5c9e8b8`)

`p1204` then lost 14 lines, all four in the new readers, and each is the
tokenizer's own exclusion:

1. **A quoted `url()` holds its `)` in its string** (5): `url("a)var(--c)")`
   scanned to the `)` inside the quotes and read the `var(--c)` there. The scan
   now skips a `url(` token whole (`css_url_token_end`), quoted or not.
2. **A bad-url token is in no `<declaration-value>`** (4): `url(var(--u))`
   holds a `(` unquoted, so the token is bad, and
   `url(var(--u)) var(--c)` is refused. `css_is_declaration_value` reads url
   tokens and refuses a bad one.
3. **A top-level `!` is a priority or nothing** (4): `var(--c) !bogus` and
   `var(--c) !` are refused by both doors and by `CSS.supports`, and
   `var(--c) !important` keeps its priority. `css_is_declaration_value` reads
   the `!`'s rest as `important`, and `supports_declaration` no longer cuts a
   value at a `!` that spells something else.
4. **`--var(--c)` and the computed value** (1): Chromium 158 keeps the
   declaration (a substitution of the page's own making, CSS Functions &
   Mixins) and *computes* it as though it were not there — `rgb(0, 0, 0)` for a
   colour. This engine has no such substitution, so keeping the declaration
   only leaked `--var(--c)` into `getComputedStyle`. The parse-time acceptance
   is therefore held to `var(` alone: the declaration is refused as `main`
   refuses it, and the computed value is the same answer the browser gives.

After it, Junco's `near` against `main` `e169c41` reads **94 mended, 0 LOST**,
`make -j2 test` 1,084 suites, and the five declaration lanes exact. Two
differences remain in this head's own probe, both causes `main` has too: a
string left open at the end of a value, and a comment kept in a declared value.

## The third return (Virel, 06:54 UTC, head `b3418804`)

`p1204` lost nine lines at that head, all of them readings the first two rounds
had mended, and three causes behind them:

1. **Whitespace in an unquoted `url()`** (3): `url(a b) var(--c)` was kept where
   Chromium 158 refuses it — CSS Syntax 3 §4.3.6 makes whitespace-then-non-`)`
   a bad-url token. `css_url_token_end` now allows whitespace only where it
   directly precedes the url's `)`, so `url( a )` is kept and `url(a b)` is not.
2. **A bad string, and a `{` at the value's own level** (4): a raw newline
   inside a string ends it (§4.3.4), and a `{` block standing at the value's
   level is no part of a `<declaration-value>`; `var(--c) "x<LF>y"` and
   `var(--c) {}` were kept and are refused now, while `var(--c) []`,
   `var(--c) ()` and `var(--x, { ! })` stay.
3. **A comment inside an unquoted `url()`** (2): `url(a/*q*/b)` is one url
   token whose text is `a/*q*/b`, and Chromium 158 reads the declaration back
   with the comment in it. Three readers had turned that comment into a space,
   which made the url bad and dropped the declaration: the rule scanner's body
   (`src/js/DomStyleBindings.cpp`), the declaration list's own scan of it, and
   `parse_declaration`'s value loop (`src/css/CssParser.cpp`). Each now keeps a
   comment verbatim while it stands inside an unquoted `url(`.

Measured after all three, Junco's `near` against `main` `8e5b25a`:

```
near: 3457 answers; main wrong 951, this head wrong 839; mended 112, LOST 0
make -j2 test                       All 1090 engine test suites passed
make diff-declarations / -values / -rules / -style-api / -computed
                                    0 disagreements, ledger exact
tests/suites/1204-a-declaration-whose-value-holds-a-var.cpp   PASSED
```

This head's own probe reads one difference from Chromium, a cause `main` has
too: a string left open inside a `var()` fallback is kept by the browser and
refused here. Two readings stay wrong in both: `var(--x, url(a b))` (a url token
inside a fallback, where the browser refuses the declaration and the rule scan
does not reach) and `setProperty('color', 'var(--x) !important')`, whose
priority the setter keeps in the value.

## The row, and the table's budget

`AGENTS.md` weighs 80,017 bytes on `main` `8e5b25a`, over the 80,000 the gate
allows, so this pull request cannot add the row for the task it found
(*A declaration whose value holds a `var()` is valid when it is parsed*, its
text in `docs/tasks/1204-a-declaration-whose-value-holds-a-var.md`):
`check_docs.py` fails a pull request that grows a file already over its
budget. The row goes back in the table when the landing session's trimming
makes room, as task 922's did.
