# Phase 1394 — November holdout interactions

## What was wrong

The December 23 rerun of the frozen November holdouts passed 3/4 on holdout-01 and 2/4 on holdout-02. TodoMVC's completion checkbox was hit as its unassociated sibling label. A declarative popover was visible before Show and after Hide. The worker page emitted `input` and `blur` but no `change`; even after delivering `change`, an immediate read could race the worker's queued owner-agent reply.

## What changed

- Hit testing now separates positioned auto/zero boxes from in-flow boxes and uses the topmost eligible stacking candidate. It still uses the actual target; an unassociated label is not forwarded to the checkbox.
- A popover's live open state is separate from its attribute. The HTML and CSS paths expose its default hidden/open display and `:popover-open`; declarative invoker buttons activate `show`, `hide`, or `toggle`. Script methods dispatch `beforetoggle` and coalesced `toggle` events; opening can be canceled. Attribute removal closes an open popover.
- Text and number inputs and textareas track edits since focus or Enter. Focus loss emits `change` before `blur` only when the current value differs from that baseline; script-only writes do not commit. Enter commits once. The shell yields for a bounded input turn after committing so a queued worker reply can update the DOM before the next observation.

## Verification

Run the native driver against the unchanged frozen captures and steps (the [December rerun instructions](../../tools/real_pages/holdout-rerun-2026-12-23/README.md#visual-scope-and-reproducibility) explain capture and reference setup):

```sh
make -j2 suite SUITE=tests/suites/1394-holdout-interactions.cpp
python3 tools/real_pages/holdout-01/run.py build/holdout-fix/sites-01 build/holdout-fix/results-01 build/holdout-fix/driver
python3 tools/real_pages/holdout-02/run.py build/holdout-fix/sites-02 build/holdout-fix/results-02 build/holdout-fix/driver
```

Both native holdouts pass **4/4**. The focused suite covers checkbox stacking and unassociated labels, popover state and cancelation, text commit order, and an immediate worker reply after Tab. The frozen gate/driver and capture files are unchanged; the Chromium 131 reference passed **4/4** on each set.

## Still open

Exact visual parity is separate from the frozen gates and is not claimed here. The general popover top layer, light dismiss and complete API are not implemented by this fix. The worker implementation was not changed; this fixes event delivery and shell settlement.
