# Finding 849 — the text covered its own window

Phase 849 (`background-clip: text`) turned on two things worth keeping.

## 1. The background shows through the glyphs only when the text does not paint over them

The first suite rendered `background-clip: text` with default black text and
found zero red pixels — with the mask compositing perfectly (the debug run:
1026 covered pixels, 9000 group pixels, all composited). The answer is the
paint order itself: the glyphs are the background's window, and the text
paints **on top of** the background afterwards, opaque black covering every
core pixel and most of the antialiased edge. That is Chromium's answer too —
the feature exists for `color:transparent`, and without it the correct
rendering is indistinguishable from no clipping at all. The suite says the
recipe out loud in a comment, and pins the rect clip beside it without the
transparent colour so the two differ.

The corollary the suite hit twice: an edge pixel is not white and not ink —
it is the background at the mask's coverage over the page, and then the text
at its own coverage on top of that. Structural pins must classify three
kinds of pixel (ink, whiteish page, edge), not two.

## 2. The mask has to be collected by the walk that paints, not rebuilt from the tree

The mask is "the text of the element and its in-flow descendants" — but the
paint walk already encodes which boxes' text paints where: a box that
establishes an inline formatting context paints its children into its line
fragments and its subtree is **not walked again**
(`paint_block_backgrounds`), so recursing into the tree under an IFC box
would double-collect its inline text (or miss it, since a TextNode inside an
IFC never paints its own `lines`). The collector mirrors the walk —
fragments for an IFC box, standalone lines for a text node, Block and
AtomicBlock children recursed, floats and out-of-flow boxes left to their
own Appendix E steps — so a run in the mask is a run the text paints, by
construction rather than by luck.

Suite traps the phase paid for, so the next agent does not: a 2x2
`no-repeat` tile sits at the box's corner and never reaches the glyph ink
(let the layer repeat); one long word does not wrap (`MM MM MM MM`, not
`MMMMMM`); and the subset reference cannot be the same page without the
clip, because that page's own text covers its glyphs — use the box with no
text at all.
