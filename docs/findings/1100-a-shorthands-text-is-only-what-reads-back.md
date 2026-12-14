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

## What the return of 13 December added

The first version took `mask` apart only in the style object, and the trial
that came back (11,617 readings, 96 lost) showed the rest of the shape:

* **the cascade is a door too.** A `style` attribute or a rule went on being
  normalized as a plain property, so `mask: 0` was kept as the text `0` under
  the shorthand's own name: the computed `mask` answered `0`, and a later
  `mask: none` could not clear it. `mask` is now taken apart by the cascade as
  well, and its longhands stand for the shorthand there (stored implicit, as
  `background`'s are), so a later longhand replaces them and the shorthand's
  own text is what the sheet keeps.
* **half a shorthand is worse than none.** A layer the expander could not
  finish — `mask: repeat-x round` — wrote `mask-image` and not `mask-repeat`,
  and a computed `mask-repeat` of `""` is a longhand that is not the initial
  value and not the parent's either: the browser answers `repeat`. A value is
  now refused whole.
* **a list has as many layers as its longest longhand.** `mask-image: none`
  beside `mask-repeat: repeat, repeat` is two layers and reads `none, none`,
  not one.
* **the computed shorthand is put together from its longhands.** It is not the
  text that was written and not empty when the two longhands are equal to their
  initial values: it is `none`.

The text of the attribute stays the strict one, because the attribute is read
again; a read of the shorthand may be looser where two lists are the same
layers. That is the whole of the rule, and it is what `for_text` is.

## What the return of 14 December added

The landing session's own page (`mk`) returned 18 lines lost, and all 18 were
one thing: **a text that was not written**. Two longhands set one at a time --
`d.style.maskImage = ...; d.style.maskRepeat = ...` -- were written as a
`mask`, because the writer asked only whether both longhands were there, and in
this engine they always are: `mask` has two of its eight here, so anything that
writes both has written all of it. The browser writes two declarations, and
reads `mask` as `""`; length 2, not 9.

The answer is a mark, not a value: `Block::set` leaves an implicit entry under
`mask`'s own name when it takes a `mask` apart -- the shape `columns` has had
since Phase 981 -- and a shorthand assembled from longhands is written only
when the mark says the shorthand was written. The mark is also not the text: a
longhand written afterwards does not erase it (a `mask: none, none` whose
`mask-image` is then set still reads `mask` as `none, none`, as Chromium 158
does), and a longhand taken away leaves nothing to assemble.

The same page showed that a read pads where the writer may not: a list shorter
than the layer count is padded with its initial value (`mask-repeat: round`
beside two images reads `round, none`), while the attribute text must come back
into exactly the longhands it stands for. Where those two disagree, the text is
the longhands -- Chromium's text keeps the padding and drops the longhand its
cascade still holds, which an attribute that *is* the declaration set cannot
afford.

## The number

Measured with `tools/watch/try.sh` against Chromium 158, one page at a time,
main at `5da8354` and this branch as `TRY_LOT=build/litebird`:

```
1005-mask-shorthand: 32 lines; main 32, with it 0; mended 32, LOST 0
1005-mask-cascade:   68 lines; main  1, with it 0; mended  1, LOST 0
1005-mask-repeat:   497 lines; main  3, with it 3; mended  0, LOST 0
1100-mask-override: 11617 lines; main 4946, with it 1087; mended 3859, LOST 0
1100-mask-override: 1057 cases; as the browser has them: main 1, with it 454; LOST 0 case(s)
mk: 2009 lines; main 1884, with it 1118; mended 766, LOST 0
mk: 96 cases; as the browser has them: main 1, with it 1; LOST 0 case(s)
```

The 33 questions the two first pages asked about a shorthand's longhands, its
computed values and its read-back are all answered as the browser answers them,
and nothing that main answered is lost. The 11,617-line page is the trial that
came back: 96 lines of it were lost before the return, none now. The landing
session's `mk` page came back with 18 lost and is returned with none.

## What it leaves

Nothing of the rule. What is open is the longhands `mask` still has no
properties for — position, size, origin, clip, composite, mode and
`mask-border-*` — recorded as [task 1100](../tasks/1100-the-rest-of-masks-longhands.md).
