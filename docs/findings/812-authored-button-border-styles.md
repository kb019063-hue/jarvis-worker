# Finding 812 — authored button borders must not use the default theme shortcut

Status: **fixed narrowly** by [Phase 812](../phases/812-authored-button-border-styles.md).
A default-colored, 2px non-solid border was accidentally treated as native
chrome, reducing its display-list width to 1px. The guard now requires all four
styles to be solid; other border painting limitations remain.

An independent headless Chromium 131.0.6778.0 check used empty `button` and
`div` elements at (20,20), each 100×32 border-box, on white, with zero padding,
2px radius, `#efefef` background, and `border:2px STYLE #767676`. For dashed,
dotted and double, each Chromium button frame equaled its corresponding div
frame exactly (800×600, full RGBA, zero differing pixels). Chromium measured
all six boxes at (20,20,100,32). The fixed engine likewise produced equal
button and div frames in each pair. These within-engine controls establish that
this case is treated as CSS chrome, not that the engine's pixels equal
Chromium's or that other authored declarations are covered. The focused
suite directly tests default and mixed per-edge cases as well.

The H3 default button does not meet the changed condition, so this fix should
not be counted as progress on its remaining exact-pixel mismatch. See
[finding 517](517-chromium-native-control-pixels.md).

On the Phase 812 tree, fresh Chromium 131 H3 frames against the engine still
have **747 / 4,609 / 747** differing RGBA pixels (before/open/after), the same
counts as the prior baseline in finding 517; all six interaction observations
pass. Counts alone do not establish identical engine frames. Full-frame pixel
parity is not met.
