# Finding 1469 — the individual transforms were dropped, and `transform-origin` was never read

**Status: fixed** for `translate`, `rotate` and `scale` and for `transform-origin`
on every transform. Still open: the rest of row 139 (`clip-path`, `clip`,
`filter: opacity(0)`, `mask-image`, a paused animation), percentages in
`translate`, and the rasterising of a rotated rectangle.

**Severity:** a box with `scale: 0` painted at full size; a box with `scale`,
`translate` or `rotate` (not `transform`) was painted where it stood; and every
`scale`, `rotate` and `transform: scale()` pivoted about the page's top-left
corner rather than the box's centre, so a scaled box moved as well as shrank.

**Cause.** Two faults, one symptom. The parser's list of supported properties
did not name the three individual transform properties, so their declarations
never reached the cascade. And the value of `transform-origin` was stored and
hashed but not read: `transform_matrix` was pushed to the painter as the bare
matrix, which applies about (0, 0) of the page. The first attempt that moved
only the origin left the individual properties unchanged; the second that
added only the properties painted the translation correctly but pivoted
`scale` about the page. Both were needed for the Chromium figures.

**Evidence.** Chromium 158.0.0 against `main` and the branch, one box per page,
pixel counts and bounding boxes (phase 1469, the table). A control: the
`transform:` form of each function, which `main` already parsed, painted the
same pixels as the individual property does after the fix.

**Not claimed.** The rasteriser paints a rotated rectangle as its bounding box
(4,340 pixels against Chromium's 2,108 for `rotate(30deg) scale(1.5)`); that is
a separate fault in the fill path, and the suite does not assert the count of a
rotated box.
