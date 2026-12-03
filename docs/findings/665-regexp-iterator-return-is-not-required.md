# Finding 665: RegExp String Iterator does not have a built-in return

The task note called `return` an open RegExp String Iterator issue, but the
standard gives its prototype `next` and `Symbol.toStringTag`, not `return`.
The missing method is correct. Phase 665 checks actual IteratorClose behavior
with both absent and supplied methods and updates the task without claiming a
code fix; the phase records its standard reference and Node comparison.
