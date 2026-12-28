# Finding 783 — grid columns past the explicit template were clamped

**Severity:** layout correctness. An item whose `grid-column` lies beyond the
explicit template could overlap an existing item instead of creating tracks.

**Found by:** Phase 739's open list, measured against Chromium 158 for this
change. With two 100px tracks, an 8px gap and `grid-column:3`, Chromium starts
the item at x=216; the engine placed it at x=108. The original placement code
in Phase 723 (`d743e94b`) bounded item coordinates to `num_cols`, which was the
size of the explicit template. There was no computed `grid-auto-columns` value.

The reference page and the suite exercise fixed implicit tracks, spans, cyclic
sizes, row-locked placement and an auto track beside flexible tracks. See
[Phase 783](../phases/783-implicit-grid-columns.md) for measured results and
remaining limitations.
