# Finding 620: the clip discarded a shadow's source

With a clip at x=12..19, a rectangle at x=2..5 and shadowOffsetX=10,
Litebird painted no shadow inside the clip. Canvas applies the clip to the
result at the destination, not to the unshifted source. A fractional clip
edge also multiplied source coverage twice, once at capture and once at replay.
Phase 620 defers clipping during capture and retains it at replay; its tests,
Skia comparison, and remaining bitmap-bounds limitation are in
`docs/phases/620-clip-shadows-after-drawing.md`.
