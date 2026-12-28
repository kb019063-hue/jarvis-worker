# The shaping-probe make target omits its WOFF dependencies

**Done in Phase 689** ([`docs/phases/689-shaping-probe-links-woff.md`](../phases/689-shaping-probe-links-woff.md), finding 689): the rule links `WoffDecoder.cpp` and `Deflate.cpp` and lists them as prerequisites.

Discovered during Phase 684's independent cmap14 shaping differential:
`make build/shaping-probe` compiles the adapter with FontRenderer and Unicode
tables only, then fails with an undefined reference to `decode_woff1`.
The renderer has depended on WoffDecoder since Phase 652.

**Still open:** add WoffDecoder/Deflate (or the appropriate engine object
set) to the target's link command and prerequisites, verify clean and
incremental builds, and retain the explicit font requirement for the oracle.
Do not add another implementation or a stub that silently refuses WOFF.

## Files

`Makefile`, `tools/shaping/probe.cpp`, `src/render/WoffDecoder.cpp`,
`src/net/Deflate.cpp`.

## Described in

[Phase 684](../phases/684-cmap14-variation-glyph-selection.md); [Phase 689](../phases/689-shaping-probe-links-woff.md), finding 689.

## Note

Phase 684 used the existing adapter linked directly against normal engine
objects, including WoffDecoder/Deflate, for before/after measurements. This
is an open build-tooling issue, not a new cmap14 compatibility limitation.
