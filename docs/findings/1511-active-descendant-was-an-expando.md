# Finding 1511: the active descendant was an expando

`Element.prototype` had no `ariaActiveDescendantElement` accessor. A write
created an own JavaScript property: it neither reflected `aria-activedescendant`
nor forgot an explicit reference when the content attribute changed, and it
could expose a target across a forbidden shadow-tree boundary.

Phase 1511 implements the reflected nullable Element reference. A native weak
assignment is scoped on each read; ordinary ID strings resolve in tree order;
nullish writes remove the content attribute and null-namespace mutations reset
the explicit assignment. The independent Chromium fixture measures 95 answers:
95 differed on the baseline, none differ with the implementation, 0 lost.
Native lifetime assertions, the focused ASan/UBSan suite, full plain regressions,
corpora/tree/XML differentials and exclusive mutation fuzzing all pass. Commands,
counts and added-work costs are recorded in
[the phase](../phases/1511-element-active-descendant-reference.md).

Array-valued references, ElementInternals and actual accessibility-tree
construction remain outside this phase.
