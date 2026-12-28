# Phase 1012: a `var()` is substituted before a value is computed

A custom property is a declaration whose value is a *token stream*, and `var()` is the
reference that reads it. CSS Variables 1 §3 makes the substitution part of **value
computation**: the reference is replaced while the property's value is computed, so no
computed value ever contains one, and — the clause this phase turns on — the
substitution happens **before a shorthand is decomposed**. §3.1 gives the failure its own
name: a substitution that cannot be made (an undefined reference with no fallback, a
reference into a cycle, a substituted value the grammar will not take) leaves the
declaration **invalid at computed-value time**, which is `unset` and not the declaration
being dropped.

Phase 806 measured eleven answers of this on a computed-style differential and this row
was its first step: the eleven asked a `--x` declared on the same element, and the rest
had never been measured. This phase built the oracle for the rest and fixed what it
measured.

## The oracle

`make diff-vars` — the fourteenth differential, and the third that asks what a declaration
gives **back**. `tools/computed/vars_corpus.py` holds 49 questions, two fields each: a
custom property read with `getPropertyValue('--name')`, and the longhand it was written
into read with `getComputedStyle`. Every question builds its own element, so no answer
depends on another's declaration.

| question | what it asks |
| :--- | :--- |
| `same-element` | `--x: 7px` and `margin-top: var(--x)` on one element: `7px`, and the reference reads `7px` |
| `two-properties` | `--x` on the element and `margin-top: var(--x)` in a rule that matches it |
| `custom-read`, `custom-computed` | what a custom property holding `calc()` gives back, and what reads it |
| `fallback`, `fallback-comma`, `fallback-var`, `fallback-empty` | `var(--nope, 3px)`, `var(--nope,)`, a fallback that is itself a reference, an empty fallback |
| `inherited`, `inherited-chain` | a custom property inherited one and two links down; the chain `--a: var(--b)` |
| `child-overrides`, `in-a-rule`, `in-an-attribute`, `removed` | the parent's value against the child's, a rule's, the `style` attribute's, and one removed with `removeProperty` |
| `empty-custom`, `case-sensitive`, `undefined-no-fallback` | `--x: ;`, `--X` against `--x`, a reference to nothing with no fallback |
| `empty-inherited`, `empty-unset` | an empty `--x` inherited, and inherited through a child's `--x: unset`: a value, so the fallback is *not* used |
| `dimension-prefix`, `ident-prefix`, `quoted-var` | `1var(--a)` (one dimension, unit `var`), `xvar(--a)` (a function of that name), `"var(--a)"` (one string) — the letters are not the function token |
| `upper-var`, `upper-name` | `VAR(--a)` is the reference; `var(--A)` is not `--a` |
| `empty-in-a-calc`, `empty-in-a-calc-margin` | an empty `--a` inside `calc()` leaves `calc( + 1px)`: invalid, so `16px` on the inherited property and `0px` on the other |
| `hash-token`, `calc-dimension` | `#var(--a)` is a hash token and `calc(1var(--a))` a `calc()` that does not parse: a custom property keeps both as written |
| `paste-token`, `paste-twice`, `paste-in-a-calc` | tokens do not merge across a substitution: `var(--a)px` is `7px/**/px`, and `calc(1px + var(--a)px)` is invalid |
| `empty-leaves-a-space`, `two-empties-keep-a-space` | a substitution that gives nothing leaves the whitespace where it was: `--a: ; --x: 1 var(--a)` is `1 `, and two empty references one space |
| `percent-after-a-name`, `percent-after-a-number` | a spliced token is a token of its own: `%` beside a name or a dimension stays apart (`e3%`, `10px%`), and beside a number makes a percentage (`10/**/%`) |
| `sign-before-a-number`, `sign-in-a-calc` | a `+` left by a substitution before a number is no sign attached to it: `margin-left: var(--a)var(--b)` with `--a: +` is no value, and inside a `calc()` the missing whitespace refuses the declaration |
| `empty-fallback-value` | an empty fallback is a value: `--x: var(--z,)` and `--y: a var(--x) b` is `a  b` |
| `cycle-with-fallbacks`, `cycle-fallback-used` | a cycle is invalid for every property in it, fallbacks inside it included, and a reference *to* a cyclic name takes its fallback |
| `minus-after-a-substitution` | `calc(var(--a)- 1px)` is no subtraction: the `-` has no space before it, and the declaration is refused |
| `doublings-under-the-limit`, `doublings-past-the-limit` | a chain that names the one before it twice doubles the text, and a substitution that grows past 2,097,151 characters is invalid at computed-value time |
| `in-a-shorthand`, `in-a-font`, `in-a-calc`, `invalid-value` | `margin: var(--m)` with a two-component `--m`, `font: var(--f)`, `calc(var(--x) * 2)`, a value the grammar will not take |
| `cycle`, `unsettled-important` | `--a: var(--b); --b: var(--a)`, and an `!important` on one side of a pair |

200 pages, ten to fourteen questions each, **2,981 graded answers**, graded only where
jsdom 31.0.0 and Chromium 158.0.0 agree with each other — no expectation is recorded, so
there is nothing to re-record. The ledger (`tests/computed/vars-ledger.txt`) is **empty**
and may only fall. `make diff-vars-mutation` rewrites the one length every declaration
uses (`var V = '7px'` to `9px`) on the page the engine alone reads: all 200 answers that
hold it must move, and nothing else may.

The first run, against the build before this phase, measured **2,068 of 2,981
disagreements** — all 20 read questions, worst `in-an-attribute` (117),
`undefined-no-fallback` (116) and `same-element` (113). (Those counts are the run of the
23 questions the lane began with; the two below were added afterwards, then five after the
second send-back and six after the merge, and the number of answers a page asks is drawn
before the questions are, so the total is 2,981 either way.)

## What was wrong

Three defects behind four causes.

**1. Nothing substituted at all.** `computed_longhand` asked `declared_in`, which answers
the declaration's text. A `var()` in it was answered as written, which is the row's
symptom. `substitute_vars` replaces every `var(--name, fallback)` in a token stream as §3
says: the name is matched against the block's custom properties and its ancestors',
whitespace is preserved as the reference's own text has it, and the fallback is used only
where the name resolves to nothing (with a comma — `var(--x,)` is the empty fallback, not
an absent one). A reference that cannot be substituted fails the whole value.

**2. The substitution happened after the shorthand was taken apart.** The cascade expands
`margin` into four longhands when the declaration is stored, so `margin: 1px 2px` reaches
the read path as four tokens — but `margin: var(--m)` cannot be expanded at write time,
and reached `margin-top` as the single token `var(--m)`. Substituting *there* gives
`1px 2px` for `margin-top`, which is not a `<length>`, so the answer was `0px`. That was
102 answers (`in-a-shorthand`) and 108 (`fallback-comma`), both shapes of the same thing:
`declared_value` now substitutes the **shorthand's own text** and re-expands it, which is
what §3's ordering asks for, and it does that before the longhand's grammar is asked.

**3. A custom property's computed value kept its references.** `resolved()` answered every
custom property as its own text, so `--a: var(--b)` with `--b: 7px` read back `var(--b)`
and inherited as such (108 answers, `inherited-chain`). It now substitutes, and a
reference that cannot be made gives the empty string — which is what both references
answer of either half of a cycle.

A fourth followed from the third: `font_size_px` reads a block's `font-size` (and a `font`
that holds a `var()`) to build the chain of relative sizes, and it read the text too. With
the substitution in place `font: var(--f)` with `--f: italic 12px/1.5 serif` reads
`italic|12px|18px`, as both references do (102 answers, `in-a-font`).

## What the fix is

In `src/js/DomStyleBindings.cpp`:

- **`substitute_vars`** — the §3 substitution, one function, bounded (32 references deep,
  as both references cut a cycle off at the same depth).
- **`declared_value`** — what a block *gives* a property: `declared_in`'s answer, with the
  `var()` substituted, the grammar asked (`normalize_value`), and, where the block holds
  the shorthand instead, the shorthand's own text substituted and expanded. It returns
  `Found::No` — unset — where a substitution cannot be made.
- **`resolved()`** — a custom property's computed value is its substituted token stream,
  not the text that was written.
- **`font_size_px`** — a `font-size` (or a `font`) holding a `var()` is substituted before
  the size is read off it.

The build after: **2,981 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0
refusals**. Everything the earlier phases recorded about custom properties still holds —
`margin-top: var(--x)` computed `7px` and read back `var(--x)`, `var(--nope,)` unset,
`calc(var(--x) * 2)` at `10px`, the cycle's `4px` falling back through `--b` — and the
doors §3's ordering reaches (a rule, the `style` attribute, `removeProperty`, inheritance
two links down, a child's override, `!important` on one side of a pair) agree too.

## The send-back: an empty custom property is a value

The landing session's trial found two answers **worse** than `main` (2 lost of 1,224, with
262 mended), both the same thing:

```html
<div style="font-size:12px; --x:"><div id="a" style="font-size:var(--x,19px)">x</div></div>
<div style="font-size:12px; --x:"><div id="b" style="--x:unset; font-size:var(--x,19px)">x</div></div>
```

Chromium and `main` answer `12px` for both; this branch answered `19px`. The fallback of a
`var()` is for a name **no declaration gives** — the guaranteed-invalid value. An empty
declaration is not that: CSS Variables 1 §2 makes `--x: ` a value, a token stream with no
tokens, so `var(--x, 19px)` substitutes *nothing*, the declaration holding it is invalid at
computed-value time (§3.1), and `font-size` — an inherited property — takes its parent's
12px rather than the fallback's 19. The second line is the same rule one link further:
`unset` on a custom property is `inherit`, because custom properties inherit (§2), so the
empty value comes through and is still not a fallback.

The fix is `custom_declared`, which separates the three answers the corpus now asks: no
declaration anywhere (`Undefined`, the fallback's case), a declaration with no value
(`Empty`, which substitutes nothing), and a value (`Value`, substituted in turn — and a
reference inside it that cannot be made falls back to `Undefined`). It walks the element's
block and then its ancestors, which is where an inherited custom property lives, and it
treats `inherit`/`unset`/`revert` as the walk's next link and `initial` as the
guaranteed-invalid value.

## The second send-back: the token, and the shape of what is left

The landing session's wider page (2,306 declarations over 23 sets of custom properties,
through a sheet and the `style` attribute) mended 4,134 lines and lost 50, in two causes.

**`1var(--a)` is not a `var()`.** The tokenizer reads `1var` as one token — a dimension
with the unit `var` — and `(--a)` as a block after it; nothing is substituted, and the
browser gives the value back as written. This branch searched the *text* for the letters
`var(` and substituted, so `--a: 10px; --x: 1var(--a)` read `110px` where both references
read `1var(--a)` (46 lines). §3 substitutes the **function token**, so the scan is now
token-aware: `find_var_function` takes a `var(` only at a name boundary (not after a name
character, a digit, a `-`, a `_`, an escape or a non-ASCII byte), skips strings whole, and
skips a `url()`'s address. `xvar(`, `-var(` and `_var(` are names; `1var(` is a number;
`url(var(--a))` is an address. The other way round, a function's name is ASCII
case-insensitive in CSS, so `VAR(--a)` **is** the reference and is substituted, while the
*name* inside it stays case-sensitive (`var(--A)` is not `--a`).

**An empty custom property inside a `calc()`.** `font-size: calc(var(--a, 1px) + 1px)` with
`--a:` empty substitutes to `calc( + 1px)` — an operator with no left operand — and the
declaration is invalid at computed-value time, so the browser answers the initial `16px`
(and `margin-top` `0px`); this branch answered `1px`/`2px`, because the engine's own
`calc()` parser is deliberately forgiving of a leading operator and a substituted value
reached it. `math_syntax_ok` checks the shape after a substitution — operands and operators
alternating, a sign part of its number only when written against it, no empty group, no
dangling operator — and a value that fails is unset rather than smaller. It is applied
where a substitution happened, so nothing this engine already answers for a `calc()`
written by hand changes (that leniency is another row's).

## The third send-back: three places a token ends

The landing session's second page (28,081 answers) mended 732 and lost 48, all of them at a
token boundary.

**`#var(--a)` is a hash token**, so `--x: #var(--a)` computes `#var(--a)` — this branch
found the letters and substituted, `#10px` (44 lines, with `calc(1var(--a))` answering the
empty string beside it). The boundary test now knows a `#` begins a token of its own. The
`calc(1var(--a))` half was a second mistake in the same place: `math_syntax_ok` was
rejecting a **custom property** whose token stream happens to contain a `calc()` that does
not parse — and a custom property holds any token stream at all (§2), so the check is now
skipped for it.

**A substituted token list does not merge with its neighbour** (4 lines). `--a: 1;
font-size: calc(1px + var(--a)px)` splices the tokens `1` and `px` next to each other, and
the browser does **not** re-lex them into `1px`: the declaration is invalid and `font-size`
inherits its 16px, where this branch read 2px. `would_merge` decides where two characters
would lex as one token, and the substitution keeps the tokens apart there: a space in a
value that is going to be parsed, and — what both references do for a custom property's
token stream — a comment, so `--x: var(--a)px` reads `7px/**/px` and `var(--a)var(--b)`
`7px/**/2px`. A space written by the author is kept as it is (`var(--a) px` is `7px px`).

## The merge with `main`: the two implementations, one

The row was given to two agents in turn (#1010, #1012), and the landing session's rule was
that the first of the two that holds with nothing lost on `var` and `var2` lands and the
other merges `main` after it. #1010 landed first (merge `10e357f`, and its own send-backs
fixed the same three shapes this page found, from the same two pages). This branch is the
second, so it merged `main` (`c215a2e8`) and kept what it still mends.

The merge was not mechanical: both branches had written a substitution, and two of them in
one file is two answers. `main`'s `substitute_var_functions` and `substituted_declared_text`
are now calls into `substitute_vars` — one substitution for the whole file — which is the
token-aware one this lane built and measured. What the merge itself cost, found by running
the pages and the corpus at the merge:

- **`"var(--a)"` is one string.** `main`'s substitution read the letters inside it and gave
  `"7px"`; the token-aware one does not, so a string is a string (found by `quoted-var`,
  67 of 2,981 answers of the corpus at the merge).
- **`%` is a token of its own** after a name or a dimension: the merge inserted a comment
  between `10px` and `%` (`--a: 10px; --x: var(--a)%` is `10px%`, not `10px/**/%`), and
  `e3` + `%` was read as a number because the test looked at the last character alone. What
  is looked at is the last **token**: a number joins a `%`, a name and a dimension do not.
- **A `+` before a number** is a sign written apart. `margin-left: var(--a)var(--b, 2px)`
  with `--a: +` wrote `+88px` — one number — where the tokens are `+` and `88px` and the
  declaration is invalid (`0px`). A space keeps them two tokens. Inside a `calc()` the sign
  is an operator already and the missing whitespace is what refuses the declaration, so
  there no separator is inserted: `calc(1px +var(--a))` stays invalid, as Chromium has it.
- **The whitespace a substitution leaves stays.** `--a: ; --x: 1 var(--a)` is `1 `, and
  `--x: var(--a) var(--a)` one space, in Chromium 158; the engine trimmed a custom
  property's computed value and answered `1` and the empty string. The declaration's own
  leading and trailing whitespace is trimmed where it is parsed, and nothing after. That
  sentence is two places in the code, and one place for both cost the DOM floor:
  `setProperty('--main-gap', ' 12px ')` reads back `12px` from both references, so
  `normalize_value` — the declaration's path — trims again, and `declared_value` — the
  computed one — is where the substituted stream is kept as it stands. CI's own `style.dat`
  case caught it: 677 of 678 against a floor of 678, run 48821876740.

At the merge, against `main` `c215a2e8` and the window the harness sets up:

| page | lines | `main` differs | with this branch | mended | LOST |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `var` | 30,297 | 3,628 | 2,588 | 1,040 | **0** |
| `var2` | 28,081 | 6,609 | 6,157 | 452 | **0** |

The corpus at the merge: 200 pages, 2,981 graded answers, **0 disagreements**, 0 excluded;
mutation 200 of 200 moved; self-test 5 of 5; `diff-computed` 2 (row 962's `transition`),
`diff-values` 200, `diff-style-api` 0 and `diff-declarations` 0, every ledger exact.

## The fourth send-back: a cycle, an empty fallback, and a sign the page wrote

The landing session's third pair of pages (`var4` 1,823 lines, new; `var3` 6,558,
#1010's page of signs inside math functions) found 26 lines in three causes, all three of
them the same question asked of the substitution: *what is a failure, and what is a value?*

**An empty fallback is a value** (11 lines). `var(--z,)` with no `--z` substitutes nothing
at all, so `--x: var(--z,)` is a *set* custom property holding the empty stream, and
`--y: a var(--x) b` is `a  b`; a property that is set to nothing does not inherit either,
so an element whose own `--a` is `var(--none,)` keeps its own empty `--a` over the
parent's. The reader had refused an empty fallback as "nothing to substitute", which turned
a value into a missing one.

**A cycle is not a missing name** (5 lines). CSS Variables 1 §3 makes every custom property
in a cycle invalid at computed-value time — `--a: var(--b, 1px); --b: var(--a, 2px)` gives
nothing for both, `--a: var(--a, 1px)` gives nothing, and `--a: var(--a)` over an inherited
`--a: 9px` gives nothing rather than `9px` — and the fallbacks written *inside* the cycle do
not rescue it. A reference *to* a cyclic name is, however, the guaranteed-invalid value,
which is exactly what a fallback is for: `margin-left: var(--a, 4px)` with `--a: var(--a)`
is `4px`. The reader now keeps the names it is resolving; a repeat is a cycle, fatal while a
custom property's own value is being read (the property then computes to the empty stream,
and does not inherit), and an undefined name when another property asks for it.

**A sign the page wrote is not a sign a substitution brought** (10 lines). `calc(var(--a)-
1px)` with `--a: 5px` is `calc(5px- 1px)`: the `-` has no space before it, which is no
subtraction, and the declaration is invalid at computed-value time — `margin-left` 0px,
`font-size` the inherited 16px. The separator this lane puts between tokens must not be
inserted in front of a `-` or a `+` the page itself wrote in a value that is parsed: that
would mend the page's own error into `calc(5px - 1px)`. A custom property's stream still
gets its `/**/` there, which is serialization rather than whitespace. `math_syntax_ok` now
also asks `calc_detail::operator_spacing_ok` of every math function it reads, so the shape
is checked wherever a substitution reached.

At this send-back, against `main` `a223d7b` and the same harness:

| page | lines | `main` differs | with this branch | mended | LOST |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `var4` | 1,823 | 182 | 114 | 68 | **0** |
| `var3` | 6,558 | 1,276 | 1,212 | 64 | **0** |
| `var` | 30,297 | 3,628 | 2,610 | 1,018 | **0** |
| `var2` | 28,081 | 6,609 | 6,157 | 452 | **0** |

## The fifth send-back: the browser's limit on a substitution

No line of any of the eight pages was lost this time — 160,601 lines, 3,586 of them mended —
and what was lost was **time**. Fifty short declarations that each name the one before it twice
(`--a1: var(--a0) var(--a0); --a2: var(--a1) var(--a1); …`) are 2^n characters at n levels.
Chromium 158 answers 2,097,151 characters at 19 doublings, makes the value invalid at 20 and
answers at once; `main` answers 3 characters in a millisecond at every size (with a value that
is not the browser's); this branch doubled on: 4 s at 20, 7 s at 21, 17 s at 22, and at 24 it
had not answered in 30 seconds when the landing session stopped it.

Two things were wrong, and both were the shape of the reader rather than the answer:

- **There is a limit, and it is the browser's.** A substitution that would grow past
  2,097,151 characters makes the property invalid at computed-value time — the empty value,
  and a property that uses it invalid in turn. The check is made **while the text is put
  together** (`kSubstitutionLimit`, in `app`, before a piece is appended), so the failing
  level is never built and the levels above it inherit the failure the way they inherit a
  cycle's: `--r` is empty, and so is `margin-left: var(--a24)`.
- **A name was resolved once for every reference to it.** The value of `--a19` was computed
  twice per reference to it, so the work grew with the number of references rather than with
  the text. One outermost substitution now caches what each name resolved to
  (`g_var_cache`, cleared with the cycle flag), which is what brings 19 doublings from 462 ms
  to 13 ms and 20 from 376 ms to 7 ms.

At this head, against `main` `96dec67` and the same harness:

| page | lines | `main` differs | with this branch | mended | LOST |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `var5` | 1,281 | 279 | 156 | 123 | **0** |
| `var4` | 1,823 | 182 | 114 | 68 | **0** |
| `var3` | 6,558 | 1,276 | 1,212 | 64 | **0** |
| `var` | 30,297 | 3,628 | 2,610 | 1,018 | **0** |
| `var2` | 28,081 | 6,609 | 6,157 | 452 | **0** |
| `fsh2` | 57,873 | 8,762 | 6,996 | 1,766 | **0** |
| `eof2` | 20,035 | 6,127 | 6,075 | 52 | **0** |
| `eof3` | 14,653 | 6,337 | 6,294 | 43 | **0** |

and the doubling page at the sizes the landing session measured — 16: 262,143 characters in
2 ms; 19: 2,097,151 in 13 ms; 20, 21, 24: empty in 5–7 ms; 34: empty in 1 ms — Chromium 158's
answers at every size.

## Files

`tools/computed/vars_corpus.py`, `tools/computed/diff_vars.py`,
`tests/computed/vars-ledger.txt`, `Makefile` (four targets), `.github/workflows/ci.yml`
(two steps and the self-test), `src/js/DomStyleBindings.cpp`, `README.md`, `AGENTS.md`,
`docs/tasks/806-var-is-answered-as-its-text.md`

## Described in

CSS Variables 1 §3 and §3.1,
`docs/findings/1012-what-a-custom-property-gives-back.md`
