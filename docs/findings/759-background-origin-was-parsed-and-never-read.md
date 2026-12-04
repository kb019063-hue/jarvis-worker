# Finding 759 — background-origin was parsed, reflected to script, and never read

**Severity:** correctness, in a common pattern. A background image was positioned
and sized against the padding box whatever `background-origin` said. A
`content-box` origin, the usual choice for an icon inside padded content, put the
image at the padding corner (4,4) instead of the content corner (8,8) on a box with
4px of border and 4px of padding, and a `border-box` origin put it inside the
border instead of at the outer corner.

**Found by:** the vendored reftest run (`make reftests`), in the family of
`background-origin` pairs that row 2 of the table had recorded.

## Why it survived

- **The value was valid.** `background-origin: content-box` passed the keyword
  check and the DOM reflected it. Nothing reported an error; the declaration went
  nowhere, because `ComputedStyle` had no field for it and the image painter used
  the padding box unconditionally.
- **The default was right.** The padding box is the initial value, so a page that
  declares nothing was correct. Only a box whose origin is not the padding box
  shows the difference, which is why the pages that use it are the ones that
  fail.
- **The pairs hid the cause.** Most of the `background-origin` pairs also put
  their container at the wrong position (the static-position defect), so the
  origin fix alone changes one of nine pairs. The pairs measured the two defects
  together, and a single pair cannot show which one a given difference is.

## Lesson

A property that the parser and the DOM both accept is not implemented until a
paint changes. And when a family of reftests fails for several causes at once,
find the cause in each pair before treating the family as one defect: here the
origin was right in every pair, and the failures were a layout defect.
