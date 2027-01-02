# Object-position resolves font-relative units

Phase 1790 measures the remaining `object-position` gap for `ch`, `ex`, and `lh`. A declaration keeps those units, but the computed value must resolve them from the element's chosen face and used line height. The engine previously left `ch` and `ex` as text and did not recognize `lh` as a length unit at all; its probe also turned `1lh` into `1ex`.

## What changed

`src/js/DomStyleBindings.cpp` now recognizes `lh` and resolves `ch`, `ex`, and `lh` in `position_resolved`, including dimensions inside `calc()`, `min()`, and the other supported math functions. The helper uses the existing font renderer for the zero advance, x-height, and normal line height. It walks the ancestor blocks to distinguish an author or UA font declaration from an unstyled element's default face, so the default and inherited-font cases do not get the wrong metrics.

`include/litebird/css/Calc.hpp` includes `lh` among the relative units retained by the calculation grammar. The change is limited to the object-position read path; it does not claim a general font-metric resolver for every CSS property.

`tests/suites/1790-object-position-font-metrics.cpp` covers the default face, an inherited `font: 16px/20px serif` face, simple values, math expressions, and a far edge.

## Verification

Chromium 158.0.0 at 800×600 gives, for the unstyled fixture:

- `1ch 0` → `10.1797px 0px`
- `1ex 0` → `8.75px 0px`
- `1lh 0` → `19px 0px`

With `font: 16px/20px serif` on the body, the same reads are `10.1797px 0px`, `9px 0px`, and `20px 0px`. The engine now matches both sets, including `calc(1ch + 1ex)`, `calc(1lh + 1ch)`, and `right 1ch bottom 0`.

- `make -j2 build/litebird` — build complete.
- `make -j2 suite SUITE=tests/suites/1790-object-position-font-metrics.cpp` — 1 suite passed.
- The existing Phase 1552, 1582, 1611, and 1769 object-position suites pass.

## Still open

Other computed-length readers still leave font-relative units unresolved. The `background-position` door and its separate task are not changed here, and font-specific fallback differences outside these measured fixtures remain open.
