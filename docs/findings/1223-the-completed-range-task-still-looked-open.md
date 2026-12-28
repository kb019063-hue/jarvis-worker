# Finding 1223 — a completed Range defect stayed in the task queue

## What was wrong

The task file and Open tasks row for Phase 859 still said that Attr boundary points caused 763 Range mismatches, although Phase 877 had accepted Attr at offset zero, retained the `IndexSizeError` at offset one, and cleared the measured lane.

## What changed

No engine defect was found or changed in this phase. The task record now points to Phase 877's implementation and this phase's re-verification; the obsolete open row is struck.

## Verification

The current Range differential passes all 5,402 answers, and the Phase 877 regression suite passes. See [Phase 1223](../phases/1223-range-attr-boundaries-were-already-fixed.md) and the linked task file.

## What is still open

Nothing in the 200-case Range lane. Unmeasured Range behavior, Selection integration and StaticRange are outside this finding.
