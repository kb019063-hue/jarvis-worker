# Finding 717 — The ex was half an em, and textRendering was furniture

**Severity:** two of row 56's four open items were answers the engine gave
without looking. `letterSpacing: "1ex"` spaced by half an em — a number that
is right only where the face's lowercase is half the point size, and wrong
everywhere else, by an amount that grows with the size it is set at (24
against 27 at 48px of this face, 48 against 53 at 96px). And
`ctx.textRendering = "optimizeSpeed"` was accepted, serialised, restored by
`save()`/`restore()`, and changed nothing at all: the shaper kerned the same
pair the same way whatever the page asked, because the flag was never read.

**Found by reading row 56's "Still open" against the two parsers that take a
font.** The row said "`ex` is half an em, not `sxHeight`" and "`textRendering`
does nothing"; the code said `v * font_size * 0.5f` twice — once for the
canvas spacings, once for filter values, two parsers written the same wrong
shortcut — and `layout_text` computed its kern flag from `font_kerning`
alone, with `text_rendering` sitting in the state stack untouched.

**The fix is a measurement the engine already makes.** `decoration_lines`
rasterises the face's `x` at the size it will be drawn and returns where the
ink starts, because the decoration painter has to place a wavy line through
the lowercase. That number *is* the x-height, and both parsers now ask for
it rather than guessing: the spacing parser against `ctx.font`, the filter
parser against the referencing element's computed style — which is why
`FilterEnvironment` now carries the family, weight and slant beside the
font-size it had. No font-layer edit: the one public measurement answers
both call sites, which matters when another agent's claim is in the font
layer's files this week. The honest cost is integer granularity — the
x-height is measured off a rasterised glyph, in whole pixels — and it is a
**host's-face** number, which the first cut of the suites learned the hard
way: they pinned this sandbox's DejaVu values and CI's runner answered
differently. The suites now assert what Phase 417's asserts: differences,
exactnesses that hold on every host (the half-em reading is 24.0000 at 48px
because `em` is exact; the x-height is a whole number because ink is counted
in rows), and equality to an x-height the suite measures itself through the
other parser — never a constant one font happens to answer.

**`textRendering` was wired where the kern flag already lived.** The spec's
precedence is the whole subtlety: `fontKerning` is the explicit control and
wins in both directions; `auto` follows `textRendering`, whose
`optimizeSpeed` unkerns. The AV pair at 40px separates the answers by 2.56px,
and the painter follows because measurer and painter share `layout_text` —
the drawn ink box reaches two pixels farther when kerning is off, which is
the painter-side assert. What the wiring deliberately does not do is gate
ligatures: `shape_text` applies its GSUB ligatures unconditionally, and an
`optimizeSpeed` that only unkerned but also broke combining-mark placement
(a per-character shaping shortcut) would trade one wrong for another. The
ligature flag belongs in the shaper's signature, the row keeps that piece,
and the finding says so instead of pretending the attribute is finished.

**What remains open on row 56** is `fontStretch`/`fontVariantCaps` (stored,
select no face — a face-selection matter), the per-character spacing of a
ligature, and the ligature half of `optimizeSpeed` — all three waiting on
the font layer, none on the canvas one.
