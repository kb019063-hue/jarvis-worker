# Checkbox and radio rendering respects appearance and opacity

**Checkbox and radio rendering respects appearance and opacity**: TodoMVC's completion input is positioned and transparent (`appearance:none; opacity:0`). It painted a blue native outline despite having no native appearance. Phase 1531 removes that chrome in both the shell and the ordinary renderer, without removing the input's positioned hit target; the checkbox completion gates remain passing.

**Still open:** nothing in this task. The TodoMVC sibling SVG icon, focused-label shadow and hover-only destroy button are separate visual differences, not part of this correction. The frozen holdout manifests, drivers, captures and evidence are unchanged.

## Files

`src/css/CssParser.cpp`, `src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`, `src/js/DomStyleBindings.cpp`, `src/layout/LayoutTree.cpp`, `src/shell/BrowserShell.cpp`, `tests/suites/1531-checkbox-appearance-rendering.cpp`.

## Described in

[Phase 1531](../phases/1531-checkbox-appearance-rendering.md), [finding 1531](../findings/1531-checkbox-appearance-rendering.md), [the previous checkbox hit-target task](1365-todomvc-checkbox-hit-target.md), [frozen holdout-01 H4](../../tools/real_pages/holdout-01/README.md).

## Note

The ordinary painter and shell PNG must both be checked; the shell's native overlay is separate from the layout display list. The transparent positioned input must still own its center and dispatch `change` when clicked.
