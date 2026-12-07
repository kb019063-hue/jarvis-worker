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
  answering the header's when it has one, else the meta's (HTML §6.5: the
  header outranks the meta where both are present).
- The HTML tree builder (src/html/HtmlTreeBuilderModes.cpp) reads every
  `<meta name="referrer">` it inserts, in document order, and stores its
  parsed list on the document — a later meta replaces an earlier one's
  answer.
- `BrowserShell` (src/shell/BrowserShell.cpp) reads the navigation
  response's `Referrer-Policy` header onto the page's document after the
  document is built, at all four navigation sites (navigate, back, forward,
  reload), which is where the header policy outranks the meta.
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
names), the meta read as the parse inserts it (a later meta winning, an
unknown content leaving the default), the header over the meta, and the wire
over a loopback server: a `no-referrer` document sends no `Referer`, an
`origin` document sends its origin alone, the request's own
`referrerPolicy` beats the document's in both directions, the meta alone
reaches the wire, a page with neither keeps the full stripped URL, an XHR
under a `no-referrer` document sends nothing, and a real `BrowserShell`
navigation carries the header onto the document (the header's `origin, bogus`
answering `origin`) with the meta standing where the response has none.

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
