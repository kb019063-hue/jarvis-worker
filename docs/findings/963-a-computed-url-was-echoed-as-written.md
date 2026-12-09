# A computed url was echoed as written, and a cursor with a url computed to auto

**Finding 963.** Two defects, found together from one measured page with
`<base href="http://example.test/dir/">`. A computed `background-image`,
`list-style-image`, `border-image-source`, or a `background` or `list-style`
shorthand carried the declared `url(a.png)` relative, where Chromium 158 and
jsdom 31 give `url("http://example.test/dir/a.png")`. And a `cursor` with a
`url()` computed to `auto`, though its declared value was valid in both
references.

The first is old: `canonicalize_css_value` returned a `url(...)` as it was
written, and this was in the first `getComputedStyle` that answered from the
declaration, Phase 37 (`f5ed2391`). The second is newer: the keyword table that
validates a `cursor` value was introduced by `1441fbc9c` (3 December 2026), and
it rejects any value that has a `url()`, so the computed value is `auto` before
any computed-value code runs. Fixing only the computed side would not have
changed the second line; the parser had to accept the list too.

A regression of this fix was found in review and is recorded here. The first
version (`cbb9b2ea`) made every `url(...)` absolute, including a fragment-only
`url(#frag)` and an empty `url()`. Those were resolved against the base, so
Chromium 158 and jsdom 31 answers `url("#frag")` and `url("")` were lost (15
answers). The guard in `aba61931` keeps both as written. The origin is the
`cbb9b2ea` change, not the older echo in Phase 37.

Two further gaps the probes showed are not fixed here, and are recorded in the
phase: a multi-layer `background` shorthand keeps its stored relative text, and
a `border-image` shorthand is not read back in full on a style attribute.

Phase: `docs/phases/963-computed-url-is-made-absolute.md`.
Task: `docs/tasks/947-a-computed-url-is-not-made-absolute.md`.
