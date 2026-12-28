# Finding 877 — Attr boundary points were rejected as non-Node

## What was wrong

A Range setter treated a valid Attr boundary as though its argument were not a Node. Attr wrappers are exotic `AttrState` objects, not `JsObject::dom_node` wrappers, so `node_argument()` rejected them before Range could apply its doctype-only `InvalidNodeTypeError` rule or validate the boundary offset. jsdom 31.0.0 and Chromium 158.0.0 both accept offset 0 and throw `IndexSizeError` at offset 1; the engine previously threw `TypeError` for both.

## What changed

Range boundary points retain an Attr's actual object identity instead of requiring a tree `Node`. The zero-length Attr boundary is exposed by the Range getters, participates in root normalization and comparison, and is traced while the Range is live. Consumers that operate on tree nodes handle or guard the Attr case, and live-range mutation tracking no longer dereferences a null tree-node pointer for an Attr boundary. The doctype refusal remains unchanged.

The detached-node part of the original task is measured explicitly: points in one detached tree retain that tree's order, while endpoints in different detached roots normalize to the newly set point. Two cases were added to the Range corpus, and a standalone suite covers the Attr validation and the detached-root behaviors.

## Verification

- `make -j2` → **Build complete: `build/litebird`**.
- `make -j2 suite SUITE=tests/suites/877-an-attr-may-be-a-range-boundary.cpp` → **1 suite passed**.
- `make diff-ranges` → **200 cases, 5,402 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals**; the previous 763 disagreement lines are gone and the ledger is exact.
- The detached-tree-order probe agreed across Litebird, jsdom 31 and Chromium 158: `tached #text@2-DIV@1 DIV`.

## What is still open

No mismatch from this finding remains in the measured corpus. Range cases beyond that corpus, Selection integration and StaticRange remain outside this task.
