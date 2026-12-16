# A layered `background` and a `border-image` read back from their longhands, since Phase 1147

**A multi-layer `background` composes its text from the per-layer longhands,
and a `border-image` shorthand reads back, since Phase 1147**
([`docs/phases/1147-a-layered-background-and-a-border-image-read-back.md`](../phases/1147-a-layered-background-and-a-border-image-read-back.md),
finding [`1147-a-shorthand-reads-what-its-layers-wrote.md`](../findings/1147-a-shorthand-reads-what-its-layers-wrote.md)):
Phase 963 (`docs/phases/963-computed-url-is-made-absolute.md`) made a computed
`url()` absolute and left two reads open. A multi-layer `background` shorthand
kept its stored text (`url(x.png),url(y.png) red`, relative urls and all) where
Chromium 158 composes the layered form from the per-layer longhands; a
`border-image` shorthand answered no shorthand at all, declared or computed,
where Chromium 158 reads the grammar's slash form
(`url("img.png") 30 / 1 / 0 round`) and fills the width and outset initials.

**The inline expansion of `background` takes comma lists now.** The one-layer
reader is lifted so a comma piece runs it per layer — one component entry per
layer, the component an omitted piece keeps being its initial value, only the
final layer allowed a colour. The declared `background` composes the layers'
non-initial components (Chromium 158 and jsdom 31 agree on its shape; the
colour is written when it is not `transparent`), and the computed `background`
composes Chromium 158's layered full form, the colour prefixed to the last
layer only, always — `rgb(255, 0, 0) none repeat scroll 0% 0% / auto
padding-box border-box` for a colour-only `background: red`, the same full
form however the colour was written. The suite-934 stored-text fallback stays
for what cannot be composed (a single-layer gradient).

**`border-image` is a shorthand of its own.** The parser takes
`<source> ‖ <slice> [/ <width> [/ <outset>]]? ‖ <repeat>` (the slash group
after the slice, `round space` one two-word value, `30/10` a slash taken out
of a token); the declared read composes through the slash group, the computed
read composes the five computed longhands with `1` and `0` for the omitted
width and outset and answers `none` when all five are at their initials, and
the longhands read their initials where nothing wrote them — all as Chromium
158 answers, jsdom 31's shorter forms losing the tail.

**Verified:** `python3 tools/computed/1147-layered-background-border-image-probe.py
--references` (15 cases, each read to all three engines) — every engine read
matches Chromium 158's answer, including the four places jsdom 31 differs and
the Phase 934 choice stands; `make test` passes 1,032 engine suites, this
phase's `tests/suites/1147-layered-background-and-border-image-read-back.cpp`
pinning the probe's answers and suite 934's three stale lines re-pinned.

**Still open:** a single-layer gradient keeps the Phase 934 fallback; the
computed `background-image` longhand keeps a gradient's written colours
outside the composed shorthand; gradient stops with positions stay as written
in the composed shorthand; the `mask-border-*` prefixed set is not this
shorthand's.

## Files

`src/js/DomStyleBindings.cpp` (`background_layer_from_parts`,
`normalize_gradient_colors`, `border_image_longhands`, `ShorthandKind::BorderImage`,
`expand_inline_shorthand`, `serialize_inline`, `put_together`, `Block::expand`,
`initial_value`, `computed_longhand`), `tests/suites/1147-layered-background-and-border-image-read-back.cpp`,
`tests/suites/934-computed-background-color-override.cpp`, `tools/computed/1147-layered-background-border-image-probe.py`

## Described in

`docs/phases/1147-a-layered-background-and-a-border-image-read-back.md`, CSS Backgrounds 3 §5.5 and §6.7

## Note

The probe measures each read of each case against both references; run it
before and after any change to these reads. The declared colour rule is
narrower than it first looks: a shorthand without a colour reads none,
however many layers have components — the live reference answers are the
table of record, not an earlier reading of them.
