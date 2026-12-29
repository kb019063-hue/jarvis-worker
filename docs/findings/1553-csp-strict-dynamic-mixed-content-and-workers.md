# Finding 1553: CSP lacked `'strict-dynamic'`, `upgrade-insecure-requests`, `block-all-mixed-content`, and `worker-src` enforcement

## Bug / gap

After Phases 1470, 1508, and 1527, four CSP Level 3 / Fetch security mechanisms were still missing or incomplete:

1. `'strict-dynamic'` was ignored during source-list parsing, so host/scheme/`'self'`/`*` and `'unsafe-inline'` expressions continued to allow scripts when `'strict-dynamic'` was set.
2. `upgrade-insecure-requests` was neither parsed nor applied to subresource or `WebSocket` URLs.
3. `block-all-mixed-content` was neither parsed nor checked against `https:` documents loading `http:`/`ws:`/`ftp:` subresources.
4. `worker-src` fell straight back to `default-src` (skipping `child-src` and `script-src` per CSP3 §6.1.1), `navigate-to` fell back to `default-src`, and `src/js/Worker.cpp` did not consult `req_ctx.csp` when loading worker scripts or `importScripts()`.

## Fix

- Implemented `'strict-dynamic'`, `upgrade-insecure-requests`, `block-all-mixed-content`, full `worker-src` fallback, and `navigate-to` no-fallback in `include/litebird/net/ContentSecurityPolicy.hpp` and `src/net/ContentSecurityPolicy.cpp`.
- Wired `upgrade-insecure-requests` into `src/net/ResourceLoader.cpp` and `src/net/WebSocket.cpp`.
- Wired `worker-src` (top-level worker script) and `script-src-elem` (module graph & `importScripts()`) into `src/js/Worker.cpp`.
- Follow-up fix for Virel Chromium 158 trial (`8167834839`): passed `parser_inserted = false` from `src/js/DomWindowBindings.cpp` for dynamically created `<script src>` elements under `'strict-dynamic'`, and removed `worker-src` from `is_script_directive()` so workers falling back to `script-src 'self' 'nonce-...' 'strict-dynamic'` remain allowed.

## Verification

- `make -j2 suite SUITE=tests/suites/1553-csp-strict-dynamic-mixed-content-and-workers.cpp`
- Re-ran adjacent CSP suites: `1470`, `1508`, and `1527`.
