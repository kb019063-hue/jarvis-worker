# Finding 1570: a number slot folded a call that the browser keeps

Task: [a `calc()` in a declaration is echoed as written](../tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md). Phase: [1570](../phases/1570-number-slot-abs-and-sign.md).

## What was wrong

`opacity: calc(sign(-4em))` read `calc(-1)` here but `sign(-4em)` in Chromium 158. `sign(1em - 16px)` also became `calc(0)` at declaration time, so changing the font to 20px could not make it `1`. In flex, font-weight, line-height and zoom, `sign(50%)` was sometimes refused or left as declaration text at computed-value time. The same split occurred in stylesheet and attribute paths.

## What changed

The number-slot fold now distinguishes static from relative and percentage arguments. `abs(-0.5)` and `sign(1px)` become `calc(0.5)` and `calc(1)`; `sign(-4em)`, `sign(0%)` and `abs(-50%)` stay whole. A kept call is bare at the top and stays in a `calc()` when it is a sum or product; `calc(sign(-4em) * 2)` reads `calc(2 * sign(-4em))`. A time or angle is accepted as a `sign()` argument, but not as a value of a number property. A percentage inside `sign()` uses the fixed 100-point hint: `sign(50%)` is `1`, `sign(1px - 50%)` is `-1`, and `sign(51px - 50%)` is `1`, regardless of layout width. The property then applies its own range and unit conversion.

## Verification

The independent Chromium 158.0.0 probe and the engine both produce 1,038 matching readings; the baseline has 415 mismatches on those same readings. The reproducible suite covers all three opacity slots, flex, font-weight, line-height, zoom, stylesheet and attribute routes, `CSS.supports`, dynamic fonts and the fixed percentage hint:

```text
make suite SUITE=tests/suites/1570-number-slot-abs-and-sign.cpp
bash tools/watch/chrome.sh tests/computed/1570-number-math.html tests/computed/1570-number-math.js
build/litebird --run-script tests/computed/1570-number-math.js tests/computed/1570-number-math.html
```

## What is still open

Nothing remains for this finding. General containing-block percentage resolution and width/height layout are separate, unchanged bullets of task 907.
