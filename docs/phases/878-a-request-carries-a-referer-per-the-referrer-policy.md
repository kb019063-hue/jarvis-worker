# A request carries a `Referer` worked out by the Referrer Policy

**Phase 878, finding 878.** `fetch()` and `XMLHttpRequest` sent no `Referer`.
A page's request to another origin had no referrer at all, and a redirect had
none either. This phase sends one, worked out by the Referrer Policy (§8.1,
§8.4) from the document URL, the request's own `referrerPolicy`, and the URL of
each hop.

## The change

- `ResourceLoader::referrer_for_request(referrer, request, policy)` is the
  policy table: `no-referrer`, `no-referrer-when-downgrade`, `same-origin`,
  `origin`, `strict-origin`, `origin-when-cross-origin`,
  `strict-origin-when-cross-origin` (the default, and what `""` means), and
  `unsafe-url`. The referrer is stripped of userinfo and fragment; `origin` is
  the origin with a trailing slash; a downgrade is an https referrer sent to a
  non-https request; a referrer that is not http(s) (`file:`, `about:blank`)
  sends nothing.
- `ResourceRequestContext` has three fields: `send_referrer`, `referrer_url` and
  `referrer_policy`. Only `fetch()` and `XMLHttpRequest` set `send_referrer`, so
  module, worker, stylesheet and image loads send no `Referer`, as before.
- In `fetch()`, a request's referrer is the document (`about:client`), or the URL
  it was given, and `""` is no referrer. It is passed with the request's
  `referrerPolicy`.
- In the `Request` constructor, a `referrer` whose origin is not the page's is
  replaced by `about:client` (Fetch §5.4 step 20). Without this a script could
  name another origin as the Referer of its request, which the landing session
  found: `fetch(url, {referrer: 'http://other/'})` sent `Referer: http://other/`.
- In the redirect loop of `load_for_page`, the `Referer` is removed from the
  hop's headers and worked out again for that hop's URL, from the same referrer.
  So a redirect to another origin carries that origin, not the first hop's URL.

## What it measures

- **The policy table, 22 cases, without a network.** Each named policy, the
  default, userinfo, the downgrade cases, and the non-http referrers.
- **On the wire.** A loopback server records each request's `Referer`:
  same-origin (full URL), cross-origin by host (origin with a trailing slash),
  `no-referrer` (no header), `send_referrer` off (no header), and a redirect
  that crosses origin (the first hop's full URL, then the origin).
- **The forged referrer.** A `Request` whose referrer names another origin is
  checked by the suite (`about:client`, the page's own URL kept when same origin,
  `http` against `https`, `""`). With the check disabled the suite fails.
- **End to end.** A page served from one loopback port fetches from another
  and makes an XHR there. The server logged: `fetch()` cross-origin
  `http://127.0.0.1:8781/`; `fetch()` same-origin `http://127.0.0.1:8781/page.html`;
  `fetch()` with `referrerPolicy: "no-referrer"` no header; XHR cross-origin
  `http://127.0.0.1:8781/`; the page's own navigation no header.
- `make test` 855/855 suites, `tools/conformance/verify_fetch_request.py` 10/10,
  JS 1154/1158, DOM 678/678.
- test262 (`built-ins language annexB`): 37,992 with this change and 37,992
  without it on the same tree. 0 gained, 0 lost. The network path is not in
  test262, so the number does not move; `docs/metrics.json` is updated to what
  was measured here (main's file says 37,991 from an earlier base).

The suite is `tests/suites/878-a-request-carries-a-referer-per-the-referrer-policy.cpp`.

## What is not in it

- **The page's own policy.** A page's `Referrer-Policy` header, its
  `<meta name="referrer">` and an element's `referrerpolicy` attribute are not
  read, so every page uses the default policy. **This makes one thing worse, and
  the change is not safe to land as a fix for pages that ask for privacy.** A
  page that sends `Referrer-Policy: no-referrer` now has its origin sent on its
  cross-origin `fetch()`. Measured here: a page served with that header, fetching
  `http://127.0.0.1:8792/` from `http://127.0.0.1:8791/`, makes the server log
  `Referer: http://127.0.0.1:8791/`; on `main` the same request carried no
  Referer. The landing session measured it on the branch as 12 of 31 requests
  under that header carrying the page's URL. The row in AGENTS.md ("The page's
  own referrer policy is not read", `docs/tasks/878-the-page-s-referrer-policy-is-not-read.md`)
  holds the fix, which is the next thing to do in this area.
- **`document.referrer`** still answers `""`.
- **Page navigation** (a link or a form) sends no `Referer`.
- **Subresource loads** (scripts, stylesheets, images, modules) send none.
- **`Referrer-Policy` on the response** and **`<a rel=noreferrer>`** are not
  handled.
- **Downgrade by address.** A downgrade is decided by scheme only: an https
  referrer to an http request, even a loopback one. The standard's
  "potentially trustworthy" exception for `http://localhost` is not applied.
