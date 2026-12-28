# Phase 919 — subresources and navigations send a referer under the page's policy

**Finding:** [`docs/findings/919-subresources-and-navigations-sent-no-referer.md`](../findings/919-subresources-and-navigations-sent-no-referer.md)

Since Phase 896 the page's own policy container is read and its `fetch()` and
`XMLHttpRequest` work their `Referer` out from it — but nothing else the page
does did. An `<img>`, a stylesheet `<link>`, a font, a classic or module
`<script>` sent no `Referer` at all; a navigation sent none, so the page it
built answered `document.referrer` with `""` (the getter was hardcoded to
that); an anchor's `referrerpolicy` attribute and its `noreferrer` keyword
were unread. This phase lands the row's remaining four pieces: the
`referrerpolicy` attribute, the `noreferrer` keyword, `document.referrer`,
and `Referer` on the page's own subresource loads and navigations.

## What changed

- `Document` (include/litebird/dom/Document.hpp, src/dom/Document.cpp) gains
  `Document::element_referrer_policy(element, document)` — the element's
  `referrerpolicy` attribute, ASCII whitespace trimmed, ASCII
  case-insensitively one of the Referrer Policy's **seven canonical names**
  (`no-referrer`, `no-referrer-when-downgrade`, `same-origin`, `origin`,
  `strict-origin`, `origin-when-cross-origin`, `unsafe-url`), through the
  same `parse_referrer_policy` Phase 896 pinned. An absent or unknown value
  answers the document's `effective_referrer_policy()`. The meta's legacy
  keywords (`never`, `default`, `always`) are not the attribute's — the
  attribute takes only the seven names, as HTML §4.2.5.3 says the keyword is
  a *referrer policy* and not a referrer policy *directive list*.
  `Document::element_sends_no_referrer(element)` answers whether
  `noreferrer` is a **token** of the element's whitespace-separated `rel`
  list — case-insensitive, not a substring: `rel="noreferrerp"` is not
  `noreferrer`.
- Subresource loads send a `Referer` worked out from the document:
  `DocumentStyles::request_context` (src/css/DocumentStyles.cpp) fills
  `send_referrer`, the document URL as the referrer, and the document's
  effective policy, so an image, a background image, a font, an `@import`
  and a stylesheet all carry it — `load_for_page`'s hop loop (below) turns
  that into the header. The stylesheet `<link>`'s own `referrerpolicy`
  attribute overrides the document's, at both places a link's sheet is
  fetched: `build_resolver`'s link branch and
  `DocumentStyles::load_linked_stylesheet` (the `link.relStyleSheet` path).
  An `<img>`'s own attribute overrides through
  `load_image_and_animation_for_element` (src/layout/LayoutTree.cpp). A
  classic `<script src>`'s attribute overrides at both of
  `JsInterpreter`'s script-load sites, and a module's through
  `make_module_request_context` (src/js/DomWindowBindings.cpp).
- Navigations send a `Referer` on every redirect hop:
  `ResourceLoader::load_http` (src/net/ResourceLoader.cpp) computes it per
  hop with `referrer_for_request(referrer_url, hop_address, policy)` — the
  same rule `load_for_page` already applied — when the caller's own headers
  name no `Referer`, and `load_navigation` passes the caller's referrer and
  policy down. `BrowserShell` (src/shell/BrowserShell.cpp) works the
  referrer out at every navigation that has one behind it: an anchor click
  sends nothing under the anchor's `noreferrer`, else under the anchor's
  `referrerpolicy` attribute, else the document's own, with the document URL
  as the referrer; keyboard activation (`activate_focused`) is the same
  click's answer; a reload re-sends the page's referrer under the page's
  effective policy; a back or a forward re-sends the entry's referrer —
  each history entry now keeps the referrer and the policy its navigation
  carried, and the traversal recomputes and re-sends them; a typed address
  sends none. A child frame's `location` navigation
  (`request_child_frame_navigation`, src/js/DomWindowBindings.cpp) carries
  the frame document's referrer under its policy, and the document the
  iframe builds gets the policy's answer as its referrer. A form submission
  is a navigation too: `navigate_form` captures the submitting document's
  URL and policy **before** `location` moves to the target, and its wire
  request carries the `Referer` they work out.
- `document.referrer` answers with what the page's own navigation carried
  after the policy (src/js/DomDocumentBindings.cpp reads the document's
  referrer): the navigation stores the policy-processed `Referer` on the
  document it builds (`m_pending_referrer`, consumed in `show_page`), so a
  same-origin navigation under the default policy answers the full URL, a
  cross-origin one answers the origin alone, a `noreferrer` or
  policy-refused one answers `""`, and a typed address answers `""`.

## The suite

`tests/suites/919-subresources-and-navigations-send-a-referer-under-the-page-s-policy.cpp`
pins the attribute table (the seven names, case and whitespace, an unknown
one and an absent one falling to the document, the meta's legacy keywords
rejected), the `noreferrer` token test, and the wire over a loopback server:
an `<img>` sending the full document URL same-origin and the origin alone
cross-origin (a second loopback server on another port is the other origin),
the img's `no-referrer` and `unsafe-url` overriding the document both ways;
a stylesheet `<link>` under an `origin` document sending its origin alone
and a `no-referrer` link sending nothing; a classic `<script src>` sending
the full URL and a `no-referrer` script sending nothing; anchor clicks —
same-origin full URL, cross-origin origin alone, both on the wire and on
the target page's `document.referrer` — with `noreferrer`, a
`referrerpolicy="no-referrer"` anchor and a `referrerpolicy="unsafe-url"`
anchor under a `no-referrer` document each answered; keyboard activation
sending the click's referrer and the `noreferrer` sending nothing on Enter;
a form submission's GET carrying the submitting page's URL; and a back /
forward re-sending the entry's referrer — the forward traversal carrying
the start page again, the back to a typed entry carrying none.

## Checks

```
make test    879 suites (878 on main, this suite the new one), cross-origin 114/114
make conformance           1973/1973;  js 1154/1158;  dom 678/678;  url 1188/1188;  xml 1718/1718
make diff-trees SEED=20261110    1500/1500;  diff-xml exit 0
make render-conformance    Canvas toDataURL: 45016/45016 checks agree
make wpt                   9570/9824, the 254 recorded fails unchanged
```

## Still open

Nothing of the row. An `<area>`'s `noreferrer` and `referrerpolicy` are
read by the same helpers, but an `<area>` click is not a navigation in this
engine yet (the shell's link walk and its interactive ring are `<a>`-only),
so the keyword has no navigation to ride there. No browser-equivalence
claim is made beyond the specification's structure.
