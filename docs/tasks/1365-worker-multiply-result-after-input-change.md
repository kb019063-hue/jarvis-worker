# The worker multiply result stays at zero after input changes

**The worker multiply result stays at zero after input changes.** On the December 23, 2026 rerun of frozen November holdout-02 H2, Litebird read `Result: 0` initially and still read `Result: 0` after typing `6` and `7` and pressing Tab after each. Chromium 131 reached `Result: 42`; Litebird's H2 remains failed (holdout-02: 2/4). A separate read-only diagnostic found `typeof Worker` is `function` and Tab moves focus from `number1` to `number2` and then to an empty ID. The field values were `06` and `07` in both engines; that is not itself a failure. The native process exited 0.

**Still open:** determine where the frozen page's input `change` → `Worker.postMessage` → worker reply → `.result` update path stops, and make the frozen end-to-end assertion pass. The earlier November attribution that Tab never moved focus no longer describes this run. The frozen gate does not distinguish `change` delivery from message handling; the diagnostic's result does not prove that a worker received or returned a message. Keep that uncertainty until an event/message probe separates the stages.

## Files

`tools/real_pages/holdout-02/steps.json`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-02/H2.log`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-02/litebird.json`, `tools/real_pages/holdout-rerun-2026-12-23/holdout-02/worker-diagnostic.log` (evidence; frozen files are not to be changed).

## Described in

[December rerun](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#holdout-02); [November holdout-02 H2](../../tools/real_pages/holdout-02/README.md); [Phase 228](../phases/228-the-tab-key-moves-the-focus.md), [finding 232](../findings/232-the-tab-key-moved-an-index.md); HTML Standard, `change` and dedicated workers.

## Note

Reproduce with `python3 tools/real_pages/holdout-02/run.py CAPTURE_ROOT RESULTS NATIVE_DRIVER`; the [rerun instructions](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#visual-scope-and-reproducibility) build and run the frozen driver. The separate diagnostic is read-only and is not part of the frozen gates. A next probe should distinguish blur/`change`, the posted values, worker receipt, and the returned message without rewriting the original assertion.
