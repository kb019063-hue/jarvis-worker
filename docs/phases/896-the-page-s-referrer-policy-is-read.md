# Phase 896 — the page's own referrer policy is read

**Finding:** [`docs/findings/896-the-page-s-policy-was-never-read.md`](../findings/896-the-page-s-policy-was-never-read.md)

Since Phase 878 a `fetch()` and an `XMLHttpRequest` send a `Referer` worked
out by the Referrer Policy's table — but always under the default policy,
because nothing read the page's own. The landing session measured it: a page
that sends `Referrer-Policy: no-referrer` had its URL sent on its requests
where the page asked that it not be. The row named the two pieces that stop
the leak and said they should land first; this phase lands exactly those.

## What changed

- `Document` (include/litebird/dom/Document.hpp, src/dom/Document.cpp) holds
  the page's policy twice, each already parsed:
  `Document::parse_referrer_policy` is the Referrer Policy §6.6 parse —
  split on commas, trim the ASCII whitespace, keep the **last** piece that
  names one of the seven policies, an unknown name ignored, no known name
  answering "" — with the meta's directives from the parse on one side and
  the response header's on the other, and `effective_referrer_policy()`
  answering the meta's when the parse gave one, else the header's. The meta
  wins where both are present, in whatever order the page wrote them: the
  policy container is the response header's first and the meta updates it
  as the parse goes, which is what Chromium 158 answers — the landing watch
  measured both orders on 7 December 2026, and the row's "the header takes
  precedence" was wrong there. `legacy` adds HTML §4.2.5's meta-only
  keywords, which Chromium maps: `never` is `no-referrer`, `default` is
  `no-referrer-when-downgrade`, `always` is `unsafe-url`; the header does
  not take them.
- The HTML tree builder (src/html/HtmlTreeBuilderModes.cpp) reads every
  `<meta name="referrer">` it inserts, in document order, and stores its
  parsed list on the document — a later meta replaces an earlier one's
  answer, and a meta whose list names no policy leaves the policy an
  earlier meta set (an invalid meta is not an update of the policy
  container).
- The response header is read onto the page's document everywhere a
  document is built from a navigation response: `BrowserShell`
  (src/shell/BrowserShell.cpp) does it at its four navigation sites
  (navigate, back, forward, reload), and the command-line one-run mode
  (src/main.cpp) at the document it builds from
  `ResourceLoader::load_navigation` — that is the `--run-script` path the
  row's leak was measured through, which the first push missed and the
  landing watch caught (its two-origin, 24-page, 168-request matrix: 38
  differing from Chromium after the first push, 12 of them mended where the
  header now reaches the page, none lost).
- `ResourceRequestContext` carries the document's effective policy beside
  the request's own (`document_referrer_policy`), and `fetch()`'s request
  build (src/net/Fetch.cpp) uses the request's own `referrerPolicy` when it
  has one and the document's when it has none. `fetch()`'s context (the
  `JsInterpreter` lambda) and `XMLHttpRequest`'s load fill it in from the
  document — an XHR has no `referrerPolicy` of its own, so its request's
  policy is the policy container's.

A page with neither a header nor a meta keeps Phase 878's answers: the empty
policy is the default, `strict-origin-when-cross-origin`.

## The suite

`tests/suites/896-the-page-s-referrer-policy-is-read.cpp` pins the parse (a
table over all seven policies, case and whitespace, comma lists, unknown
names, the legacy keywords and where they do not apply), the meta read as
the parse inserts it (a later meta winning, an invalid one leaving an
earlier meta's answer), the meta over the header in both orders, and the
wire over a loopback server: a `no-referrer` document sends no `Referer`, an
`origin` document sends its origin alone, the request's own
`referrerPolicy` beats the document's in both directions, the meta alone
reaches the wire, a page with neither keeps the full stripped URL, an XHR
under a `no-referrer` document sends nothing, and a real `BrowserShell`
navigation carries the header onto the document (its `origin, bogus`
answering `origin` on the header policy) with the page's meta outranking it
where both are present.

## Checks

```
make test    871 suites (868 on main, this suite the new one), cross-origin 114/114
make conformance           1973/1973;  js 1154/1158;  dom 678/678;  url 1188/1188;  xml 1718/1718
make diff-trees SEED=20261110    1500/1500;  diff-xml exit 0
make render-conformance    Canvas toDataURL: 45016/45016 checks agree
make wpt                   9570/9824, the 254 recorded fails unchanged
```

## Still open

The element attribute `referrerpolicy` on `<a>`, `<area>`, `<link>`,
`<img>`, `<iframe>`, `<script>` and the `noreferrer` keyword; a page's own
`document.referrer`; `Referer` on subresource loads (scripts, stylesheets,
images, modules), which send none. No browser-equivalence claim is made
beyond the specification's structure.
