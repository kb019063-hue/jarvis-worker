# Finding 701: a translation changed the image filter

Transformed `drawImage` used bilinear sampling at every quality, so even an
integer translation prevented medium and high quality from selecting the box
filter. Axis-aligned inverse footprints now select the same filters as the
identity path, with a 64-by-64 footprint work bound.

`python3 tools/conformance/verify_canvas_transformed_smoothing.py` checks nine
cases against independently calculated checkerboard averages and passes 9/9;
`make suite SUITE=tests/suites/701-axis-transform-image-smoothing.cpp` passes
1/1 and failed before the change. Arbitrary affine and large-footprint
filtering and patterns remain open; no browser-equivalence claim is made.
