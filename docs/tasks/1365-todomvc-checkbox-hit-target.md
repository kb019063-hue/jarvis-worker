# TodoMVC's completion checkbox center hits its sibling label

**TodoMVC's completion checkbox center hits its sibling label.** On the December 23, 2026 rerun of the frozen November holdout-01 H4, typing `Buy mangoes` and pressing Enter added exactly one visible item and cleared the input. The frozen driver then found `.todo-list .toggle` at `(145, 225.4)`, but the hit was `label#`, not the checkbox. It refused to click a different target and stopped before the completion and `0 items left` assertions. The driver exited 0; this is a gate failure, not a crash. Chromium 131 passed the whole task; Litebird's H4 remains failed (holdout-01: 3/4).

**Still open:** the checkbox center must hit the checkbox, and the frozen completion and visible-count gates must pass without changing the driver or redirecting a click on a label. The pinned TodoMVC template has an unassociated sibling `<label>` (no `for` and it does not contain the checkbox), so forwarding that label click to the checkbox would be incorrect HTML. Phase 251 fixed a separate label-activation guard for genuinely associated labels; it does not explain or fix this hit-target mismatch. Investigate checkbox/label geometry and hit testing separately from label activation.

## Files

`tools/real_pages/holdout-01/steps.json`, `tools/real_pages/holdout-01/drive.cpp`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-01/H4.log`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-01/litebird.json` (evidence; frozen files are not to be changed).

## Described in

[December rerun](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#holdout-01); [November holdout-01 H4](../../tools/real_pages/holdout-01/README.md); [Phase 251](../phases/251-label-activation-respects-interactive-content.md), [finding 255](../findings/255-label-click-forwarded-through-interactive-content.md); HTML Standard, label activation and interactive content.

## Note

The native trace stops at the wrong hit: it says nothing about whether completion would pass after a correctly hit checkbox. Reproduce with `python3 tools/real_pages/holdout-01/run.py CAPTURE_ROOT RESULTS NATIVE_DRIVER`; the [rerun instructions](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#visual-scope-and-reproducibility) build and run the frozen driver. Keep the two completion assertions and the mismatch refusal intact.
