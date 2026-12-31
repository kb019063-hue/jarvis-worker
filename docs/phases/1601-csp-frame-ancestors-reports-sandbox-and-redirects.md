# Phase 1601: CSP `frame-ancestors`, `report-uri`/`report-to`, `sandbox`, `'unsafe-hashes'`, and redirect checks

Follow-up to Phases 1470, 1508, 1527, and 1553 (`ROADMAP.md` Wave 4 row 33, CSP Level 3).

## Changes

- **`include/litebird/net/ContentSecurityPolicy.hpp` & `src/net/ContentSecurityPolicy.cpp`**:
  - Added `CspSource::Kind::UnsafeHashes` (`'unsafe-hashes'`) and `allows_inline_attr_content()` enforcing CSP3 §6.7.2.3 on `script-src-attr` / `style-src-attr` (matching hashes permit inline attributes only when `'unsafe-hashes'` is also present).
  - Added `frame-ancestors` to the no-fallback list in `effective_directive()` and implemented `allows_frame_ancestor()` / `allows_frame_ancestors()` (ignored in `<meta>`, report-only emits `disposition = "report"`, skips `upgrade-insecure-requests` and `block-all-mixed-content`).
  - Added raw token storage and accessors for `report-uri` (`report_uris()`), `report-to` (`report_to_groups()`), and `sandbox` (`has_sandbox()`, `sandbox_tokens()`), honoring `<meta>` ignores for `report-uri` and `sandbox` and first-directive-wins semantics.
  - Added `ContentSecurityPolicy::format_violation_report_json()` producing RFC 8259-escaped W3C CSP Level 3 `{"csp-report":{...}}` payloads.
- **`include/litebird/net/ResourceLoader.hpp` & `src/net/ResourceLoader.cpp`**:
  - Added optional `csp_directive` on `ResourceRequestContext` and re-checked `upgrade-insecure-requests` and `allows_url(context.csp_directive, ...)` on every HTTP 3xx redirect hop in `ResourceLoader::load_for_page()`.
- **`src/net/Fetch.cpp`**:
  - Sets `hop_context.csp_directive = "connect-src"` before calling `ResourceLoader::load_for_page()` so `fetch()` redirects are checked against `connect-src`.
- **`src/js/Worker.cpp`**:
  - Sets `req_ctx.csp_directive = csp_directive` in `load_worker_script()` so worker script redirects are checked against `worker-src` / `script-src-elem`.
- **`tests/suites/1601-csp-frame-ancestors-reports-sandbox-and-redirects.cpp`**:
  - Covers `frame-ancestors`, `report-uri`/`report-to`, `sandbox`, `'unsafe-hashes'`, JSON report escaping, and loopback HTTP 302 redirect blocking/allowing for `connect-src` and `worker-src`.

## Verification

- `make -j2 suite SUITE=tests/suites/1601-csp-frame-ancestors-reports-sandbox-and-redirects.cpp`
- Regression check across existing CSP suites `1470`, `1508`, `1527`, and `1553`.
