# Finding 1100 — a shorthand's text is only the text that reads back

Status: **closed**. Phase 1100
(`docs/phases/1100-the-mask-shorthand-sets-its-longhands.md`).

## What it was

When `mask` became an inline shorthand covering `mask-image` and `mask-repeat`,
the first serializer wrote the shortest layer text from the two values, the way
`background` writes its own. Declared

```
mask-image: none; mask-repeat: inherit
```

came out as `mask: inherit, none`, and that text is not the two longhands it
came from: the engine's own `mask` expander reads a layer of `inherit` as a
CSS-wide value for the *whole* shorthand, so reading it back made
`mask-repeat` `inherit` and `mask-image` `inherit`, and a child of a parent
with `mask-repeat: space, round, no-repeat` answered `repeat` where Chromium
answers `space`.

The word is not the point; the point is that the text was written without
asking the expander that would have to read it. Any text the writer cannot take
apart again loses the longhand that was right, and the writer cannot know which
texts those are unless it asks.

## What it does instead

An inline shorthand's text is written only when the engine's own expander gives
the same longhands back, in order; otherwise `serialize_inline` returns no
shorthand and the longhands are written one by one. For `mask-image: none;
mask-repeat: inherit` that is `mask-image: none; mask-repeat: inherit;`, which
is exactly what Chromium 158 writes for the same properties, and
`getComputedStyle` then answers `none`/`space` from the parent, as it does
there. `mask: inherit, none` never leaves the engine.

The rule costs nothing where the text is round-trip clean — `mask: none`,
`mask: none space`, `mask: url("a.png") no-repeat` and `mask: url("a.png"),
url("b.png")` are all still written as one declaration — because the check is
the expander that wrote the text, asked before the text is returned.

The same shape was met once before, in Phase 1005: a `mask-image` declared
`initial` was translated to `none` at computed time, and writing `initial` for
it in the text made the read-back differ from the block. That translation is
gone; `mask-image`'s initial value is `none` and the declared text says `none`,
which the expander reads as the image it is.

## The number

Measured with `tools/watch/try.sh` against Chromium 158, one page at a time,
main at `5da8354` and this branch as `TRY_LOT=build/litebird`:

```
1005-mask-shorthand: 32 lines; main 32, with it 0; mended 32, LOST 0
1005-mask-cascade:   68 lines; main  1, with it 0; mended  1, LOST 0
1005-mask-repeat:   497 lines; main  3, with it 3; mended  0, LOST 0
```

The 33 questions the two first pages asked about a shorthand's longhands, its
computed values and its read-back are all answered as the browser answers them,
and nothing that main answered is lost.

## What it leaves

Nothing of the rule. What is open is the longhands `mask` still has no
properties for — position, size, origin, clip, composite, mode and
`mask-border-*` — recorded as [task 1100](../tasks/1100-the-rest-of-masks-longhands.md).
