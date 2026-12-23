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

**Phase 896** ([phase](../phases/896-the-page-s-referrer-policy-is-read.md), [finding](../findings/896-the-page-s-policy-was-never-read.md)) lands those two: the response's `Referrer-Policy` header is read onto the document wherever one is built from a navigation response (the shell's navigation sites and the command-line one-run page load, which is the path this row's leak was measured through), `<meta name="referrer">` is read as the parse inserts it (a later meta replacing an earlier one's answer, an invalid one leaving it), both through the Referrer Policy §6.6 parse — the last valid directive of the comma list wins, an unknown one ignored, and the meta's list takes HTML §4.2.5's legacy `never`/`default`/`always` — with the **meta** outranking the header where both are present, in both orders, as Chromium 158 answers (the landing watch measured it; the "the header takes precedence" this row wrote above was wrong there); and a `fetch()` or `XMLHttpRequest` with no `referrerPolicy` of its own works its `Referer` out from the document's policy instead of the default, the request's own `referrerPolicy` still winning. A page with neither a header nor a meta keeps Phase 878's default answers; `tests/suites/896-the-page-s-referrer-policy-is-read.cpp` holds the parse table, the meta and header precedence, and the wire over a loopback server, including a real `BrowserShell` navigation.

**Phase 919** ([phase](../phases/919-subresources-and-navigations-send-a-referer-under-the-page-s-policy.md),
[finding](../findings/919-subresources-and-navigations-sent-no-referer.md)) lands the rest: the element
attribute `referrerpolicy` is read wherever that element originates a load — the Referrer Policy's seven
canonical names, ASCII-trimmed and case-insensitive, an absent or unknown one falling to the document's
effective policy (the meta's legacy `never`/`default`/`always` are not the attribute's) — and the `noreferrer`
keyword is read as a token of the `rel` list, case-insensitive, not a substring. Every page-originated
subresource load sends a `Referer` worked out from the document — image, background image, stylesheet, font,
`@import`, classic script, module — each overridable by its own element's attribute (the stylesheet `<link>`'s
at both fetch sites, the `<img>`'s and the scripts' at theirs). Every navigation sends one per redirect hop
under the policy: an anchor click and keyboard activation (the anchor's `noreferrer` sends nothing, else its
`referrerpolicy`, else the document's), a reload re-sending the page's referrer under its policy, a back or
forward re-sending the entry's referrer (each history entry keeps the referrer and policy its navigation
carried), a child frame's `location` navigation, and a form submission (the submitting document's URL and
policy captured before `location` moves); a typed address sends none. `document.referrer` answers with what
the page's own navigation carried after the policy — the full URL same-origin, the origin alone cross-origin
under the default, `""` where the policy refused or no referrer was behind the navigation — instead of the
hardcoded `""`. `tests/suites/919-subresources-and-navigations-send-a-referer-under-the-page-s-policy.cpp`
holds the attribute table, the token test, and the wire over loopback servers, clicks, keyboard activation,
a form submission and a back/forward traversal.

**Done in Phases 896 and 919** ([phase](../phases/919-subresources-and-navigations-send-a-referer-under-the-page-s-policy.md),
[finding](../findings/919-subresources-and-navigations-sent-no-referer.md); the row struck by
[#1014](https://github.com/kb019063-hue/jarvis-worker/pull/1014)): the list below is landed whole.
Phase 896 took the first two — the response's `Referrer-Policy` header and `<meta name="referrer">`,
with the **meta** outranking the header where both are present, in both orders, as the landing watch
measured Chromium 158 answer — and Phase 919 took the rest: the `referrerpolicy` attribute wherever an
element originates a load, the `noreferrer` keyword read as a token of the `rel` list, a `Referer` on
every subresource load (image, background image, stylesheet, font, `@import`, classic script, module)
and per redirect hop of every navigation, and `document.referrer` answering what the page's own
navigation carried after the policy. Nothing of the row is left: the note the "Still open" section
below makes — an `<area>` click is not a navigation in this engine yet, so the keyword has no
navigation to act on there — is a future feature, not the row's. All 938 unit suites pass on the head
this strike was written at, the row's three included (`878-a-request-carries-a-referer-per-the-referrer-policy.cpp`,
`896-the-page-s-referrer-policy-is-read.cpp`,
`919-subresources-and-navigations-send-a-referer-under-the-page-s-policy.cpp`): the parse tables, the
meta/header precedence, and the wire over loopback servers, clicks, keyboard activation, a form
submission and a back/forward traversal.

The gap as the row stood after Phase 878 — what the list asked for:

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

**Still open:**

- nothing of the row. An `<area>`'s `noreferrer` is read by the same helper, but an `<area>` click is not a
  navigation in this engine yet (the shell's link walk and its interactive ring are `<a>`-only), so the
  keyword has no navigation to act on there.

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
