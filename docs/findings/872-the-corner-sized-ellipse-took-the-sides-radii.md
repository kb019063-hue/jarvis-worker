# Finding 872 — the corner-sized ellipse took the side radii

**Severity:** a visible rendering defect on the grammar's *default* form:
every bare `radial-gradient(a, b)` was an `ellipse farthest-corner` that
ended at the sides, √2 too small in a box whose centre is the gradient's,
with the corners flat colour.

**Found by:** the landing session, 6 December, measuring `--render-png`
pixels against the standard's arithmetic and leaving the row with the table
(the task's file, renamed from `868-` to this phase's number as #728's
precedent has it).

**What changed:** `sample_radial_gradient` scales a corner-keyword ellipse
through its corner — the side keyword's aspect ratio, rx² = px² + py²·r²,
ry = rx/r (CSS Images 3 §3.2.1); circles were already exact and are
untouched (Phase 872).

**What this does not fix:**

- The terminal painter draws a gradient's first stop only and samples no
  ending shape, so terminals show no radial gradient at all — unchanged
  here, and a property of the cell grid, not of this defect.
- `radial-gradient` in `canvas` contexts is the explicit-radii form, which
  was never wrong.
