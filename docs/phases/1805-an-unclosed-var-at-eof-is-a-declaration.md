# Phase 1805: an unclosed `var(` at EOF is a declaration

The last family of
[task 1752](../tasks/1752-a-url-token-that-holds-a-paren-is-refused.md)'s
wide door instrument. Its table says of it: "both references keep an unclosed
`var(` at the end of a **regular** property's value and substitute the name,
and this engine drops it; the place that knows the shape is #997's EOF
recovery (`eof_length_math_property` and `unclosed_calc_source` in
`src/js/DomStyleBindings.cpp`), which covers `calc(` and the math functions
and no call of any other name; and the value the references would store is
itself a split — jsdom writes `var(--y)`, Chromium `var(--y`". Recorded as
[finding 1805](../findings/1805-the-eof-recovery-knew-only-math-calls.md).

Phase 1784 took the seven `CSS.supports()` reads and #1793 the eight
`@keyframes` reads; on main `01681e5b8` the wide probe reports 13 DIFF BOTH,
of which five are this phase's: `var-eof:cx`, `mt-var-eof:len`,
`mt-var-eof:cx`, `mt-calc-eof:len`, `mt-calc-eof:cx`.

## What this phase did

`src/js/DomStyleBindings.cpp`, two new helpers beside #997's EOF recovery:

- `close_eof_parens` appends the `)` frames CSS Syntax 3 §4.3.7 says EOF
  consumes for a function token's block. `eof_var_recovery` allows it only
  when the innermost open frame is itself a `var(` call (`css_variable_call_at`
  on the authored text, `css_paren_closes` saying EOF closed it), the closed
  text has no escape, is still a `<declaration-value>` and has a name to
  substitute (`variable_call_invalid`);
- `normalize_value`, at a declaration's EOF, asks that recovery before the
  grammars, and **keeps the authored text**: `margin-top: var(--y` stores
  `var(--y`, as Chromium 158's CSSOM does, so `length` is 3 and `cssText`
  writes `margin-top: var(--y;`. `calc(var(--y` takes this door before
  `recover_eof_length_math`, whose `calc_parse` cannot type-check a `var()`
  argument;
- `substitute_vars` recurses on the recovered token stream once, so
  `var(--y` substitutes as `var(--y)` and `calc(var(--y` as
  `calc(var(--y))`, giving `5px` for `--x`, for `margin-top`, and for the
  `calc()` around it. The recursive call sees no open frame and cannot loop.

`StyleState::set_value` and `set_while_parsing` needed no change of their
own: they call `normalize_value` with `at_declaration_eof`, so
`setProperty('margin-top', 'var(--y')` now keeps `var(--y` too. No writer of
the store changed; the declaration's text is the one the page wrote.

**The boundary is measured, not guessed.** A first draft recovered every
value with a closed `var()` in it and broke three existing suites: `var()`
(suite 865), `var(--x\) extra` (suite 1204) and `calc(var(--u) !important`
(suite 998's deferred case). The innermost-frame, no-escape and
`variable_call_invalid` gates are what those three pins ask for. A bare
unclosed `calc(` is still #997's recovery, and an unclosed `rgb(`, a string,
a bad url token, `var()` with no name and a `var()` whose fallback holds a
`;` are still refused. No other engine file changed.

## How it was verified

**`tests/suites/1805-an-unclosed-var-at-eof-is-a-declaration.cpp`**: 37 cases
of Chromium 158.0.0's own output read through `tools/watch/chrome.sh` on
1 January 2027 before the change — attribute, `length`, `cssText`, computed,
`setProperty`, fallback, closed-`var()` and control shapes around `--x:
var(--y`, `margin-top: var(--y` and `margin-top: calc(var(--y`. On `main` 14
rows differ; with the phase the script answers `ok 37`. Where jsdom and
Chromium split, the suite holds the Chromium answer at the doors this engine
follows it; `calc-eof:cx` (jsdom's `calc(5px)`, Chromium's `calc(5px`) is
deliberately not a case.

```
wide, main  01681e5b8: 350 reads, 13 DIFF BOTH, 57 SPLIT
wide, phase 1805:      350 reads,  8 DIFF BOTH, 57 SPLIT
row's own:  346 reads,  2 DIFF BOTH, 23 SPLIT -> 0 and 23
```

A set difference of the wide lists: exactly the five keys above removed, none
added, no split key changed. The row's two remaining reads,
`case-0028 :: u1752:unclosed-mt:cx` and `:len`, are gone too. `make diff-vars`
(2,981 answers), `make diff-style-api` (4,403) and `make diff-declarations`
(6,017) run 0 disagreements with exact ledgers; 20 related unit suites pass
(865, 998, 1010, 1204, 1338, 1514, 1555, 932, 1142, 1025, 1289, 1480, 1752,
1784, 1805, 1278, 1445, 1528, 1284 and 1475); `make -j2 all` and the phase's
suite pass. `python3 tools/ci/check_docs.py`, `check_numbers.py`,
`check_suites.py` and `tools/docs_relative_links.py --check` report no
failures.

## Not in this phase

- The eight `@keyframes` reads of the wide instrument, which #1793 owns and
  which never reach a declaration-list validator.
- The 57 splits, in particular the stored text of a custom property
  (`var(--y` in Chromium, `var(--y)` in jsdom) and the exact computed text of
  `calc(var(--y` in a custom property.
- Escaped delimiters inside an EOF-open function, which are task 1315's and
  suite 1204's ground; this phase deliberately leaves them refused.
