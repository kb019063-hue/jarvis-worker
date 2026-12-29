# Finding 1577: five ARIA relationships were mutable expandos

After Phase 1533, `ariaControlsElements` is reflected, but
`ariaDescribedByElements`, `ariaDetailsElements`, `ariaErrorMessageElements`,
`ariaFlowToElements` and `ariaLabelledByElements` are still unrelated mutable
own properties when assigned. IDREFS are not resolved, native attributes do
not reset the assignments, and the results have no frozen snapshot identity.

Phase 1577 is in progress. Its independently measured Chromium 158 page
contains 795 snapshots across the five new properties, controls regression,
and same-source state/cache isolation. Completed implementation and verification
will be recorded in [the phase](../phases/1577-five-more-aria-reference-arrays.md).

`ariaOwnsElements` is absent in Chromium too, and remains explicitly open;
ElementInternals and actual accessibility-tree semantics are separate work.
