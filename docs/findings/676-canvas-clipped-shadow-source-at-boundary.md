# Finding 676: an off-canvas rectangle cast no on-canvas shadow

Capture was restricted to the canvas before offsetting the shadow, discarding
pixels that could have landed inside. Phase 676 fixes a bounded sharp solid
integer `fillRect` case, compares its pixels with Skia and records the broader
unfixed cases in the phase notes. The fix does not claim general off-canvas
capture for blur, transforms, filters or other primitives.
