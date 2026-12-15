# Table-cell padding was answered but not laid out

**Finding 1112.** Plain HTML cells used to read `1px` padding from the
computed-style defaults but have zero padding in layout. Phase 1112 makes the
HTML padding hint, including a table's legacy `cellpadding`, available to
both cascades and layout, with author overrides and `revert` tested against
Chromium. It also corrects adjoining collapsed-border geometry and intrinsic
width calculations needed when the padding takes space.

Against Chromium 158 and baseline `d6b9722`, the padding, author-cascade and
multi-cell probes respectively mend 1,742 of 9,361, 423 of 1,297 and 666 of
961 readings, losing none. The first independent trial found 26 losses for
unresolved padding variables and fractional collapsed borders; the follow-up
fixes both and adds a 5,041-reading control page with no losses against the
returned head. Other table sizing and logical-padding discrepancies remain;
the phase gives examples and reproducible generator commands.

Phase: `docs/phases/1112-table-cell-padding.md`.
Task: `docs/tasks/990-a-table-cells-1px-padding-is-answered-and-not-laid-out.md`.
