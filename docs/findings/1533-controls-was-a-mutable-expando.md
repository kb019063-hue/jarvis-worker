# Finding 1533: the controls relationship was a mutable expando

`Element.prototype` has no `ariaControlsElements` accessor on the baseline.
Assignments create ordinary mutable own properties: they do not synchronize
`aria-controls`, resolve IDs, filter out-of-scope targets, return frozen
snapshots, or reset when the content attribute changes.

Phase 1533 implements the accessor, native weak explicit lists and
null-namespace mutation invalidation, IDREFS lookup in one ordinary-tree walk,
and GC-traced private frozen-array caching. Conversion completes before native
mutation, and true Arrays are distinguished from array-backed arguments.

After merging main `deec6231c` and preserving both style-precision and ARIA
mutation hooks, the independent Chromium oracle asks 130 questions: main
differs on 118, fixed differs on 0, 118 mended and 0 lost. The native suite,
weak-lifetime/GC probes, 1,341 plain suites, required corpora/differentials,
focused ASan/UBSan suite and exclusive seven-lane mutation fuzzing pass.
A separate 13-question style-only control retains the same 3 disagreements
on main and with this PR (0 lost); its existing CSSOM rewrite fault is tracked
in a new task, not fixed or excluded by this phase. Commands,
counts, noisy added-work timings and the measured browser-specific explicit
duplicate/conversion semantics are recorded in
[the phase](../phases/1533-element-controls-reference-array.md).

Other ARIA arrays and actual accessibility-tree semantics are separate work.
