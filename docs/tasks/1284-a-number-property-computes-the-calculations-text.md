# A `<number>` property's computed value is the calculation's text

Found by Phase 1284 while giving every written number its six significant
digits (`docs/tasks/1267-a-calculated-number-with-a-repeating-fraction-prints-seventeen-digits.md`).
The digits are right now; the *shape* is not.

```
opacity: calc(1/3)      here computed "calc(0.333333)"   Chromium 158 "0.333333"
opacity: calc(1/7)      here computed "calc(0.142857)"               "0.142857"
opacity: calc(0.5)      here computed "calc(0.5)"                    "0.5"
opacity: calc(-1/3)     here computed "calc(-0.333333)"              "0"
line-height: calc(1/3)  here computed "calc(0.333333)"               "5.33333px"
```

`opacity`, `flex-grow`, `zoom` and `line-height` take a `<number>`, and a
calculation in one of them should compute to **the number it makes** (CSS Values
4 §10.1: a math function resolves at computed-value time). This engine keeps the
calculation's text, which a script reads back as the text — and `line-height`
is a second rule on top: a number `line-height` computes to a length
(`calc(1/3)` of 16px is `5.33333px`), so its text has to be resolved against the
font size as well.

`zoom` is already right (Phase 1259 folded its computed value), so the shape of
the fix is there to copy: what the property's grammar says, folded in
`computed_longhand`, and `line-height` taking the number a length's own way.

Measured 20 December 2026 by Phase 1284 on `main` `b449249` and on its branch,
against Chromium 158.0.0 through `tools/watch/chrome.sh`: eight of the
seventy-four readings of `/tmp/nf` are this one — five of `opacity` and three of
`line-height`. The readings' scripts are `/tmp/nf/nf.js` and `/tmp/nf/nf4.js`.

## Files

`src/js/DomStyleBindings.cpp` (`computed_longhand`, `ValueKind::Number` and
`ValueKind::LineHeight`), `tests/suites/1284-a-calculated-number-prints-six-significant-digits.cpp`
(whose fifth and sixth blocks hold the readings as they are today)
