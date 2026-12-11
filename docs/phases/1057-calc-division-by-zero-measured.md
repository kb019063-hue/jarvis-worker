# Phase 1057 — a calc() division by zero, measured against both references

Row "A `calc()` in a declaration is echoed as written where the references write
its canonical form" (task 907) lists one open item that both references agree on:
a division by zero in `calc()`. This phase measured it and found that the echo
cannot change without a layout change. No engine code changed.

## Measurement

jsdom 31.0.0 and Chromium 158.0.0 (both installed from npm for this phase) agree
on the declaration echo of these, and the engine did not:

| written | both references | engine (starting) |
|---|---|---|
| `calc(10px / 0)` | `calc(infinity * 1px)` | `calc(10px / 0)` |
| `calc(0px / 0)` | `calc(NaN * 1px)` | `calc(0px / 0)` |
| `calc(-10px / 0)` | `calc(-infinity * 1px)` | `calc(-10px / 0)` |
| `calc(10px / 0.0)` | `calc(infinity * 1px)` | `calc(10px / 0.0)` |
| `calc(10px / 0 + 1px)` | `calc(infinity * 1px)` | `calc(10px / 0 + 1px)` |
| `calc(10px / 0 - 10px / 0)` | `calc(NaN * 1px)` | `calc(10px / 0 - 10px / 0)` |
| `calc(1px - 10px / 0)` | `calc(-infinity * 1px)` | `calc(1px - 10px / 0)` |
| `calc(10px / 0 * 0)` | `calc(NaN * 1px)` | `calc(10px / 0 * 0)` |
| `calc(10% / 0)` | `calc(infinity * 1%)` | `calc(10% / 0)` |

Not agreed, so left as written: `calc(10px / -0)` (jsdom `infinity`, Chromium
`-infinity`), `calc(10em / 0)` (jsdom writes the unit `px`, Chromium `em`),
`min(10px / 0, 1px)` (Chromium folds it to `calc(1px)`). Refused by both, so left
as written: `calc(-(10px / 0) + 1px)`, `calc(1 / 0)`, `calc(0 / 0)`.

## Why the echo cannot change alone

A prototype made the echo write those forms (the folding in
`include/litebird/css/Calc.hpp`, a positive zero divisor giving infinity, a single
non-finite px or % term written as `infinity * 1px`, and subtraction kept). The
echo then matched both references, but the stored text is the layout's input, and
the layout reads it back. The prototype changed the laid-out width:

| written | Chromium width (offsetWidth) | jsdom | engine before | engine with the echo |
|---|---|---|---|---|
| `calc(10px / 0)` | `3.35544e+07px` (33554428) | no layout | 10 | `Infinity` |
| `calc(0px / 0)` | `0px` (0) | `0px` | 0 | 784 (auto) |
| `calc(-10px / 0)` | `0px` | `0px` | 784 | 784 |
| `calc(10px / 0 - 10px / 0)` | `0px` | `0px` | 0 | 784 |

So a positive infinity becomes an infinite box, which is unsafe, and NaN widths
change from 0 to auto. Chromium clamps an infinite width to the largest layout
length (about 2^25 px) and makes NaN and negative infinity 0 px; the engine has no
such rule. The echo therefore waits for that rule. The prototype was reverted, and
the engine is the same as at the start (checked against a copy of the starting
binary on the computed widths of nine declarations).

## What is still open

Row 907's other open items, and the layout rule above (a new row: how a non-finite
length is laid out, measured against Chromium 158 with the offsetWidth probe).
