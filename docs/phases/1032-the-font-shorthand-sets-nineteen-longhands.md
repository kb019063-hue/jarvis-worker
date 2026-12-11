# Phase 1032: the `font` shorthand sets all nineteen of its longhands

Phase 814's declaration-API and declaration-list lanes measured what jsdom
31.0.0 and Chromium 158.0.0 set from `font`: nineteen longhands, where this
engine set six. Seven graded `length` disagreements said so, and the value
one read back could not be the shorthand's own, because seven of the
nineteen (`font-variant-ligatures` and its six siblings) had no vocabulary
here at all. This phase closes the debt and the file (finding 1032).

The shorthand's table now lists the nineteen, `font-variant` becomes a
shorthand of its own over the seven, and the implicit longhands of §6.2 take
their reset values (kerning `auto`, size-adjust `none`, and the rest). A
system font keeps its keyword as the shorthand's own value with the sixteen
still-spelled longhands answering `""` — jsdom's split of the same nineteen,
where Chromium answers `""` for the other six too. A covered longhand
changed under the shorthand no longer pretends: the block is written
expanded, with the seven of `font-variant` collapsed into one `font-variant`
line whenever they can be written in it (`normal` or `small-caps` for the
variant slot of §6.2's grammar). A block with one of the seven alone reads
the `font-variant` shorthand back as `""`, which is what both references
answer.

What the phase measured against the two references directly, since neither
lane grades values (probe rounds at `/tmp/fp/probe.py` … `probe5.py`):
nineteen declarations with the seven variant longhands where `font-variant`
stood; `font-variant` writing seven, reading one value, and reading `""`
with any of the seven missing; `oblique 10deg` and a bare `oblique`; nine
stretch keywords and three weights normalised; five system fonts taken and
`status` refused; percentage sizes and a `/` line height; the shorthand's own
read as one value in grammar order. The two splits, excluded from grading:
the stretch longhand's name (`font-stretch` here, jsdom calls it
`font-width`) and a quoted family's case (Chromium quotes it back, jsdom
drops the quotes).

The lanes moved with the file: `make diff-style-api` went from 7
disagreements to 0 (its ledger rewritten empty), and `make
diff-declarations` from 7 to 0 the same way. The conformance floors hold
(html5lib 1,973/1,973, js 1,154/1,158, dom 678/678, url 1,188/1,188, xml
1,718/1,718, wpt 9,570/9,824), all 946 suites pass, and
`tests/suites/1032-the-font-shorthand-sets-nineteen-longhands.cpp` pins the
measured strings.

See `docs/findings/1032-the-font-shorthand-sets-nineteen-longhands.md`.
