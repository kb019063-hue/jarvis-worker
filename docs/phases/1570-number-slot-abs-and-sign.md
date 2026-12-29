# Phase 1570: preserve `abs()` and `sign()` in CSS number slots

Task: [a `calc()` in a declaration is echoed as written](../tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md), the remaining number-slot bullet. Finding: [1570](../findings/1570-number-slot-abs-and-sign.md).

## What was wrong

A number property evaluated a calculation at declaration time: `opacity: calc(sign(-4em))` read `calc(-1)` instead of `sign(-4em)`. The value could change with the font size, so the early fold also lost the computed result at 20px. Flex and font-weight left `sign(50%)` as text at computed-value time; line height and zoom rejected some valid calls. The original seven readings named in Phase 1289 are part of this broader number-slot path.

## What changed

- `include/litebird/css/Calc.hpp` now folds static `abs()` and `sign()` in a number slot, keeps relative and percentage arguments whole, and writes a lone kept call without `calc()`. It also preserves dynamic comparison arguments and products of kept signs. Static times and angles are evaluated only inside `sign()`, so `sign(1s)` and `sign(1deg)` are numbers without allowing a standalone time or angle.
- `src/js/DomStyleBindings.cpp` uses that serialization for opacity, fill/stroke opacity, flex factors (including the `flex` shorthand), font weight, line height and zoom. Percentages inside `sign()` use the fixed 100-point hint, independent of layout: `sign(1px - 50%)` is `-1`, `sign(51px - 50%)` is `1`. A percentage-valued `abs()` is still refused in flex and font-weight, while opacity, line height and zoom resolve it in their own units. The line-height number still uses the element’s own font and the percentage its declaring font.
- The standalone probe is `tests/computed/1570-number-math.html` and `.js`; the reproducible unit suite is `tests/suites/1570-number-slot-abs-and-sign.cpp`.

## Verification

Chromium 158.0.0 was measured independently through `tools/watch/chrome.sh`. The probe asks 1,038 readings across eight properties, CSSOM setters, style attributes, `cssText`, stylesheet rules, shorthand, `CSS.supports`, changing font sizes and changing widths. The baseline has 415 differences; all 1,038 agree with Chromium after this change. `tools/watch/try.sh` reports 415 mended and 0 lost.

```text
bash tools/watch/chrome.sh tests/computed/1570-number-math.html tests/computed/1570-number-math.js
build/litebird --run-script tests/computed/1570-number-math.js tests/computed/1570-number-math.html
TRY_LOT=build/litebird bash tools/watch/try.sh tests/computed/1570-number-math
make suite SUITE=tests/suites/1570-number-slot-abs-and-sign.cpp
```

## What is still open

The separate width/height layout and general containing-block percentage resolution in task 907 are not changed. The task’s number-slot bullet is finished; the other bullets remain as documented there.
