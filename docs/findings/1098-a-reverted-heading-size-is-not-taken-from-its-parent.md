# Finding 1098 — a reverted heading's size is taken against the default, not the parent

The user-agent sheet gives `h1`, `h2`, `h3`, `small`, `sub` and `sup` relative
sizes (`2em`, `1.5em`, `1.17em`, `smaller`). Under `all: revert` and
`font-size: revert` the engine's reader pushed that relative value onto the
chain and ended the walk, so it was taken against 16px, not the parent's size.

A written `font-size: 2em` already walked on to the parent, so the bug was only in
the revert path. Phase 1098 makes both revert forms go through one helper that
walks on, and the sizes then match Chromium 158 and jsdom 31 in nested and
`rem` cases as well.

Still open beside it, in row 861: `td` `vertical-align` reads `inherit` where the
references read `middle`, because the `inherit` keyword is not resolved against
the parent (`td` → `tr` → `tbody`).
