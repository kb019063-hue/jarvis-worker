# A shadow's value keeps its written text where both references write a canonical shadow

**A shadow's value keeps its written text where both references write a canonical shadow** since
Phase 962 ([phase](docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md),
[finding](docs/findings/962-what-a-vendor-prefix-names.md)): measuring the vendor-prefix alias
table for `docs/tasks/814-a-vendor-prefix-gets-past-the-guard.md` took the values of
`box-shadow` as well, and the two references agree on what a valid shadow reads back as and
this engine does not write it.

`setProperty('box-shadow', '0 0 2px red')` reads back `0 0 2px red` here. Both jsdom 31.0.0 and
Chromium 158.0 write `red 0px 0px 2px`: the colour first, every length in px (`0` is `0px`, a
`calc()` keeps its text), and `inset` last — `0 0 2px 3px red` is `red 0px 0px 2px 3px` and
`inset 0 0 2px red` is `red 0px 0px 2px inset` in both. The same shadow through any spelling or
write path (the `style` attribute, `cssText`, a camel accessor) echoes its source here. The
computed value and `length` are excluded from grading too: the two references disagree on them
(jsdom five entries for one shadow's longhands, Chromium one), so only the declared value's text
is a question they both answer.

Phase 962 added the grammar check — `box-shadow: 7px` is refused now, and the valid shapes are
taken — and left the text as it was written, which is this row.

**Done in Phase 974 and closed by the review of
[Phase 974](../phases/974-a-shadow-is-written-back-as-a-canonical-shadow.md)
([finding](../findings/974-what-a-canonical-shadow-writes.md)).** Seventy shapes were
measured in both references — eighteen of them at every write path — and the two agree on
every graded field: a
valid shadow is written back per comma layer with the colour first in the form a colour is
written back as, the lengths in their own canonical text, `inset` last — `0 0 2px red` is
`red 0px 0px 2px`, `inset 0 0 2px red` is `red 0px 0px 2px inset`, and a layer with no colour
keeps none. The measurement also found the functional colours of a shadow were refused
whole (`rgb(255,0,0)`, `rgba(...)`, `hsl(...)` and 8-digit hex broke the layer parse or the
colour check) where both references take them; they are taken and written back as colours
now. What the two disagree on — a zero third length, `currentcolor`, and the computed
value's longhands — is named in the suite and is not graded.

**Still open:** nothing of this row.

## Files

`src/js/DomStyleBindings.cpp` (`normalize_box_shadow`, the box-shadow read-back)

## Described in

CSS Backgrounds 3 §7.2 (`<shadow>`), `docs/phases/962-a-vendor-prefixed-property-is-routed-and-checked.md`

## Note

Measure `setProperty('box-shadow', '0 0 2px red')` and the four shapes `red 0 0 2px`,
`0 0 2px 3px red`, `inset 0 0 2px red`, `0 0 2px red inset` against jsdom 31.0.0 and Chromium
158.0: both write `red 0px 0px 2px` and the shapes' canonical forms for every one. Suite
`tests/suites/962-a-vendor-prefixed-property-is-routed-and-checked.cpp` excludes the shadow
text fields and names this row.
