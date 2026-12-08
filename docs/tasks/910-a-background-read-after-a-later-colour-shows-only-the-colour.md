# The `background` read after a later `background-color` shows only the colour

The `background` shorthand is read back as its colour alone when a `background-color`
written after it says a different colour. Measured in a stylesheet:

```css
#s1 { background: url(x.png) red; background-color: blue; }
```

`getComputedStyle(s1).background` reads `rgb(0, 0, 255)`. The shorthand's value also
has the image, `url(x.png)`, and the image is missing from the answer. The longhands
are right: `background-image` is `url("x.png")`, and `background-color` is
`rgb(0, 0, 255)`. Only the shorthand's own text is wrong.

This was kept as it was by Phase 910 (`docs/phases/910-a-shorthand-read-back-answers-for-its-longhands.md`,
finding 910). Before that phase the same answer came from a write that put the colour
into the shorthand's text, so the image was lost in the write. Phase 910 stopped that
write and kept the text, and the read now compares the text's colour with the later
`background-color` and answers the colour alone, as it did before.

The task is to answer the whole shorthand: the image, position, size, repeat,
attachment, origin, clip, and the colour the last declaration gave, in the order and
form the two references write them. Until then the read is the colour alone.

## Files

- `src/js/DomStyleBindings.cpp`: `background_color_overrides`, and the `background`
  branch of the computed read (`computed_longhand`, the `ShorthandKind::Background`
  case).
- `tests/suites/910-a-shorthand-read-back-answers-for-its-longhands.cpp`: case `#r5`
  pins the colour-alone answer, so the fix must change that case on purpose.

## Described in

- `docs/phases/910-a-shorthand-read-back-answers-for-its-longhands.md`, section 4.
- `docs/tasks/806-three-shorthands-expand-to-nothing.md`: the longhands of the same three
  shorthands, which are answered now.
