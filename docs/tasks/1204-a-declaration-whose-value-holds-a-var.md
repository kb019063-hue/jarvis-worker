# A declaration whose value holds a `var()` is valid when it is parsed

**A declaration whose value holds a `var()` is valid when it is parsed** since
Phase 1204 ([phase](docs/phases/1204-a-declaration-holding-a-var-is-valid.md),
[finding](docs/findings/1204-a-var-makes-a-declaration-valid-at-parse-time.md)):
CSS Variables 1 §3.1 puts the property's grammar after substitution, so a
declaration is valid when it is parsed whatever the value is, as long as it
holds a `var()` function. This engine applied the grammar unless the value was
nothing but a `var()`, so a theme's token beside a word of the property's own
(`color: url("x") var(--x)`, `display: var(--x) nonsense`,
`width: calc(10px + var(--x))`) was refused by a sheet's declaration list and
by `style.setProperty` alike. Phase 1204 reads the value for a `var()` token
anywhere, and the escaped-token page (`near`, 3,457 answers, Chromium 158)
reads **94 mended, 0 lost** where 951 readings were wrong on `main` `03dbc40f`.

**Still open:** the rest of that page's readings, one cause each:

- **a declaration for a property the engine does not implement is dropped**
  (`counter-set: var(--x, url(a))` is kept by Chromium 158 and reads back as
  written; here the declaration is gone before its value is read) — CSSOM
  keeps a declaration for any property, whether or not the engine implements
  it;
- **`setProperty` keeps an `!important` inside the value**: Chromium 158 takes
  it out of the value and answers `important` for the priority;
- **comments are stripped from a custom property's declared value in a rule**
  (`var(--x/**/ ,/**/red)` reads back `var(--x  , red)`) where the setter keeps
  them and the browser keeps them in both;
- **escapes are decoded in a declared value** (`color: v\61 r(--x)` reads back
  `var(--x)`) where Chromium keeps the text as written;
- **`!important` inside a `var()` fallback is kept where the browser refuses
  the declaration** (`color: var(--x, red!important)`);
- **a string left open at the end of a value** is refused here and kept by
  Chromium 158 (`color: var(--x, "unterminated)` reads back as written), which
  is the reader's EOF recovery rather than the feature query's grammar.

## Files

`include/litebird/css/CssText.hpp`, `src/js/DomStyleBindings.cpp`,
`src/css/CssParser.cpp`, `tests/suites/1204-a-declaration-whose-value-holds-a-var.cpp`

## Described in

CSS Variables 1 §3.1 (validity at parse time), CSS Syntax 3 §4.3.8 (escapes),
CSS Conditional Rules 3 §3 (`@supports`), `docs/phases/1204-a-declaration-holding-a-var-is-valid.md`

## Note

Junco's page `near` is the measurement: 576 declaration pairs × six questions
(rule keeps, rule value, set keeps, set value, `CSS.supports` two-argument and
condition), run with `tools/watch/chrome.sh` for the browser's answers.
`make diff-declarations` and `make diff-values` are the lanes that must stay
exact while the escape and comment causes are mended.
