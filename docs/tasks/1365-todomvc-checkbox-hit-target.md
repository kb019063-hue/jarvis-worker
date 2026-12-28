# TodoMVC's completion checkbox center hits its sibling label

**TodoMVC's completion checkbox center hits its sibling label.** On the December 23, 2026 rerun of the frozen November holdout-01 H4, typing `Buy mangoes` and pressing Enter added exactly one visible item and cleared the input. The frozen driver then found `.todo-list .toggle` at `(145, 225.4)`, but the hit was `label#`, not the checkbox. It refused to click a different target and stopped before the completion and `0 items left` assertions. The driver exited 0; this is a gate failure, not a crash. Chromium 131 passed the whole task; Litebird's H4 remains failed (holdout-01: 3/4).

**Phase 1394:** fixed hit testing to separate positioned auto/zero boxes from normal flow and to choose the topmost eligible candidate at a point. The checkbox center now hits `input#` and toggles; the frozen completion and `0 items left` gates pass. The unassociated sibling `<label>` (no `for`, and it does not contain the checkbox) remains unassociated; a click on the label itself still does not toggle the checkbox. Phase 251's separate associated-label guard is unchanged. See [Phase 1394](../phases/1394-november-holdout-interactions.md) and [finding 1394](../findings/1394-holdout-interaction-state-and-targets.md).

**Still open:** no frozen checkbox gate remains open. The historical pixel differences are not part of this fix.

## Files

`tools/real_pages/holdout-01/steps.json`, `tools/real_pages/holdout-01/drive.cpp`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-01/H4.log`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-01/litebird.json` (evidence; frozen files are not to be changed).

## Described in

[December rerun](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#holdout-01); [November holdout-01 H4](../../tools/real_pages/holdout-01/README.md); [Phase 251](../phases/251-label-activation-respects-interactive-content.md), [finding 255](../findings/255-label-click-forwarded-through-interactive-content.md); HTML Standard, label activation and interactive content.

## Note

The native trace stops at the wrong hit: it says nothing about whether completion would pass after a correctly hit checkbox. Reproduce with `python3 tools/real_pages/holdout-01/run.py CAPTURE_ROOT RESULTS NATIVE_DRIVER`; the [rerun instructions](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#visual-scope-and-reproducibility) build and run the frozen driver. Keep the two completion assertions and the mismatch refusal intact.
