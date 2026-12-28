# A ligature is formed across seven default-ignorable code points where the browser forms none, and not across four where it does

Found by the landing session on 9 December 2026 on the pages that tried
#977 (an ignorable paints nothing when the font has no space glyph;
Virel), and older than it: `main` at `a7a3bce` and `main` with #977 paint
alike, and the font here is the one that has a space glyph. In Chromium
158.

The font is `tests/font/977-space.ttf`, in which `liga` makes one glyph of
`A` and `B` (18 by 16 pixels at 20px, where `A` and `B` apart are 10 by 16
and 8 by 12, the second beginning at 20). The text is `A`, one code point,
`B`, at 20px, black on white; Chromium's screenshot and
`build/litebird --render-png` of the same page. "One glyph" is 288 black
pixels, 18 wide; "two letters" is 256 black pixels, 28 wide.

| between `A` and `B` | Chromium 158 | here |
| :--- | :--- | :--- |
| nothing | one glyph | one glyph |
| U+00AD, U+034F, U+200B, U+200D, U+200E, U+202A, U+2060, U+2061, U+2066, U+2069, U+FE00, U+FE0E, U+FEFF, U+1D173, U+E0001, U+E0100, U+E01EF (17) | one glyph | one glyph |
| U+061C, U+17B5, U+200C (3) | two letters | two letters |
| U+202C, U+2064, U+206A, U+206F (4) | one glyph | **two letters** |
| U+17B4, U+180B, U+180E, U+2065, U+FFF0, U+FFF8, U+E0020 (7) | two letters | **one glyph** |

The font maps the seven of the last line to a glyph of their own, and does
not map the four of the line above it; whether that is what decides it in
the browser was not measured. Eight more code points asked (U+115F,
U+1160, U+180F, U+200F, U+202E, U+3164, U+FE0F, U+FFA0) paint something
else in one or both, and are not in this table.

**Still open:** none of the eleven code points in this task (see below).

Done in Phase 1035 ([phase](../phases/1035-a-ligature-across-a-default-ignorable.md),
[finding](../findings/1035-a-ligature-across-a-default-ignorable.md)):
all 31 table entries match Chromium 158 pixel-for-pixel on `977-space.ttf`
(`U+202C`, `U+2064`, `U+206A`, `U+206F` now form the `AB` ligature; `U+17B4`,
`U+180B`, `U+180E`, `U+2065`, `U+FFF0`, `U+FFF8`, `U+E0020` stay two separate
letters), and `U+180F`, `U+200F`, `U+202E` from the note plus CSS
`font-variant-ligatures`/`font-feature-settings`, `<bdo dir="rtl">` visual-order
shaping, and `Canvas2D` `measureText`/`fillText` also match Chromium 158
(`61/61` exact in `--render-png`, `33` mended / `0` lost; `779` mended / `0`
lost across the `18,460`-line Chromium 158 `lig` trial; `58` mended / `0` lost
in the `54`-case Canvas `measureText` + `fillText` trial). Only the four
Hangul fillers (`U+115F`, `U+1160`, `U+3164`, `U+FFA0`) still differ between
host fallback in Chromium 158 and `.notdef` on `977-space.ttf` (matching `main`
and direct HarfBuzz 12.1.0 shaping).
