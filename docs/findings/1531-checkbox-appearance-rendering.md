# The native checkbox overlay painted through appearance and opacity

**Finding 1531.** TodoMVC's completion checkbox still painted a blue native outline after its functional hit target was fixed. The frozen H4 CSS sets `appearance:none; opacity:0` on `.todo-list .toggle`; the input is positioned, 40px wide and stretched by `top:0; bottom:0`. The ordinary layout also synthesized `[ ]`/`[x]` and `( )`/`(*)` independently of appearance. The shell overlay unconditionally painted checkbox/radio chrome for any input with a positive layout box, independently of the ordinary display list's opacity groups.

The typed resolver had no appearance field; checkbox/radio defaulted to `none` in script CSSOM, although their native painter always ran. The parser already knew the keyword grammar but had no plain-name supports path or canonical alias in rules. The fix gives checkbox/radio a UA `auto` value, keeps `none` as the CSS initial value, and carries the laid-out appearance and cumulative ancestor opacity to the shell overlay. Fractional opacity is applied once to the entire native overlay; `none` removes synthetic ordinary text and native chrome without removing the box. `opacity:inherit` explicitly copies the parent value, which the ancestor group then applies again as required by CSS compositing.

## Verification

`make -j2 suite SUITE=tests/suites/1531-checkbox-appearance-rendering.cpp` passes one suite. It compares pixels in the ordinary bitmap and shell PNG and verifies that a positioned, transparent checkbox still owns its center and toggles; the later unassociated label remains a separate target. The frozen holdout-01 H4 click still hits `input#` at `(145,225.4)`, completes the item and reports `0 items left`. Both frozen holdout sets pass **4/4** in native and Chromium 131. The frozen files were not modified.

## Still open

The sibling SVG icon, pink focus shadow and hover-only `×` remain separate visual differences. The fix does not claim they are resolved.
