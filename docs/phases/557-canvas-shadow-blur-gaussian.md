# Phase 557 — Canvas shadow blur is Gaussian

The `CanvasRenderingContext2D.shadowBlur` path still used three box passes. It
rounded `shadowBlur / 2` to an integer radius before filtering, even though
§4.12.5.1 maps half the property value to the Gaussian's standard deviation.
The separate Canvas `filter: blur()` path already had a normalized Gaussian in
`ImageFilter::blur`, so the shadow path disagreed with the filter implementation
and discarded fractional sigma.

## What changed

`ImageFilter` now shares one normalized, separable Gaussian kernel between its
colour blur and a new scalar `blur_alpha` helper. Both keep fractional sigma,
truncate support at three standard deviations, normalize against the full
kernel, and treat samples outside the canvas as transparent. `paint_shadow`
blurs the captured coverage plane with **sigma = `shadowBlur / 2`**; zero remains
a hard-edged shadow. The shadow colour, offset, compositing order, and alpha
handling are unchanged. The stored `shadowBlur` value is a `double`, so a valid
finite value is not rounded or overflowed before the kernel applies its
canvas-sized bound. The obsolete padding calculation was removed; capture is
still whole-canvas-sized.

## Oracle

`tests/suites/557-canvas-shadow-blur-gaussian.cpp` casts a one-pixel source with
a 4×4 offset so the shadow's centre is visible away from the shape. For
`shadowBlur = 2` (σ=1), it asserts alpha **41** at the centre, **25** one pixel
away on an axis, **15** diagonally, and **5** two pixels away. For
`shadowBlur = 1` (σ=0.5), it asserts **158**, **21**, and **3** at the same
three positions. These values distinguish the Gaussian kernel and fractional
half-value mapping from the former rounded three-box approximation.

## Verification

- `make -j2 test`: all **592 engine test suites** passed; the cross-origin
  Window/Location/MessageChannel suite passed **114 checks** with 0 failures.
  `ASAN_OPTIONS=detect_leaks=0 LITEBIRD_SUITE_SHARD=1/3
  LITEBIRD_SUITE_CUTS=canvas_shadow_blur_uses_gaussian_weights_and_fractional_sigma,the_bytecode_vm_returns_through_finalizers_and_outer_loops
  ./build-asan/test_suite` passed the isolated Phase 557 suite under ASan/UBSan
  (**1/1**).
- `make render-conformance`: **67/68** render pages matched (the remaining
  AVIF decoder case is the recorded known failure), body-origin **41/41**,
  Canvas `toDataURL` **45,016/45,016**.
- `make conformance`: **1,973/1,973**; `make js-conformance`: **1,154/1,158**
  with the same four listed failures, no crashes/timeouts, and the fixed probe
  **90/90**; `make dom-conformance`: **678/678**;
  `make url-conformance`: **1,188/1,188**; `make xml-conformance`:
  **1,718/1,718**.
- `make wpt`: **9,570/9,824** subtests, with all 254 failures accounted for by
  the repository's expected-failure list.
- `make diff-trees`: four batches of **1,500** pages, 0 differences from
  corrected parse5. `make diff-xml` (with lxml installed): **3,958/4,000**
  documents agreed with both Expat and lxml; **3,000/3,000** XML round trips
  preserved their trees.
- `make fuzz`: **400** parser mutations, **400** pipeline runs, **600** XML
  mutations, **2,400** media cases, **5,009** CSS Color inputs, and **2,000**
  Brotli mutations, all with 0 findings. `make deep`: **1,332** runs over
  **465** pages, 0 failures.
- `make asan-build` passed on the latest tree. A full `make asan` did not
  complete: its unit-test process was killed while running
  `deep_nesting_never_exhausts_the_native_stack`; no full sanitizer-suite pass
  is claimed. Rebuilding `build-asan/test_suite` with `-g0` and running the
  isolated Phase 557 suite passed under AddressSanitizer and
  UndefinedBehaviorSanitizer (**1/1**).
- `python3 tools/ci/check_suites.py`: **203** standalone suite files passed
  the one-file shape check; `python3 tools/ci/check_docs.py`,
  `python3 tools/ci/check_rows.py`, `make check-numbers`, and `git diff --check`
  passed. The README suite count is intentionally left for the landing session.

## What is still open

The capture buffer remains `width × height` even for a small primitive, so the
Gaussian alpha plane still costs whole-canvas storage and convolution. Shadow
coverage through `putImageData` remains absent by design; text shadows with a
gradient fill and `OffscreenCanvas` remain unmeasured. The seven text properties
measured with Phase 391 (`letterSpacing`, `wordSpacing`, `direction`,
`fontKerning`, `fontStretch`, `fontVariantCaps`, and `textRendering`) remain
`undefined`.
