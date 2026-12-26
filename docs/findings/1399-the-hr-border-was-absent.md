# Finding 1399 — the `hr` border was absent from layout's user-agent sheet

**Severity:** visible rendering omission, hidden by a correct computed-style
answer. `getComputedStyle` reads the script-facing HTML defaults; painting
uses a separate layout sheet.

**What was wrong:** the layout sheet already made `hr` a block, but did not
supply its standard border. The script-facing sheet did supply `border-style:
inset`, `border-width: 1px`, and `color: gray`, so a style-only check could
say the border was present even though layout had no used inset border for
the painter. The inset painter itself was already implemented in Phase 512.

**Repro:** an `hr` with only layout constraints from the author — for
example `width: 40px; margin: 0` — reads the inset border from
`getComputedStyle`, but the layout style has no inset border and paints no
rule. No explicit author `border` declaration is needed to expose the gap.

**What changed:** the layout user-agent sheet now applies the standard 1px
inset border and gray color to `hr`. A focused suite checks the resolved
style, used size, and inset tones; a pixel reftest independently checks the
paint. See [Phase 1399](../phases/1399-the-standard-hr-border-is-painted.md).

**Verification:** `make -j2 test` passed **1224/1224** engine suites and
**114/114** cross-origin checks; `make -j1 render-conformance` passed
**92/92** pages (plus **41/41** body-origin pages and **45016/45016** canvas
checks); `make -j1 reftests` rendered **502** pairs with **368** agrees and
**134** ledgered disagrees, exactly matching the ledger.

**Still open:** this closes only task 873's step 5. Step 4's layout rules for
text decorations and colors remain open and were not changed here.
