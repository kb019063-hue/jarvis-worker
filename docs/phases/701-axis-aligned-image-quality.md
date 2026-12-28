# Phase 701: image quality under axis-aligned transforms

The transformed `drawImage` path always used bilinear sampling, even when
`imageSmoothingQuality` selected the area or bicubic filter in the identity
path. A translation alone could therefore change a downscaled image.

For axis-aligned transforms, including reflections, the inverse transform
maps a device pixel to an axis-aligned source footprint. Use its width and
height to select the same area-downscale and high-quality bicubic-upscale
filters as the identity path. Disabled smoothing and low quality retain the
old sampler. The area walk is limited to at most 64 source pixels in each
axis; larger footprints retain the old bilinear behavior.

`make suite SUITE=tests/suites/701-axis-transform-image-smoothing.cpp` passes
1/1, and failed on the old code at the translated medium-quality case.
`python3 tools/conformance/verify_canvas_transformed_smoothing.py` passes 9/9
against separately calculated checkerboard pixel averages and point samples.
The suite also checks reflection, scale, upscaling, 1:1, disabled smoothing,
rotated and sheared fallback, and the large-footprint fallback.

Rotated and sheared footprints, footprints above the bound, and pattern
sampling still use the previous filtering. This is not a browser oracle, and
the existing filters' alpha and edge behavior are unchanged.
