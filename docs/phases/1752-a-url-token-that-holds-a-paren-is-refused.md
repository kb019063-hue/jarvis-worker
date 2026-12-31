# A url token that holds a parenthesis, and the declaration that held it

Phase 1555 made one scan answer where a `var()` call is written, and finding 1514 said the
substitution scanner was the whole of what was left. It was not. The trial page #1613 put in
the tree still reported nine of its 296 lines apart from Chromium 158.0.8127.0 on the landed
tree, five of them `--x: url(var(--y))`; and `tools/computed/1752-bad-url-token-probe.py`,
which asks the same shapes of jsdom 31.0.0 and Chromium 158.0.8127.0 as well, found **116 of
346 graded reads where both references agree and this engine differed** (45 shapes, measured on
main `6ac3139`); after this branch the same instrument reports **2**. The finding's own
line — that the two references "part company over the unterminated one" and that an escaped
parenthesis is the reason `--x: url(a\28 b)` was held back — was a wrong measurement: they
agree on both, and the second one this engine refused because of how the url scan read a
backslash.

## The rule, which is the tokenizer's and not the substitution's

`url(` is no function of the value's own. CSS Syntax 3 §4.3.6 makes an unquoted url whose text
holds a `(`, a quote, or whitespace followed by anything but `)` a **bad url token**, §4.3.7
consumes such a token's remnants to the next `)` (reconsuming that character) or to the end of
the input, and §5.4.1 gives no `<declaration-value>` to a declaration that holds one — a
`<bad-url-token>` is in the list of tokens a declaration value may not contain, so the answer
does not depend on what stands after it: the declaration is none. So `--x: url(var(--y))` is the
token `url(var(--y)` and a `)` — refused at the attribute, in the computed read, in `cssText`,
in a sheet rule and through `setProperty`, with `style.length` saying 3 where this engine said
4. The refusal carries `url(a(b)c)`, `url((a))`, `url((a)b)`, `url( var(--y) )`,
`url(data:x(y)z)`, `url(a b)`, `url(a b`, `url(a(b` and `url(a; color: red` (whose remnant runs
to the end of the input and takes the declarations after it along, so the `color` is gone with
it), a bad url in a fallback, and a bad url in a regular property:
`background-image: url(image-set(a))`, `background-image: url(var(--y))`,
`margin-top: var(--y, url(a(b)))`, `color: url(var(--y))`.

`css_holds_bad_url_token` (`include/litebird/css/CssText.hpp`) is that one question, asked with
the tokenizer's own `css_opens_ident`, `css_consume_ident`, `css_consume_number`,
`css_consume_escape` and `css_url_token_end`, so a `\75 rl(a(b)` is a url while `@url(a(b))`,
`#url(a(b))`, `url("a(b")` and `url(a)` are not, and a url inside another function
(`func(url(a(b)))`) is still read. What makes a url bad is §4.3.6's own list, and nothing else:
the addresses that never meet it are `<url-token>`s however they end: `url(a` and `url(a.png`
hold no `(` and no whitespace before anything but `)`, and `url("a.png` is a quoted address whose
string the tokenizer never saw close, so none of the three is bad and each is a value — which is
what `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp` has recorded since Phase
1136 and what both references do — while the urls that do meet it are bad whether or not a `)`
follows. Four doors ask it: `CssParser::parse_declaration` (a sheet),
`CssParser::supports_declaration` (`CSS.supports`), the style-attribute and `cssText` list door
and the `setProperty` door in `src/js/DomStyleBindings.cpp`. `css_is_declaration_value` had said
as much since Phase 1514 — but inside its own walk, and only for a value that also holds a
`var()` call, which is why `--x: url(var(--y))` got through and `--x: url(var(--y)) ]` did not.

## Three readings that had to be corrected first

**An escape is one character.** `css_url_token_end` skipped a backslash and one character.
§4.3.8 gives an escape up to six hex digits *and the one whitespace that may end them*, so
`url(a\28 b)` — a parenthesis written as an escape, which is content of the address and never
the parenthesis that ends the token — was read as the address `a`, the digits `2`, `8`, then
whitespace before a `b`: bad, and the declaration gone. Both references keep it as
`url(a\28 b)`. The branch calls `css_consume_escape` now, the same reader the ident scan uses;
`url(a\)b)` is a value too, and the shape that finding 1514 held back is in the suite.

**Where a declaration ends.** The two scanners that split a declaration list counted a `(`
inside an unquoted url as a frame of the value's own, so after `--x: var(--nope, url(a(b))`
the `;` was read inside the still-open call and `margin-top: var(--x)`, written after it, was
lost with it: `style.length` 2 where both references say 3. They ask `css_ends_in_url_function`
now — the ident test of §4.3.6, with an at-keyword, a hash and a leading escape set apart, which
is why `--x: @url(a(b))` and `--x: #url(a(b))` stay values and `--x: url(a(b))` does not — and
the remnant's `)` closes the frame the url stood in, because §4.3.7 reconsumes it. The same rule
went into the rule-body scanner, which decides where a sheet's `{…}` ends.

**A bad url is refused by what it is, not by what it leaves.** The first draft of this row
refused a declaration only when the bad url's remnants ended at a `)` — the reasoning being that
§4.3.7 reconsumes the closer and §5.4.1 will not have a parenthesis standing at the top level
that closes nothing. That is a wrong reading of §5.4.1, and two things said so at once: the
sentence lists `<bad-url-token>` among the token types a declaration value may not hold, without
condition; and `make test` failed `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp`
because that draft had gone the other way too, keeping `url(a b` as a value at the property doors and kept `url(a(b)` as one at the attribute door,
where the references refuse both. The condition is now simply `if (bad) return true`, and the
shapes on both sides of it are in the suite and in the probe (`eof-open`, `eof-quote` against
`eof-ws`, `eof-paren`, `open-color`), each measured at jsdom, Chromium and this engine.

## Gates, on this head

- `make -j1 all`, then `make -j2 suite SUITE=tests/suites/1752-a-url-token-that-holds-a-paren-is-refused.cpp`:
  **PASSED**, 68 assertions — the refused shapes at the attribute, the sheet, the script and the
  computed doors; the kept ones (`url(a)`, `url("a(b")`, `url(a\28 b)`, `url(a\)b)`, `url(a;b)`,
  `var(--nope, url(a;b))`, `url("a.png`, `@url(a(b))`, `#url(a(b))`); and the scan's own
  questions.
- `make test`, the whole tree: **1,250 suites green**, stopping at
  `worker_mime_policy_enforces_javascript_content_types`, a test that waits for worker messages
  (re-run, `worker_concurrent_startup_nested_and_clean_shutdown` stopped it at its own
  `wait_for` instead). Main `6ac3139`, built and run in the same 2-core sandbox, stops earlier,
  at `tests/suites/1516-service-workers-register-install-and-activate.cpp:182`, with 375 green:
  the waits are the sandbox's, and nothing in this row reaches a worker. This is also the gate
  that caught the wrong rule — the head `609b8f6` failed CI at
  `tests/suites/1136-a-mask-image-that-is-no-image-is-refused.cpp:144`, which is why
  "A bad url is refused by what it is, not by what it leaves" is above.
- `make diff-vars` **2,981** graded answers / 0 disagreements / ledger 0 lines;
  `make diff-style-api` **4,403** / 0 disagreements / 74 excluded / ledger 0;
  `make diff-declarations` **6,017** / 0 / 108 excluded / ledger 0. Measured again after the
  last source change. **No corpus case and no ledger line was written**: those three lanes had
  the references' answers for these shapes already, so the refusal needed nothing recorded,
  which is the check that it follows an agreement rather than inventing one.
- `python3 tools/ci/check_numbers.py`, `check_rows.py`, `check_suites.py`, and the claim gate
  `check_pr.py claim 1752` with every file named. `check_docs.py` on this head reports one
  failure that is not this row's: the row of "Open tasks" for *Accessor fields did not parse* is
  still in the pre-task-link form at `6a524ddb8`, the commit this branch was cut from, and main
  links it (`docs/tasks/accessor-fields-did-not-parse.md`), so CI's "Documentation shape" passes
  on the merge; everything of this row's is in budget (AGENTS.md 83,573 / 84,000 bytes without
  the rows).
- The sanitizer lane for this suite alone, as `AGENTS.md` ("What done means") allows it to be
  asked in a sandbox. `make -j2 asan-suite SUITE=tests/suites/1752-*.cpp` built the engine under
  `-fsanitize=address,undefined`, compiled its 142 engine objects, and was killed for memory at
  the suites' own translation unit (`g++: fatal error: Killed signal terminated program cc1plus`,
  `asan rc=2`). The same command at `-j1` got as far as 3.8 GB of RSS on that one file with the
  sandbox's 3.9 GB gone, and was interrupted there rather than waited for: `make suite` reads all
  1,143 files of `tests/suites/` into one translation unit through `build-asan/suite_files.inc`
  — `SUITE=` only says which to run — and the Makefile's own note at line 457, "the one compiler
  of the unit suites held 2.8 GB of a sandbox's 3.9 when it reached its limit and it was not
  done", is behind us. The lane was therefore run with `asan-suite`'s exact flags
  (`-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -O0 -g0`, `ASAN_OPTIONS=detect_leaks=0`,
  `tools/ci/one_suite.py`) on the same prelude of `tests/test_suite.cpp` with only this row's
  suite in place of `suite_files.inc` — 60 seconds to compile, and
  **`a_url_token_holding_a_paren_ends_its_declaration` PASSED alone in its own process**. What it
  does not cover is the other suites' lines under sanitizers, which is CI's `sanitizers-unit`.

## The trial page

`tools/computed/1752-bad-url-token-page.py` writes `tests/computed/1752-bad-url-token.{html,js}`:
45 shapes, up to 8 doors, **one element per shape and none of them removed before it is read** —
the 1555 page deleted its element and then asked `getComputedStyle` of it, and a detached
element's computed value is the initial one, which is how `url: rule` came to print the previous
shape's answer. Graded by

```
python3 tools/computed/1752-bad-url-token-page.py
WATCH_STATE=/tmp/watch TRY_LOT=build/litebird bash tools/watch/try.sh --cases ': ' tests/computed/1752-bad-url-token
```

against main's head (`6ac3139`, its binary built in `git worktree add /tmp/m origin/main` and
installed as `$WATCH_STATE/pm/litebird`), Chromium 158 the voice:

```
1752-bad-url-token: 346 lines; differ from the browser: main 119, with it 5; mended 114, LOST 0
1752-bad-url-token: 45 cases; as the browser has them: main 23, with it 44; LOST 0 case(s)
```

and the same instrument re-run on the page #1613 committed, which is the check that the row
mend's finding 1514's leftovers without disturbing anything Phase 1555 settled:

```
1555-var-token: 296 lines; differ from the browser: main 9, with it 5; mended 4, LOST 0
1555-var-token: 37 cases; as the browser has them: main 34, with it 35; LOST 0 case(s)
```

Four of that page's nine lines were the url shapes this row closed. Five are left and none of
them is this row's: `dot-var` at `cx`/`mt`/`wd` (`.var(--y)` is not a reference, and what a
value's serialization does with a leading `.` is a token-boundary question) and `comment` at
`rule`/`api`, which are task 1315's rows. Both runs say **LOST 0**.

## What this row did not close

Two reads stay apart where the references agree: `margin-top: var(--y` unclosed at the end of an
attribute is a declaration in both (`style.length` 3, computed `5px`) and is dropped here (2 and
`0px`). The door that knows that shape is #997's EOF recovery, `eof_length_math_property` and
`unclosed_calc_source`, which covers `calc(` and the math functions and no other call; and the
value both references would store is itself a split — jsdom writes `var(--y)`, Chromium
`var(--y` — so the mending can only be graded on the count and the computed read. That, plus the
23 reads the references disagree on (`--x: var(--y` after `setProperty`, the unterminated
addresses above, and a computed
`width: url(20px)` that jsdom leaves `auto` and Blink makes `784px`), is what
`docs/tasks/1752-a-url-token-that-holds-a-paren-is-refused.md` carries on.
