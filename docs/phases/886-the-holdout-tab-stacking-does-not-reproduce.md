# Phase 886 — the holdout's tab stacking does not reproduce

**Finding:** [`docs/findings/886-the-tab-stacking-was-read-from-an-older-run.md`](../findings/886-the-tab-stacking-was-read-from-an-older-run.md)

The geometry row's open item was that the APG automatic-tabs page stacks its
four tabs vertically, with `#tablist-1` reporting 784×22.5 while its children
stack to 181px. Re-measured on `main` `833da3b` with the holdout's own
pipeline (`capture.py` at the pinned SHA, the native driver, `run.py`), the
tabs do not stack. H2 passes both gates; the first tab click lands at
(101.903, 300) against Chromium's reference (101.88, 298.48); a layout dump
with the page's real stylesheets (`base.css` from the Reviewer-b repository,
`core.css`, `tabs.css`) puts all four tabs on one row. The 22.5 figure is the
`<h3 id="tablist-1">` heading, not the tab list.

This phase changes no engine code. It records the measurement in the task
file, so the row no longer describes a defect that the current engine does not
show, and it leaves the holdout's README (which describes the older run) to
its own owner.
