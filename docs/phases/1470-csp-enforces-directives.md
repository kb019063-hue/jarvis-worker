# Phase 1470: Content-Security-Policy headers and meta policies

Closes the initial Content-Security-Policy slice from `ROADMAP.md` Wave 4 row 33 ("Still open: CSP").

## What changed

- Added `include/litebird/net/ContentSecurityPolicy.hpp` and `src/net/ContentSecurityPolicy.cpp` (registered in `Makefile`):
  - Parses HTTP `Content-Security-Policy` headers (comma-separated multiple policies, case-insensitive header lookup from `header_list` with fallback to `headers`) and `<meta http-equiv="Content-Security-Policy" content="...">` elements.
  - Implements CSP3 §2.2.1 (first duplicate directive wins), §4.2 (`<meta>` ignores `frame-ancestors`, `report-uri`, `sandbox`), §6.1.1 directive fallback chains (`script-src-elem` → `script-src` → `default-src`, `style-src-elem` → `style-src` → `default-src`, `frame-src` → `child-src` → `default-src`, `base-uri` with no fallback), and §6.7 source expressions (`'none'`, `*`, `'self'` with `http`→`https` / `ws`→`wss` upgrades, `'unsafe-inline'` suppressed by nonce/hash, `'unsafe-eval'`, `'nonce-...'`, `'sha256-'`/`'sha384-'`/`'sha512-'`, scheme sources, host sources with wildcard subdomains, port/`*` and default-port equivalence, exact vs trailing-`/` prefix paths with percent-decoding).
  - Intersects multiple policies so every enforced policy must allow a load or inline execution.
- Added `Document::m_csp` (`csp()`, `add_csp_header()`, `add_csp_headers()`, `add_csp_meta()`, `set_csp()`, `clear_csp()`) in `include/litebird/dom/Document.hpp`.
- Added `std::shared_ptr<const ContentSecurityPolicy> csp` to `ResourceRequestContext` (`include/litebird/net/ResourceLoader.hpp`) so `fetch()` inherits a snapshot of the document's policy without coupling `src/net/Fetch.cpp` to `Document`.
- Wired ingestion:
  - `src/shell/BrowserShell.cpp`: `apply_response_referrer_policy()` forwards `response.header_list` / `response.headers` to `m_document->add_csp_headers()`.
  - `src/main.cpp`: CLI navigation extracts CSP headers into `nav_csp` and applies them to `doc`.
  - `src/html/HtmlTreeBuilderModes.cpp`: `<meta http-equiv="Content-Security-Policy">` in `<head>` calls `m_document->add_csp_meta()`.
- Wired enforcement:
  - `src/js/JsInterpreter.cpp`: checks `script-src-elem` (with element `nonce`) for classic external, classic inline, module external, and module inline `<script>` elements in both `load_page` and `load_xml_page`; snapshots `document->csp()` onto the `fetch()` request context.
  - `src/css/DocumentStyles.cpp`: checks `style-src-elem` (with element `nonce`) for inline `<style>`, `<link rel="stylesheet">`, and `@import` rules (both `collect_css_chunks()` and `load_import_text()`).
  - `src/js/DomStyleBindings.cpp`: prevents `sheet_text_and_base()` from falling back to `element.text_content()` when CSP blocks an inline `<style>`.
  - `src/js/DomWindowBindings.cpp`: checks `connect-src` in `XMLHttpRequest` (covering both `data:` and HTTP(S)), `script-src-elem` for dynamic `<script src>`, and `img-src` for `<img>` loads (including `data:`).
  - `src/layout/LayoutTree.cpp`: checks `img-src` in `load_image_and_animation_for_element()` (including `data:`) so `naturalWidth`, `naturalHeight`, and layout respect `img-src`.
  - `src/net/Fetch.cpp`: rejects `fetch()` with `TypeError` when `connect-src` refuses the URL.
- Added `tests/suites/1470-csp-enforces-directives.cpp` covering parser rules, source matching, policy intersection, `<meta>` enforcement timing for inline scripts/styles and nonces, and `XMLHttpRequest` / `<img>` / `fetch()` enforcement.

## Deferred follow-ups

See `docs/findings/1470-csp-enforces-directives.md` (notably `'unsafe-eval'` enforcement in `JsEval.cpp`, deferred to avoid overlapping open PR `#1459`).
