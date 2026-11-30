# `FormData` bodies reach the wire as `multipart/form-data` since Phase 488

**`FormData` bodies reach the wire as `multipart/form-data` since Phase 488** ([`docs/phases/488-formdata-bodies-are-multipart.md`](docs/phases/488-formdata-bodies-are-multipart.md), [finding 488](docs/findings/488-formdata-was-a-to-string.md)). Every body path stringified a FormData — `extract_body_init` (`fetch()`, `new Request()`, `fetch(Request)`) in `src/net/Fetch.cpp`, the `Response` constructor there, and `XMLHttpRequest.send()` in `src/js/DomWindowBindings.cpp` — so the wire carried the literal text `[object FormData]` with `text/plain;charset=UTF-8`. One serializer in `src/js/DomFormBindings.cpp` now emits RFC 7578 parts (per-body boundary, `name=` with `%` `"` CR LF percent-encoded, `filename="blob"` for nameless Blobs and empty-named Files, per-part `Content-Type` defaulting to `application/octet-stream`, CRLF endings, closing `--boundary--\r\n`); a script-set `Content-Type` wins in all three places. File bytes come from the shared `blob_bytes`. Verified by `tests/suites/488-formdata-bodies-are-multipart.cpp` (structure, escaping, order, defaults, the explicit-type win, the `Response` path; the suite fails on the old tree with `content-type is multipart: not truthy` and body `"[object FormData]"`) and by `tools/conformance/verify_formdata_body.py`, which POSTs from the CLI to a raw TCP loopback server: `CHECK:fetch=200`, `CHECK:xhr=200`, `PASS` on bytes, parts, `Content-Length`.

**Phase 528** ([`docs/phases/528-fetch-and-xhr-honor-http-proxy.md`](docs/phases/528-fetch-and-xhr-honor-http-proxy.md), [finding 528](docs/findings/528-fetch-and-xhr-proxy-routing-had-no-integration-test.md)) closes the HTTP proxy item with an end-to-end loopback test: both `fetch()` and XHR send POSTs through `HTTP_PROXY` to reserved `.invalid` destinations, and the proxy receives the absolute-form URL and exact body. No engine change was needed; both APIs already use `ResourceLoader::load_for_page()`, which Phase 492 taught to route through proxies. Still open: streaming `ReadableStream` bodies, HTML form *navigation* multipart bodies, and filename transcoding beyond the four escaped characters

## Files

`src/net/Fetch.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/DomFormBindings.cpp`, `include/litebird/js/DomBindings.hpp`, `tests/suites/488-formdata-bodies-are-multipart.cpp`, `tests/suites/528-fetch-and-xhr-use-http-proxy.cpp`, `tools/conformance/verify_formdata_body.py`

## Described in

[`docs/phases/488-formdata-bodies-are-multipart.md`](docs/phases/488-formdata-bodies-are-multipart.md), [`docs/findings/488-formdata-was-a-to-string.md`](docs/findings/488-formdata-was-a-to-string.md), [`docs/phases/528-fetch-and-xhr-honor-http-proxy.md`](docs/phases/528-fetch-and-xhr-honor-http-proxy.md), [`docs/findings/528-fetch-and-xhr-proxy-routing-had-no-integration-test.md`](docs/findings/528-fetch-and-xhr-proxy-routing-had-no-integration-test.md)

## Note

The boundary is random per body (18 OS-random bytes, hex); not derived from content, not baked in. `filename="blob"` matches Chromium/Firefox; the spec's wording was not re-audited for the empty-name File edge
