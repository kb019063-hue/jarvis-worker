# Finding 1805 — EOF recovery knew only math calls, so `var(` lost its declaration

**Severity:** a declaration-list and computed-value disagreement at the end of
the input, not a painted one. Chromium 158.0.0 and jsdom 31.0.0 both keep an
unclosed `var(` at the end of a regular property's value and substitute the
name; this engine dropped the declaration and computed the property's initial
value. It is the last of the three families
[task 1752](../tasks/1752-a-url-token-that-holds-a-paren-is-refused.md)
recorded for `tools/computed/1752-bad-url-token-wide-doors-probe.py`: "the
place that knows the shape is #997's EOF recovery (`eof_length_math_property`
and `unclosed_calc_source` ...), which covers `calc(` and the math functions
and no call of any other name".

Measured on main `01681e5b8` with the wide instrument (25 shapes, 14 doors,
350 reads): 13 reads where both references agree and this engine differs,
eight of them the `@keyframes` family #1793 takes. The five of this finding:

| read | here | both references |
| :--- | :--- | :--- |
| `var-eof:cx` — `--y:5px; --x:var(--y` computed | `''` | `5px` |
| `mt-var-eof:len` — `--y:5px;--z:7px;margin-top:var(--y` | `2` | `3` |
| `mt-var-eof:cx` | `0px` | `5px` |
| `mt-calc-eof:len` — the value `calc(var(--y` | `2` | `3` |
| `mt-calc-eof:cx` | `0px` | `5px` |

The row's own 346-read instrument had two of the same shape left:
`case-0028 :: u1752:unclosed-mt:cx` and `:len`.

## Cause

CSS Syntax 3 §4.3.7 consumes a function token's block at EOF and closes it;
a CSSOM value is an input of its own, so `var(--y` is `var(--y)` to the
grammars and to substitution, and `calc(var(--y` is `calc(var(--y))`. Three
readers disagreed about that:

- `normalize_value` (`src/js/DomStyleBindings.cpp`) at a declaration's EOF
  asked `css_holds_var_function` — which requires a closing `)` — and then
  `normalize_length`, so `margin-top: var(--y` was refused and `length` was 2.
  `calc(var(--y` reached `recover_eof_length_math`, whose `calc_parse` cannot
  type-check a `var()` argument, and was refused too.
- `substitute_vars` returned false at `if (close >= text.size()) return false`
  ("an unclosed `var(`"), so a custom property's `--x` computed the empty
  stream and a regular property became invalid at computed-value time.
- `StyleState::set_value` therefore kept nothing from
  `setProperty('margin-top', 'var(--y')`, where Chromium keeps `var(--y`.

The store is a split the task file already records: Chromium writes
`var(--y`, jsdom `var(--y)`. This engine follows Chromium (its custom-property
half already did), so the fix is not to store `)` but to hand the closed token
to the two readers that parse it.

## What the measurement showed

A 37-case page was asked of Chromium 158.0.0 through `tools/watch/chrome.sh`
on 1 January 2027, before the change: attribute, `length`, `cssText`,
computed value, `setProperty`, fallback, closed-`var()` and control shapes
around the three EOF values. The same page and script ran by `build/litebird
--run-script` on `main` and on this phase's tree. On `main` 14 answers
differed; with the phase all 37 agree, and the answers are pinned in
`tests/suites/1805-an-unclosed-var-at-eof-is-a-declaration.cpp`. The wide
probe went 13 → 8 DIFF BOTH with the same 57 splits, the row's own instrument
2 → 0, and `make diff-vars` (2,981), `diff-style-api` (4,403) and
`diff-declarations` (6,017) each stayed at 0 disagreements with exact ledgers.

## The narrow rule, and what it keeps out

`close_eof_parens` appends one `)` per open `(` frame of a value, and
`eof_var_recovery` allows it only when the innermost frame EOF closes is
itself a `var(` call, the closed text has no escape, is still a
`<declaration-value>` and names something to substitute. Defining the
boundary cost three regressions, each caught by an existing suite before the
push: `var()` (suite 865), `var(--x\) extra` (suite 1204) and
`calc(var(--u) !important` (suite 998's deferred case, whose innermost open
frame is the `calc(`, not a `var(`). A bare unclosed `calc(` remains #997's
`recover_eof_length_math`, and an unclosed `rgb(`, a string, a bad url token,
a `var()` with no name and a `var()` whose fallback holds a `;` are all still
refused.

## What is still open

Only the eight `@keyframes` reads of the wide instrument, which #1793 has as
its own task and which never reach a declaration-list validator. The 57
splits are recorded, not claimed — notably `calc-eof:cx`, where this phase
holds jsdom's `calc(5px)` against Chromium's `calc(5px`, and the `echo` and
`prio` doors where jsdom closes the function and Chromium does not.
