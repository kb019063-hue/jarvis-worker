# `roundRect` rejects invalid radius lists before changing a path since Phase 466

**`roundRect` rejects invalid radius lists before changing a path since Phase 466** ([`docs/phases/466-roundrect-validates-radii.md`](docs/phases/466-roundrect-validates-radii.md), [finding 466](docs/findings/466-an-invalid-corner-still-drew.md)): negative scalar/DOMPoint components, `[]`, and `[1,2,3,4,5]` all returned normally on both direct and `Path2D` routes. Geometry's defensive clamp made negatives square, empty fell through to `rect`, and a fifth value vanished. Both bindings now throw **`RangeError`** for a negative component or a sequence outside 1..4, before direct geometry or `Path2D::add_op`; omitted radii and `-0` remain valid. The state boundary is the point: a mutation that called geometry and threw afterwards passed every exception assertion and failed Part 5 because the rejected box still painted. The suite protects direct `m_paths` and the recorded operation list separately, and updates only Phases 443/454's deliberate empty-list fallback assertions.

**Bite proof:** accepting negatives and throwing `TypeError` fail Part 1; late validation fails Part 5's forbidden pixel; truncating a fifth `Path2D` entry fails Part 4.

**Closed in Phase 475** ([phase](docs/phases/475-roundrect-negative-dimensions-flip-corners.md), [finding](docs/findings/475-roundrect-kept-radii-on-the-wrong-corners.md)): when width is negative, the shared geometry swaps TL↔TR and BL↔BR; when height is negative, it swaps TL↔BL and TR↔BR. Both flips compose, and the direct-context and `Path2D` routes are checked against positive normalized controls. No remaining `roundRect` corner-identity issue is known.

## Files

`src/render/Canvas2D.cpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/466-roundrect-invalid-radii.cpp`, `tests/suites/443-path2d-roundrect-radii.cpp`, `tests/suites/454-roundrect-elliptical-radii.cpp`, `tests/suites/475-roundrect-negative-dimensions-flip-corners.cpp`

## Described in

[`docs/phases/466-roundrect-validates-radii.md`](docs/phases/466-roundrect-validates-radii.md), [`docs/findings/466-an-invalid-corner-still-drew.md`](docs/findings/466-an-invalid-corner-still-drew.md); Phase 475: [`docs/phases/475-roundrect-negative-dimensions-flip-corners.md`](docs/phases/475-roundrect-negative-dimensions-flip-corners.md), [`docs/findings/475-roundrect-kept-radii-on-the-wrong-corners.md`](docs/findings/475-roundrect-kept-radii-on-the-wrong-corners.md); HTML §4.12.5.1

## Note

A clamp is not API validation, and “it threw” does not prove “it did not happen.” Catch the exception, then inspect the state the rejected mutator would have changed. Omitted radii and explicit `[]` are different inputs; test `-0` so `< 0` does not become `<= 0`.
