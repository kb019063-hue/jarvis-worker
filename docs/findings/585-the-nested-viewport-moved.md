# Finding 585: the nested viewport moved

A nested `<svg x="3" y="4" transform="translate(10 10)">` painted its
rectangle at `(13,14)` in Litebird and `(3,4)` in Chromium. A referenced SVG
had the same discrepancy, while a referenced rectangle's transform correctly
moved its paint in both engines. Phase 585 fixes nested viewport painting,
keeping the controls and [the measured limits](../phases/585-nested-svg-transforms.md).
