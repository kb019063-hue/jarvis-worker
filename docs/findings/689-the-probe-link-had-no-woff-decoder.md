# Finding 689: the shaping probe could not link once fonts could be WOFF

Status: **resolved**. Phase 689, `docs/phases/689-shaping-probe-links-woff.md`.

## The finding

`make build/shaping-probe` failed to link. `FontRenderer` had called
`decode_woff1` since Phase 652, but the probe's rule listed only the TrueType
path's sources. Its prerequisites also omitted `WoffDecoder.cpp` and
`Deflate.cpp`, so editing them did not rebuild the probe.

## Why nothing noticed

The probe is built only by hand or by the shaping oracle, which needs an
explicit `SHAPING_FONT`. No CI job ran the target, and the unit suites link the
engine's objects, which already include the decoder.

## The fix

The rule links the two sources and lists them as prerequisites (Phase 689,
section 2). Verified from a clean target, incrementally, and with WOFF fonts.
