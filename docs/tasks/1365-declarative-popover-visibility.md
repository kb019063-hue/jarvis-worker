# A declarative popover is visible before Show and after Hide

**A declarative popover is visible before Show and after Hide.** On the December 23, 2026 rerun of frozen November holdout-02 H1, Litebird reported `initially hidden: 'false'` and `hidden again: 'false'`. The `shown with text` check passed, but the content was already visible. The driver hit both invoker buttons; the process exited 0. Chromium 131 passed all three visibility checks; Litebird's H1 remains failed (holdout-02: 2/4).

**Phase 1394:** added separate popover state, default hidden/open styles, `:popover-open`, and declarative Show/Hide activation. The frozen H1 now passes all three gates: initially hidden, shown with text, and hidden again. A canceled click does not open it, and canceling `beforetoggle` prevents opening. See [Phase 1394](../phases/1394-november-holdout-interactions.md) and [finding 1394](../findings/1394-holdout-interaction-state-and-targets.md).

**Still open:** no frozen visibility or invoker gate remains open. General top-layer ordering, light dismiss, and the complete popover API are separate from this fixture.

## Files

`tools/real_pages/holdout-02/steps.json`, `tools/real_pages/holdout-02/observe.js`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-02/H1.log`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-02/litebird.json` (evidence; frozen files are not to be changed).

## Described in

[December rerun](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#holdout-02); [November holdout-02 H1](../../tools/real_pages/holdout-02/README.md); HTML Standard, popover state and invoker buttons.

## Note

The native after frame differs from Chromium by 3,620 of 480,000 pixels; that comparison includes different visibility states and is not a rendering-only score. Reproduce with `python3 tools/real_pages/holdout-02/run.py CAPTURE_ROOT RESULTS NATIVE_DRIVER`; the [rerun instructions](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#visual-scope-and-reproducibility) build and run the frozen driver. The page has a `popover` element and separate `popovertargetaction=show` and `hide` buttons.
