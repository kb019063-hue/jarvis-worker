# What a stylesheet loads carries the page's referrer or none, where a browser sends the stylesheet's address

What Phase 919 leaves, measured on 8 December 2026 by the landing session
against Chromium 158, on `main` at `3b6e1d5` with #919. Two servers on one
machine (ports 8131 and 8132) wrote down the `Referer` of every request; a
page on the first, under each of twelve policies, loaded stylesheets,
scripts, images and frames from both, with and without a `referrerpolicy`
attribute, and asked by `fetch` and `XMLHttpRequest`. Chromium makes 664
requests. With `--dump-layout` this engine makes 624 of them (the other 40
are navigations), and what it sends is what Chromium sends in 240 on `main`
and in 564 with #919; none it had right is lost. The 60 that are left are
what a stylesheet itself loads, under every policy:

| the request | `Referer` here, with #919 | on `main` | Chromium |
| :--- | :--- | :--- | :--- |
| an `@import` in a stylesheet, to the other origin (48 of the 60) | none | none | the stylesheet's address, or its origin when the stylesheet is of the page's origin and the policy trims |
| the `background-image: url(…)` in a stylesheet of the other origin (12) | the page's address as the page's policy trims it (`http://127.0.0.1:8131/` under the default) | none | the stylesheet's address |

In Chromium a request that a stylesheet makes, for an `@import` or a
`url()` in it, carries that stylesheet's address as its referrer, trimmed by
the policy in force; the page's address is not sent. (Which specification
says so, and where, was not looked up: the landing session cannot open them
from where it runs. The measure is the browser's requests.)

Not asked, because neither `--run-script` nor `--dump-layout` follows a
navigation: the 40 requests of a link that is clicked (plain, `noreferrer`,
`noopener`, with `referrerpolicy`), `location.href`, a form and a
`<meta http-equiv=refresh>`. The phase's own suite asks them of the shell.

**Done in Phase 971** ([phase](../phases/971-stylesheet-loads-send-the-stylesheets-address-as-referrer.md),
[finding](../findings/971-stylesheet-loads-carried-no-referrer-or-the-pages.md)):
external stylesheets (`<link rel="stylesheet">`, `<?xml-stylesheet?>`, and
`@import`) now retain their own base URL, referrer URL (post-redirect URL when
CORS-same-origin, fragment-stripped request URL on opaque cross-origin `no-cors`
responses), and HTTP `Referrer-Policy` header (last valid non-legacy token;
`"strict-origin-when-cross-origin"` added to `Document::parse_referrer_policy`).
`<link referrerpolicy>` remains scoped to the `<link>` request itself.
`collect_css_chunks` keeps each imported chunk paired with its own origin so
`@import` sends its importing sheet's URL (falling back to the document's
effective policy when the sheet has no `Referrer-Policy` header), while external
`background-image: url(...)` and `@font-face src: url(...)` loads send the
declaring sheet's URL under its own header (defaulting to
`"strict-origin-when-cross-origin"` when absent, matching Chromium). Inline
`<style>`, `adoptedStyleSheets`, and inline `style="..."` keep the document URL
and document policy. Verified with suite
`tests/suites/971-stylesheet-loads-send-the-stylesheets-address-as-referrer.cpp`,
917/917 `./build/test_suite`, and a 708/708 two-server loopback `--dump-layout`
matrix across all twelve policies.

**Still open:** nothing of this row.
