# Finding 1438 — the layout sheet left out standard inline styles

**Severity:** visible default-rendering mismatch, hidden by correct computed
style. `getComputedStyle` reads the standard HTML defaults from
`DomStyleBindings.cpp`; layout and paint use `StyleResolver.cpp`'s separate
user-agent sheet.

**What was wrong:** the layout sheet left out the standard text-decoration
rules for `u`, `ins`, `s` and `del`, and the yellow background and black text
for `mark`. It colored `a[href]` `#0066cc` rather than the standard link blue,
and gave `code` a `#f1f5f9` background the standard sheet does not have. The
text-decoration and inline-background painters already worked; layout simply
never supplied their standard values.

**Repro:** render `u`, `ins`, `s`, `del`, `mark`, an anchor with `href`, and
`code` with no author rules. `getComputedStyle` reports the standard lines,
mark colors, and link color, while layout draws no lines or mark band, gives
the link a different blue, and paints the extra code background.

**What changed:** Phase 1438 adds the standard text-decoration and color rules
to the layout sheet, and removes the code background. The focused suite checks
used style and paint, including that an `a` without `href` gets no link
presentation.

**Verification:** `make -j2 suite SUITE=tests/suites/1438-inline-elements-use-the-standard-user-agent-styles.cpp`
passed **1/1** suite.

**Still open:** no remaining part of Task 873. Its separate `center` and `q`
observations are outside the task's five steps.
