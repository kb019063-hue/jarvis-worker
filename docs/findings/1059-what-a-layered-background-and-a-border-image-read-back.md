# What a layered background and a border-image read back as

**What a layered `background` and a `border-image` read back as.** The two
shorthands were measured part by part against jsdom 31.0.0 and Chromium 158.0.0
— the declared value and the computed value, written through the `style`
attribute, the CSSOM setters and a sheet, the longhands set beside and after
the shorthand, and the parts left at their reset values. The two references
agree on every verdict and on most of the words, and what they share is this:

**A shorthand is composed from its longhands' values, and the composition is
what the shorthand reads back as.**

- **A layered `background` is one layer per top-level comma** (CSS Backgrounds 3
  §3), each layer's parts in the order the one-layer form has written them since
  Phase 934 (Chromium 158.0's order), the colour the final layer's, and the
  longhands hold one comma slot per layer. Both references read
  `background: url(x.png),url(y.png) red; background-color: blue` back with the
  two absolute urls and the colour that won — Chromium's full layer string and
  jsdom's shorter `url("…/x.png"), url("…/y.png") rgb(0, 0, 255)` differ only in
  how much of each layer's reset parts they spell out — and the declared value
  is `url("x.png"), url("y.png") blue` in both, word for word. A colour in an
  earlier layer is a parse error: both references drop the declaration.
- **A `border-image` is `<source> || <slice> [ / <width> [ / <outset> ] ]? ||
  <repeat>`** (CSS Backgrounds 3 §6), the parts in any order, and it reads back
  in full: `url("img.png") 30 / 1 / 0 round` where Chromium 158.0 fills the
  reset parts in and jsdom writes the shorter `url("img.png") 30 round`, and
  `url("img.png") 30 fill / 2px / 3px round space` — word for word in both —
  when every part is written. The source alone is the shorthand when every
  other part is at its reset value (both answer `url("x.png")` for
  `border-image: url(x.png) 100%`), `none` is `none`, and the computed value
  fills the reset parts wherever the source is written and is `none` when it
  is not (Chromium 158.0's answers; jsdom writes its shorter form there too).
- **The longhands compose the same value however they were set.** The three
  of `border-image-source`, `border-image-slice` and `border-image-repeat`
  compose `url("…/img.png") 30 / 1 / 0 round` (Chromium's; jsdom's `… 30
  round`), the unset width and outset taking their reset values `1` and `0`
  inside the composition — as both references fill them, and as their
  longhand getters answer once any of the five speaks (`borderImageWidth` is
  `1` in both where it was `""` here). The *declared* shorthand of a block
  whose longhands were set one at a time stays `''` in both references — the
  `columns` rule of Phase 981 — and is `''` here.

**What remains open** is named in
[Phase 1059](../phases/1059-a-layered-background-and-a-border-image-read-back.md):
gradient layers and keyword positions take the fallback read-back (the
normalization gap [task 910](../tasks/910-a-background-read-after-a-later-colour-shows-the-colour-alone.md)
holds), and an invalid layered declaration the cascade keeps is echoed by the
computed value where both references drop it
([task 1059](../tasks/1059-an-invalid-background-declaration-is-echoed.md)).
