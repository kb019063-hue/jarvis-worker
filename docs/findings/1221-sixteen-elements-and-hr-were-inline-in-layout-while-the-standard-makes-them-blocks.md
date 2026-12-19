# Finding 1221 — sixteen elements and `hr` were inline in layout while the standard makes them blocks

The layout user-agent sheet's block rule
(`default_user_agent_stylesheet`, `src/css/StyleResolver.cpp`) did not name
`form`, `aside`, `figure`, `figcaption`, `fieldset`, `legend`, `dl`, `dt`, `dd`,
`address`, `center`, `hgroup`, `menu`, `dir`, `search`, `listing` — nor `hr`. The
standard's sheet that `getComputedStyle` reads (`kElementDefaults`,
`src/js/DomStyleBindings.cpp`) says `block` of all of them. So a document drew
`<form>a</form><form>b</form><aside>c</aside>` as one line, `abc`, and
`<dl><dt>term</dt><dd>definition</dd></dl>` as `termdefinition`, while a script
was told every one of those elements is a block; an `hr` had no box at all, its
rect all zero.

Phase 1221 adds the sixteen elements and `hr` to the layout sheet's block rule.
Two of the same element after each other now stand one line apart, the way the
row's own recipe says a block does, and every expectation is Chromium 158's.
No margin, padding, marker or border came with them — the remaining deltas to
Chromium are exactly the row's steps 2 through 5.

Still open beside it, in row 873: the margins, the padding and the type sizes of
the standard (step 2), the list markers (step 3), the lines and colours of `u`,
`ins`, `s`, `del`, `mark`, `a[href]` and `code` (step 4), and `hr`'s border
(step 5).
