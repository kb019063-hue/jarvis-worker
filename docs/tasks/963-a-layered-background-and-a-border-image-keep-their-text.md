# A multi-layer `background` keeps its relative urls, and a `border-image` shorthand is not read back in full

Left open by Phase 963 (`docs/phases/963-computed-url-is-made-absolute.md`), which
made a computed `url()` absolute and kept a `cursor` with a `url()`. These two
were found on the same probes and are not part of that phase.

**1. A multi-layer `background` shorthand keeps its stored text.** After
`background: url(x.png),url(y.png) red; background-color: blue` the computed
`background` is `url(x.png),url(y.png) red`, relative urls included, which is
the fallback suite 934 pins. Chromium 158 gives the layered form with absolute
addresses: `url("http://example.test/dir/x.png") repeat scroll 0% 0% / auto padding-box border-box, rgb(0, 0, 255) url("http://example.test/dir/y.png") repeat scroll 0% 0% / auto padding-box border-box`.
(jsdom 31 gives `url("http://example.test/dir/x.png"), url("http://example.test/dir/y.png") rgb(0, 0, 255)`.)
The per-layer longhands (`background-image`, `background-color`) are already
absolute after Phase 963, so the shorthand can be composed from them.

**2. A `border-image` shorthand is not read back in full.** On a `style`
attribute, `border-image: url(img.png) 30 round` has an empty declared value in
the engine (`style.getPropertyValue('border-image')` is `""`), where Chromium 158
reads `url("img.png") 30 / 1 / 0 round` and jsdom 31 reads `url("img.png") 30 round`.
The computed `border-image` is `url("http://example.test/dir/img.png") 30 round`
here; Chromium gives `url("http://example.test/dir/img.png") 30 / 1 / 0 round`.
The shorthand `border-image: url(img.png) 30` also reads back empty declared
(Chromium: `url("img.png") 30 / 1 / 0 stretch`). The longhands
`border-image-source`, `border-image-slice` and `border-image-repeat` on a style
attribute compute an empty `border-image` here, where Chromium composes it
(`url("http://example.test/dir/img.png") 30 / 1 / 0 round`).

Measure these on the base before changing anything (`tools/computed/` probes, with
the page at `http://example.test/dir/index.html`).

**Done in Phase 1059 and closed by the review of [Phase 1059](../phases/1059-a-layered-background-and-a-border-image-read-back.md)
([finding](../findings/1059-what-a-layered-background-and-a-border-image-read-back.md)).**
The two read backs are composed from their longhands. A layered `background`
reads back with the absolute urls and the colour that won (Chromium 158.0's
layer string; jsdom 31.0.0 writes the shorter two-url form), its declared
value `url("x.png"), url("y.png") blue` as both references give it, and its
per-layer longhands compute to the two absolute urls. A `border-image` reads
back in full — `url("img.png") 30 / 1 / 0 round` where Chromium fills the
reset parts in and jsdom writes `url("img.png") 30 round`, and
`url("img.png") 30 fill / 2px / 3px round space` word for word when every part
is written — from the shorthand and from the longhands set one at a time
alike, `none` at the reset parts, and the source alone when every other part
is reset. The five `border-image` reset values joined the engine's initial
table, which answers the longhands' `1` and `0` where the composition quotes
them.

**Still open:** nothing of this row. The layered form of a gradient layer
takes the fallback read-back, the normalization gap
[task 910](910-a-background-read-after-a-later-colour-shows-the-colour-alone.md)
holds for the one-layer form; and an invalid layered declaration the cascade
keeps is echoed by the computed value where both references drop it, which is
[task 1059](1059-an-invalid-background-declaration-is-echoed.md).
