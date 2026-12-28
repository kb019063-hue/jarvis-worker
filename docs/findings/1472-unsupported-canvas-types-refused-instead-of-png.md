# Finding 1472: Unsupported canvas types refused instead of PNG

The Canvas serialization paths treated a type without an encoder as a failure:
`toDataURL('image/gif')` returned `data:,`, `toBlob` delivered null and
`convertToBlob` rejected with `EncodingError`. The PNG type parser also carried
parameters into the output MIME label. HTML instead selects PNG for an
unsupported type; a failed encoding or zero-sized bitmap is a different case.

Phase 1472 uses the available PNG encoder for these requests, retaining the
existing actual-failure checks. Chromium 158 agreed on all 23 synchronous data
URL readings after the change, up from 9; 14 were mended and none lost. The
focused suite exercises the Blob paths and validates the resulting bytes.
Actual JPEG/WebP encoding and lossy quality settings remain open.

See [Phase 1472](../phases/1472-canvas-serialization-falls-back-to-png.md)
and [the task](../tasks/path2d-exists-since-phase-426.md).
