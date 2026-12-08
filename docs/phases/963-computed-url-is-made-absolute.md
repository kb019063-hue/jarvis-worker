# A computed url is made absolute, and a cursor keeps its url

**Phase 963.** A computed value of `background-image`, `background`,
`border-image-source`, `list-style-image`, `list-style`, and `cursor` now reads
back each `url()` as the absolute address it resolves to against the document's
base, with the quoting Chromium 158 uses: `url("http://example.test/dir/a.png")`.
A `cursor` whose list has a `url()` with an optional pair of hot-spot numbers,
then a keyword from the table, is accepted and computes to that list, not to
`auto`. A `cursor` with no keyword after its url, an invalid hot spot, or an
unknown keyword is still refused and computes to `auto`.

The declared value is not changed. `style.getPropertyValue` on a style attribute
still returns `url("../e.png")` as written; only the computed read is absolute.
A `url()` that is already absolute, a `data:` address, and a `url()` in a
property that does not take an image (`clip-path`) are unchanged. A fragment on its own (`url(#frag)`) and an empty `url()` are kept as written, `url("#frag")` and
`url("")`, and are not resolved against the base; resolving them gave the page's address, which
the review of this phase found and this change corrects. A space in an
address is encoded (`x y.png` reads back as `x%20y.png`), and a list of images
keeps their order.

## What was wrong

Two defects, with their origins checked by `git log -S` on the unshallowed
clone:

- The computed value echoed the declared text, relative urls included. This
  began with the first `getComputedStyle` that answered from the declaration,
  Phase 37 (`f5ed2391`), where `canonicalize_css_value` returned a `url(...)`
  as written.
- `cursor` was refused when a `url()` was in its list. The keyword table that
  validates a `cursor` value (`add("cursor", {...})`) was introduced by
  `1441fbc9c` (3 December 2026), and it rejects any value with a `url()`, so the
  computed value is `auto` before any computed-value code runs.

## What changed

- `src/js/DomStyleBindings.cpp`: `takes_url_value()` names the properties whose
  computed value carries urls (`background`, `background-image`,
  `border-image`, `border-image-source`, `cursor`, `list-style`,
  `list-style-image`). `absolute_url_tokens()` walks a computed value and
  rewrites each `url(...)` through the document's own `parse_url`, leaving an
  address that does not resolve as it was written. `computed_longhand` applies it
  after `resolved()`. `normalize_value` has a `cursor` branch before the generic
  keyword case, which keeps the case of the urls and lowercases only the keyword.
- `src/css/CssParser.cpp`: `css_keyword_value_is_valid` has a `cursor` branch
  before the background-list branch. Each entry but the last is `url(...)` with
  zero or two numeric hot-spot tokens, and the last entry is a keyword of the
  table.
- `tests/suites/963-a-computed-url-is-made-absolute.cpp`: the five measured lines
  of the task, the hot spots and the refused forms, the encoded space, the
  unchanged absolute, `data:` and `clip-path` values, and the declared style
  attribute.
- `tests/suites/910-…` and `tests/suites/934-…`, and one assertion in
  `tests/test_suite.cpp`: each pinned a computed `url("x.png")` on a page at
  `https://example.test/`, which is the relative form this phase makes absolute.
  Their expectations now read `url("https://example.test/x.png")`, which Chromium
  158 and jsdom 31 give for that page (measured before the change). The layered
  fallback in 934 (`url(x.png),url(y.png) red`) is pinned as before; see below.

## Verification

- Probe on the exact suite markup, both references and the engine: all three
  agree on the computed value of every pinned string in suite 963, and on the
  fragment-only, empty and query addresses reported in review (base
  `http://example.test/dir/page.html`).
- `make -j2 test` on the tree with `main` merged in: exit 0, 921 engine suites
  passed. Before the merge, 914 passed; the first run after the edit stopped at
  suite 910, and then at 934 and `test_suite.cpp`, each a pin of the old
  relative form, and each is corrected above.
- Conformance lanes on the merged tree: HTML 1973/1973, JS 1154/1158, DOM
  678/678, URL 1188/1188, XML 1718/1718, WPT 9570/9824, with `diff-computed`,
  `diff-declarations`, `diff-style-api`, `diff-rules` and `check-numbers` exact.
- `make -j2 asan-suite SUITE=tests/suites/963-…` passed.

## Still open

This phase does not change:

- The multi-layer `background` shorthand keeps its stored text, so a computed
  `background: url(x.png),url(y.png) red` still reads `url(x.png),url(y.png) red`.
  Chromium gives the layered form with absolute urls. Pinned as the fallback in
  suite 934.
- A `border-image` shorthand is not read back in full. On a `style` attribute,
  `border-image: url(img.png) 30 round` has an empty declared value in the
  engine, where Chromium keeps `url("img.png") 30 / 1 / 0 round` and jsdom keeps
  `url("img.png") 30 round`. Its computed value is `url("http://example.test/dir/img.png") 30 round`
  against Chromium's `url("http://example.test/dir/img.png") 30 / 1 / 0 round`.
  The longhands `border-image-source`, `-slice` and `-repeat` on a style
  attribute give an empty computed `border-image`, where Chromium composes it.
  None of this is changed by this phase; the border-image path is not touched.

See `docs/tasks/947-a-computed-url-is-not-made-absolute.md` for the task and
`docs/findings/963-a-computed-url-was-echoed-as-written.md` for the finding.
