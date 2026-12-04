# Finding 741 — background-clip was parsed, reflected to script, and never read

**Severity:** correctness, in a common pattern. A background is painted in the
padding box whatever `background-clip` says, so the initial value (border box)
is not honoured: a transparent or dotted border shows what lies beneath it. A
green box with a 10px dotted transparent border, over a red box, shows a red
ring. The reference page `background-clip-002` fails for it, and so do ten pairs
that disagree for the same reason.

**Found by:** the vendored reftest run (`make reftests`, Phase 714), in the
family of `background-clip` pairs, which row 2 of the table had recorded as
one pixel short. The pixel count was one column of the page's dotted border,
but the ring is the border's full width: 10px.

## Why it survived

- **The value was valid.** `background-clip: content-box` passed the keyword
  check and the DOM reflected it through `getComputedStyle`. Nothing reported an
  error. The value went nowhere: `ComputedStyle` had no field for it and the paint
  path never asked.
- **The padding box was a fine answer for most pages.** With no padding and no
  border, the padding box is the border box. Most tests use a plain border or none,
  and those agree whichever box is painted.
- **The keyword check was whole-value.** `background-clip: border-box, content-box`
  is a legal list, and the check rejected it as one unknown keyword. So a list
  never reached the cascade, which hid the bottom-most layer rule as well.

## Lesson

A property that the parser and the DOM both accept is not implemented until a
paint changes. And a list property must be checked entry by entry: a whole-value
check drops every multi-layer declaration silently, so the fix can look right on
single-layer pages and still regress a multi-layer one.
