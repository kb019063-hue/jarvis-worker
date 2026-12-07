# The page's own referrer policy is not read

**The page's own referrer policy is not read** since Phase 878 ([phase](docs/phases/878-a-request-carries-a-referer-per-the-referrer-policy.md),
[finding](docs/findings/878-a-request-carried-no-referer.md)): Phase 878 sends a `Referer` from `fetch()` and
`XMLHttpRequest` by the Referrer Policy table, and uses the default policy for every request, because no page's
own policy is read. That is a real gap, and this change makes it visible: a page that sends
`Referrer-Policy: no-referrer` now has its URL sent on its requests, where on `main` nothing was sent.
The landing session measured this on the branch: 12 of 31 requests under that header carry the page's URL,
which the page asked not to be sent.

Nothing is fixed yet. What is open:

- the response's `Referrer-Policy` header (the last valid one of a comma-separated list wins; an unknown value
  is ignored), applied to the document's requests when the request's own `referrerPolicy` is `""`;
- `<meta name="referrer" content="…">` in the document, which the same rule applies to, with the header taking
  precedence where both are present, as the standard says;
- the element attribute `referrerpolicy` on `<a>`, `<area>`, `<link>`, `<img>`, `<iframe>`, `<script>`, and the
  `noreferrer` keyword on `<a>` and `<area>` (which also drops `Referer` on the navigation);
- `document.referrer`, which still answers `""` (it is the referrer of the page's own navigation, and the
  navigation sends none today);
- `Referer` on subresource loads (scripts, stylesheets, images, modules), which send none.

The first two are the ones that stop the leak above, and they should land before any other row here.

## Files

`src/net/Fetch.cpp`, `src/net/ResourceLoader.cpp`, `include/litebird/net/ResourceLoader.hpp`,
`src/js/DomWindowBindings.cpp`, `src/js/DomDocumentBindings.cpp`, `src/js/JsInterpreter.cpp`,
`src/dom/` (where `<meta>` is read), `tests/suites/878-a-request-carries-a-referer-per-the-referrer-policy.cpp`

## Described in

Phase 878 (`docs/phases/878-a-request-carries-a-referer-per-the-referrer-policy.md`), which lists this gap
and the rest of what is not in that change.

## Note

Measured by the landing session on the branch of Phase 878: under `Referrer-Policy: no-referrer`, 12 of 31
requests of a page carried its URL. The 31 requests and the server that counted them are not in the
repository; the measure is the landing session's.
