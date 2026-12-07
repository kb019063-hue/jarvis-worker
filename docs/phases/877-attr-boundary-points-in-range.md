# Phase 877 — Attr boundary points in Range

## 1. What was wrong

Phase 859's 200-case Range differential found 763 disagreements, all attributable to Attr boundaries. Range argument conversion used `node_argument()`, which only returned `object_val->dom_node`; Attr is an exotic `AttrState` object and has no `dom_node`. `setStart` and `setEnd` therefore threw `TypeError` before the standard's doctype-only check or offset validation. jsdom 31.0.0 and Chromium 158.0.0 both accept Attr at offset 0, throw `IndexSizeError` at offset 1, and continue to reject a doctype with `InvalidNodeTypeError`.

## 2. What changed

A Range `Boundary` now carries either a tree `Node` or the actual Attr `JsValue`. Attr boundaries preserve object identity for `startContainer`/`endContainer`, use length zero, and have their own disconnected root for Range normalization and comparison. `RangeState` traces retained Attr objects. Reads, comparisons and content operations that consume boundaries handle the Attr case; live child-list mutation hooks skip Attr boundaries, which are not in the mutated tree. The standard's doctype check remains before offset validation.

The Range corpus adds two detached-node probes: tree order within one detached root and normalization between different detached roots. A standalone suite covers attached and detached Attrs, offset-zero acceptance, offset-one errors, doctype errors, Attr-to-text normalization, detached tree order, and the live-range case during an unrelated tree mutation.

## 3. How it is verified

- `make -j2` → **Build complete: `build/litebird`**.
- `make -j2 suite SUITE=tests/suites/877-an-attr-may-be-a-range-boundary.cpp` → **1 suite passed**.
- `make diff-ranges` → **200 cases, 5,402 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals**; the ledger is exact with 0 lines.
- The detached-tree-order probe returned `tached #text@2-DIV@1 DIV` in Litebird, jsdom 31 and Chromium 158.

## 4. What is still open

No acceptance criterion of this task remains. Range behavior outside the 200-case corpus, Selection integration, and StaticRange are not expanded by this change.
