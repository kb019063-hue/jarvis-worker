# Finding 1209: Offscreen native state and its own mirrors diverged

Saving and restoring the renderer's 2D state did not restore the context's
own ordinary colour, line width and composite-operation mirrors. Updating them
with setters on restore would change the already-restored native paint and
could turn translucent colours opaque; always copying native values also
loses correct-by-coincidence reads after invalid assignments.

Phase 1209 records eligible mirror values on the same bounded stack as object
paints and updates only existing engine-owned properties on a successful pop.
It deliberately leaves invalid, nonnumeric and non-legacy colour states for
future setter and context-interface work. See the phase for browser controls,
the initially rejected wider cut, and verification.
