# Phase 1553: CSP `'strict-dynamic'`, `upgrade-insecure-requests`, `block-all-mixed-content`, and `worker-src`

Follow-up slice to Phases 1470, 1508, and 1527 (`ROADMAP.md` Wave 4 row 33, "Still open: CSP").

## What changed

- `include/litebird/net/ContentSecurityPolicy.hpp` and `src/net/ContentSecurityPolicy.cpp`:
  - Added `CspSource::Kind::StrictDynamic` (`'strict-dynamic'`). Per CSP3 §6.7.2.3, on script element directives (`script-src`, `script-src-elem`), `'strict-dynamic'` ignores host, scheme, `'self'`, and `*` source expressions for parser-inserted script requests (`parser_inserted == true`, the default), allows non-parser-inserted dynamically created script requests (`parser_inserted == false`), and ignores `'unsafe-inline'` for inline checks (requiring a matching nonce or hash). `worker-src` is excluded so `new Worker()` continues honoring `'self'` / host allowlists when falling back to `script-src` with `'strict-dynamic'`.
  - Added optional `bool parser_inserted = true` parameter to `ContentSecurityPolicy::allows_url()`.
- `src/js/DomWindowBindings.cpp`: passes `/*parser_inserted=*/false` for dynamically created `<script src>` elements so `'strict-dynamic'` allows trust-propagated dynamic scripts while keeping mixed-content checks active.
  - Updated `effective_directive()` so `worker-src` follows the full CSP3 §6.1.1 fallback chain (`worker-src` -> `child-src` -> `script-src` -> `default-src`), and marked `navigate-to` as having no fallback to `default-src`.
  - Added `upgrades_insecure_requests()`, `blocks_all_mixed_content()`, and `upgrade_insecure_url()`. Report-only policies never trigger upgrades.
  - Updated `allows_url()` to apply `upgrade-insecure-requests` before policy evaluation and enforce `block-all-mixed-content` (emitting `violatedDirective == "block-all-mixed-content"` for both enforced blocks and report-only checks).
- `src/net/ResourceLoader.cpp`: applies `upgrade-insecure-requests` to `http://` and `ws://` targets inside `ResourceLoader::load_for_page()` when `context.csp` enables it.
- `src/net/WebSocket.cpp`: upgrades `ws://` -> `wss://` when `doc->csp().upgrades_insecure_requests()` is true before `connect-src` / mixed-content evaluation and socket construction.
- `src/js/Worker.cpp`: enforces `worker-src` on top-level worker script loads and `script-src-elem` on module dependency imports and `importScripts()` when `req_ctx.csp` is present.
- `tests/suites/1553-csp-strict-dynamic-mixed-content-and-workers.cpp`: covers `'strict-dynamic'` (URL & inline, script vs style), `upgrade-insecure-requests` (including `:80` normalization and report-only non-upgrade), `block-all-mixed-content` (enforced, report-only, ordered after upgrade), `worker-src` fallback chain, `navigate-to` no-fallback, and end-to-end HTML + WebSocket mixed-content violation dispatch.
