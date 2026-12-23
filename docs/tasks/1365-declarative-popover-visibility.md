# A declarative popover is visible before Show and after Hide

**A declarative popover is visible before Show and after Hide.** On the December 23, 2026 rerun of frozen November holdout-02 H1, Litebird reported `initially hidden: 'false'` and `hidden again: 'false'`. The `shown with text` check passed, but the content was already visible. The driver hit both invoker buttons; the process exited 0. Chromium 131 passed all three visibility checks; Litebird's H1 remains failed (holdout-02: 2/4).

**Still open:** a declarative `[popover]` must start hidden, Show must expose it with its text, and Hide must hide it again. The frozen task does not distinguish initial UA visibility from invoker behavior: neither hiding gate passed, and the Show gate alone cannot show that the button did anything. Investigate default display/visibility and invoker activation separately; do not weaken the initial-hidden or hidden-again gates.

## Files

`tools/real_pages/holdout-02/steps.json`, `tools/real_pages/holdout-02/observe.js`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-02/H1.log`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-02/litebird.json` (evidence; frozen files are not to be changed).

## Described in

[December rerun](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#holdout-02); [November holdout-02 H1](../../tools/real_pages/holdout-02/README.md); HTML Standard, popover state and invoker buttons.

## Note

The native after frame differs from Chromium by 3,620 of 480,000 pixels; that comparison includes different visibility states and is not a rendering-only score. Reproduce with `python3 tools/real_pages/holdout-02/run.py CAPTURE_ROOT RESULTS NATIVE_DRIVER`; the [rerun instructions](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#visual-scope-and-reproducibility) build and run the frozen driver. The page has a `popover` element and separate `popovertargetaction=show` and `hide` buttons.
