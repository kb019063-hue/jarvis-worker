# Checkbox and radio rendering respects appearance and opacity

**Phase 1531** fixes the blue outline still painted for TodoMVC's completion checkbox even though the author sets `appearance:none; opacity:0`. The control's positioned hit target and completion behavior were already fixed in [Phase 1394](1394-november-holdout-interactions.md); neither is changed here.

## What changed

- `ComputedStyle` stores a non-inherited appearance, defaulting to `none`. The typed and script user-agent sheets set `auto` for checkbox/radio; the parser and resolver share the standard spelling and `-webkit-appearance` alias, preserve legacy keywords and handle CSS-wide and `var()` values. Explicit `opacity:inherit` now copies the parent's computed opacity.
- `LayoutTree` no longer synthesizes `[ ]`/`[x]` or `( )`/`(*)` under `appearance:none`. The ordinary display list continues to apply opacity and author backgrounds; this is also the terminal fallback.
- `BrowserShell` reads the laid-out control's appearance and cumulative ancestor opacity for its separate native overlay. It skips `none` and zero opacity and composites fractional opacity once around the complete checkbox/radio chrome. Hit testing is untouched, including positioned transparent controls whose earlier box overlaps a later label.

## Verification

```sh
make -j2 suite SUITE=tests/suites/1531-checkbox-appearance-rendering.cpp
make -j2 build/litebird test
python3 tools/real_pages/holdout-01/run.py CAPTURE_ROOT RESULTS NATIVE_DRIVER
python3 tools/real_pages/holdout-02/run.py CAPTURE_ROOT RESULTS NATIVE_DRIVER
```

The focused suite failed against the baseline at `appearance:none` and passes after the fix. It covers ordinary bitmap pixels and shell PNG pixels, default and checked states, radio, `opacity:0` and `0.5`, ancestor opacity, explicit opacity inheritance, CSS-wide values, the prefixed alias, and positioned hit/activation behavior. The full build prints **1,313 engine suites passed** and **114 cross-origin checks, 0 failures**. The frozen holdouts independently pass **4/4** each on Litebird and Chromium 131; H4's native hit remains `input#` and completion passes. The frozen manifests, steps, drivers, observers, captures and evidence were not changed.

## Still open

This does not claim full TodoMVC pixel parity. The sibling SVG icon, focus shadow and hover-only `×` are separate visual differences. It also does not change native default checkbox/radio sizing or drawing beyond honoring the appearance and opacity gates.
