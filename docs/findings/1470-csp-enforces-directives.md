# Finding 1470: Content-Security-Policy was neither parsed nor enforced

## Before

Litebird had no `Content-Security-Policy` parser, storage, or enforcement anywhere in `src/` or `include/` (tracked as "Still open: CSP" in `ROADMAP.md` Wave 4 row 33). Both HTTP `Content-Security-Policy` response headers and `<meta http-equiv="Content-Security-Policy">` tags were ignored, so inline scripts, inline styles, external scripts/stylesheets/`@import`, images, `XMLHttpRequest`, and `fetch()` ran unrestricted regardless of policy.

## Fix

Added `ContentSecurityPolicy` (`include/litebird/net/ContentSecurityPolicy.hpp`, `src/net/ContentSecurityPolicy.cpp`), stored it on `Document::m_csp`, ingested HTTP headers (`BrowserShell.cpp`, `main.cpp`) and `<meta http-equiv="Content-Security-Policy">` (`HtmlTreeBuilderModes.cpp`), and enforced `script-src-elem`, `style-src-elem`, `img-src`, and `connect-src` across `JsInterpreter.cpp`, `DocumentStyles.cpp`, `DomStyleBindings.cpp`, `DomWindowBindings.cpp`, `LayoutTree.cpp`, and `Fetch.cpp`.

## Out of scope / follow-ups

- `'unsafe-eval'` enforcement in `src/js/JsEval.cpp` (`allows_eval()` is implemented and unit-tested, but wiring it into `JsEval.cpp` is deferred to avoid overlapping open PR `#1459`).
- Hash verification (SHA-256/384/512 digest computation for inline scripts/styles; hashes are parsed so they correctly suppress `'unsafe-inline'`, per CSP3 §6.7.2.3).
- `WebSocket` (`connect-src`), `<base>` (`base-uri`), `<form>` (`form-action`), `<iframe>` (`frame-src`), `font-src`, `media-src`, `script-src-attr` / `style-src-attr`, `Content-Security-Policy-Report-Only`, and `securitypolicyviolation` events.
- Multiple `<meta>` timing on `fetch()` snapshot: the snapshot is taken when the `fetch()` binding context is created rather than per-call (matches `document_referrer_policy` in `JsInterpreter.cpp:1241`).
