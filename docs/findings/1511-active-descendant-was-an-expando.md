# Finding 1511: the active descendant was an expando

`Element.prototype` had no `ariaActiveDescendantElement` accessor. A write
created an own JavaScript property: it neither reflected `aria-activedescendant`
nor forgot an explicit reference when the content attribute changed, and it
could expose a target across a forbidden shadow-tree boundary.

Phase 1511 is implementing the reflected nullable Element reference. Its
independent Chromium fixture and verification commands are recorded in
[the phase](../phases/1511-element-active-descendant-reference.md). Validation
is in progress; this finding does not yet claim the implementation is done.

Array-valued references, ElementInternals and actual accessibility-tree
construction remain outside this phase.
