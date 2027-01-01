# An `@font-face` oblique descriptor names no angle

**An `@font-face { font-style: oblique <angle> }` descriptor's angle is dropped, since Phase 1329** ([`docs/phases/1329-an-oblique-names-its-own-angle.md`](../phases/1329-an-oblique-names-its-own-angle.md), finding 1329): the `font-style` *property* now carries an angle through the grammar, the cascade, inheritance, the `font` shorthand and the paint, but the `@font-face` **descriptor** is still read by [`src/css/CssParser.cpp`](../../src/css/CssParser.cpp)'s descriptor branch as a keyword alone (`normal`/`italic`/`oblique`), so `font-style: oblique 10deg` in a face block is dropped and a face that declares the slant it was drawn at declares nothing. Chromium 158 keeps the descriptor and echoes `"oblique 10deg"` for a box that uses the face.

**What is left:** the descriptor grammar takes the angle (the property's reader in `include/litebird/css/CssText.hpp` already parses it), the parsed angle is kept on the `@font-face` rule's style, and face matching compares it the way it compares the keyword — the piece with no home yet is the range matching CSS Fonts 4 §4.5 describes for an `oblique <angle>` descriptor (a face whose angle is 10deg is a match for a requested `oblique 10deg`, and a candidate for a requested `oblique` by §5.2.2's nearest-angle rule). Nothing here changes the synthesised shear of the Phase 1329 property.

## Files

`src/css/CssParser.cpp` (`font-style` in the `@font-face` descriptor branch), `include/litebird/css/CssText.hpp` (`css_oblique_font_style`, `css_oblique_angle_degrees`), the face-selection path in `src/css/StyleResolver.cpp` and the registry in `src/render/FontRenderer.cpp`

## Described in

`docs/phases/1329-an-oblique-names-its-own-angle.md`, `docs/findings/1329-the-oblique-angle-was-a-keyword.md`
