# Finding 1577: five ARIA relationships were mutable expandos

After Phase 1533, `ariaControlsElements` is reflected, but
`ariaDescribedByElements`, `ariaDetailsElements`, `ariaErrorMessageElements`,
`ariaFlowToElements` and `ariaLabelledByElements` are still unrelated mutable
own properties when assigned. IDREFS are not resolved, native attributes do
not reset the assignments, and the results have no frozen snapshot identity.

Phase 1577 shares the reflected-array algorithm with a typed relationship
and independent weak lists and hidden frozen-array cache keys. Native
null-namespace mutation invalidates only its own relationship; input
conversion completes before mutation. Rare retains one pointer to lazily
allocated explicit-list storage, rather than six always-present vectors.

The independent Chromium 158 page contains 797 snapshots across the five new
properties, controls regression, and same-source state/cache isolation:
601 mended, 0 lost. Native weak lifetime/self-cycle assertions, 1,350 plain
suites, required corpora/differentials, the focused ASan/UBSan suite and
exclusive seven-lane fuzz all pass. Existing single-reference and controls
suites pass, and ARIA string reflection remains 238/238 against jsdom.
Commands, source pins, exact counts and added-work costs are in
[the phase](../phases/1577-five-more-aria-reference-arrays.md).

`ariaOwnsElements` is absent in Chromium too, and remains explicitly open;
ElementInternals and actual accessibility-tree semantics are separate work.
