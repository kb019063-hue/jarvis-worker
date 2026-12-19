# A Range, named by two boundary points, by three implementations

Phase 859's 200-case lane found 763 of 5,402 mismatches: Attr boundaries were rejected. **Done in Phase 877** ([phase](../phases/877-attr-boundary-points-in-range.md), [finding](../findings/877-attr-boundary-points-in-range.md)): offset 0 works; offset 1 raises `IndexSizeError`.

Rechecked in Phase 1223: `diff_ranges.py` reports 5,402 answers, 0 disagreements; the Phase 877 suite passes.

**Still open:** nothing in the corpus. Broader Range behavior, Selection and StaticRange are outside scope.

## Files
`src/js/DomTraversalBindings.cpp`

## Described in
DOM §5.2; Phases 859 and 877.

## Note
`make diff-ranges`.
