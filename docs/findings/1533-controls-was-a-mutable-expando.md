# Finding 1533: the controls relationship was a mutable expando

`Element.prototype` has no `ariaControlsElements` accessor on the baseline.
Assignments create ordinary mutable own properties: they do not synchronize
`aria-controls`, resolve IDs, filter out-of-scope targets, return frozen
snapshots, or reset when the content attribute changes.

Phase 1533 implements the accessor, native weak explicit lists and
null-namespace mutation invalidation, IDREFS lookup in one ordinary-tree walk,
and GC-traced private frozen-array caching. Conversion completes before native
mutation, and true Arrays are distinguished from array-backed arguments.

The independent Chromium oracle asks 124 questions: baseline differs on 117,
fixed differs on 0, 117 mended and 0 lost. The native suite, weak-lifetime and
GC probes, 1,320 plain suites, required corpora/differentials, focused
ASan/UBSan suite and exclusive seven-lane mutation fuzzing pass. Commands,
counts, noisy added-work timings and the measured browser-specific explicit
duplicate/conversion semantics are recorded in
[the phase](../phases/1533-element-controls-reference-array.md).

Other ARIA arrays and actual accessibility-tree semantics are separate work.
