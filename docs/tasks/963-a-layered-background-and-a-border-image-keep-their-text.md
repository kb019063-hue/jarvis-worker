# A multi-layer `background` keeps its relative urls, and a `border-image` shorthand is not read back in full

Left open by Phase 963 (`docs/phases/963-computed-url-is-made-absolute.md`), which
made a computed `url()` absolute and kept a `cursor` with a `url()`. These two
were found on the same probes and are not part of that phase.

**Phase 1522**
([phase](../phases/1522-a-border-image-shorthand-reads-back-in-full.md),
[finding](../findings/1522-the-two-doors-and-the-two-serializers.md))
answers the `border-image` half: the grammar parses on both doors it can
enter (the cascade's `expand_shorthand` and the style attribute's table
path), the declared shorthand reads back Chromium 158.0.8127.0's form —
the slash group open iff any of slice, width, outset or repeat is not its
default, the source alone when all four are (`url(img.png)` reads back
`url("img.png")`) — and the computed value is always the full form, gradients'
colours computed, `none` when everything is default or the value does not
parse; `border-image: inherit` from a parent that carries one still computes
`none` here, where Chromium takes the parent's. The **background** half of
this row is done on main and says so here: with the page at its own address,
the engine's computed `background` of `background: url(x.png),url(y.png) red;
background-color: blue` is Chromium's layered absolute form word for word
(measured 28 December 2026 on `87cac3596` with `--url=http://example.test/dir/index.html`),
which Phase 1000's composition and Phase 963's absolute `url()` compose — the
row's "keeps its stored text" premise is out of date, and the relative-urls
question it asked is answered by the resolution both implementations now
apply.

**Struck in the table.** The row is struck through in `AGENTS.md` on
28 December 2026 (#1562, Stilt), when the file had room under its budget again:
both halves are closed: the `border-image` shorthand reads back in full since
Phase 1522, and the background half agrees with Chromium 158's layered absolute
form on `main` (measured 28 December 2026), as this file's own paragraph says.

