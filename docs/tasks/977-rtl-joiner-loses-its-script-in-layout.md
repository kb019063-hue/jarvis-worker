# An RTL joiner can lose its script in a layout fragment

**Still open:** layout can shape a trailing ZWJ separately from its strong
RTL neighbor. A font with a Latin-only `ccmp` substitution for the joiner
then executes that Latin feature, although shaping the complete RTL text
correctly does not. This is pre-existing on main32f024b, not a regression
from Phase 977's missing-space output repair.

Reproduce with `tests/font/977-consume-space.ttf` (or its no-space twin):
its `ccmp` substitutes CGJ/ZWNJ/ZWJ by a visible alternative only for `latn`.
At20px render U+05D0+U+200D in that family. Direct shaping and the public
complete-text shaper give the base only,160 black pixels/10px; layout/CLI
paints328/22. Arabic, Syriac, Nko and Thaana counterparts do the same.
`977-check-ignorable-render.py --diagnostic-fragments` keeps these ten
intentionally red questions separately from the output-policy acceptance.
The independent526-case browser/main/candidate trials still ask them:
all widths agree (20px), but Chromium paints160/10 versus328/22 on both
main and candidate. This is a paint-only script-fragment disagreement.

Repair script-context propagation across layout shaping fragments without
changing named matching or incorrectly suppressing GSUB-consumed controls.
A Latin run genuinely consuming a mapped joiner must keep its visible
substitution. Retain complete-text/native/public, real CLI and independent
browser ink controls, with zero LOST across other scripts and font features.

## Files

`src/layout/LayoutBox.cpp`, `src/render/FontRenderer.cpp`, `tests/font/977-*`.

## Described in

[Phase 977](../phases/977-default-ignorables-without-space.md).

## Note

This is a script-context boundary, not a reason to remove every glyph0,
disable the font's feature or broaden missing-space deletion to visible
GSUB output. Wider paragraph/word context is separately tracked in
[the danda-context task](927-danda-loses-paragraph-context.md).
