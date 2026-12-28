# Finding 1394 — holdout interaction state and targets

## What was wrong

Three frozen failures had different causes. A transparent, positioned TodoMVC checkbox and its later, normal-flow label occupied the same point; the hit search chose the label. A `[popover]` was treated like ordinary content regardless of its live state, so Show and Hide had no observable effect. The shell delivered `blur` but not `change` after editing an input; the worker's reply also had to be given a turn on the owner event loop before an immediate read.

## What changed

Hit testing now honors the stacking order of auto/zero positioned boxes. Popover state, default display, selectors and invoker activation are connected; initial visibility and hiding are not inferred from the Show gate. Focus tracks user edits and emits `change` at the point Chromium does. The shell drains queued work after a commit, including a worker reply that arrives on a separate agent.

## Verification

```sh
make -j2 suite SUITE=tests/suites/1394-holdout-interactions.cpp
python3 tools/real_pages/holdout-01/run.py build/holdout-fix/sites-01 build/holdout-fix/results-01 build/holdout-fix/driver
python3 tools/real_pages/holdout-02/run.py build/holdout-fix/sites-02 build/holdout-fix/results-02 build/holdout-fix/driver
```

The focused suite passes. The frozen native holdouts each pass **4/4**; H2 of holdout-02 now reads `Result: 42`. The frozen manifests, steps, drivers, observers and captures were not modified.

## Still open

No frozen gate remains open. General popover top-layer and dismissal behavior, and exact visual parity with Chromium, are separate work; the Worker implementation itself was not changed.
