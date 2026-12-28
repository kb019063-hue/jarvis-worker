# Finding 769 — page requests could not prompt for origin authentication

Status: **resolved by Phase 769**, `docs/phases/769-origin-auth-prompt-subresources.md`.

## The finding

`ResourceLoader::load_for_page()` fetched page-initiated HTTP(S) requests but stopped at an origin `401`, even when the embedder had registered the origin-auth prompt callback or credentials were stored for the challenged realm. Only `load_http()` navigations used the Phase 729 prompt flow.

## Why it mattered

Protected resources requested by a page—such as images, stylesheets, scripts, and Fetch requests—could not use the host's existing authentication integration. Extending the flow must not let an origin challenge reach the proxy callback, send credentials before a `401`, or violate a request's credentials mode.

## The fix

After a page request receives a supported `401`, the loader first tries stored credentials for that challenged origin and realm. If none can answer, it may invoke the existing origin callback, validate its selected offered realm and header-safe credentials, store the pair only in the origin credential store, and retry. Digest stale-nonce handling is retained. Requests with credentials omitted do not attempt authentication or invoke the callback. Proxy `407` handling stays separate.

## What remains

Digest challenges with charsets other than UTF-8 remain out of scope; Basic credentials remain unnormalized because RFC 7617 does not require normalization.
