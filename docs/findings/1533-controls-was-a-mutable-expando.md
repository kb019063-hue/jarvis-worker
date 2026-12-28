# Finding 1533: the controls relationship was a mutable expando

`Element.prototype` has no `ariaControlsElements` accessor on the baseline.
Assignments create ordinary mutable own properties: they do not synchronize
`aria-controls`, resolve IDs, filter out-of-scope targets, return frozen
snapshots, or reset when the content attribute changes.

Phase 1533 is in progress. Its independently prepared Chromium oracle asks
114 questions, with 108 baseline differences. The implementation and completed
verification will be recorded in
[the phase](../phases/1533-element-controls-reference-array.md).

Other ARIA arrays and actual accessibility-tree semantics are separate work.
