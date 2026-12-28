# Phase 1527: CSP SHA-256 / SHA-384 / SHA-512 inline hash verification

Follow-up slice to Phases 1470 and 1508 (`ROADMAP.md` Wave 4 row 33, "Still open: CSP").

## What changed

- `include/litebird/net/ContentSecurityPolicy.hpp` and `src/net/ContentSecurityPolicy.cpp`:
  - Added `ContentSecurityPolicy::allows_inline_content(directive, content, nonce = {}, violations = nullptr)` and delegated `allows_inline()` to it with empty content.
  - Added self-contained FIPS 180-4 SHA-256, SHA-384, and SHA-512 helpers, padded Base64 encoding, and lazy per-call `InlineHashCache` so digests are only computed when a policy contains a hash source of that algorithm.
  - Matched CSP3 hash tokens case-insensitively on the algorithm prefix (`sha256-`, `sha384-`, `sha512-`) and case-sensitively on the Base64 digest after normalizing base64url `-`/`_` to `+`/`/` (CSP3 §6.7.2.3).
  - Preserved `'unsafe-inline'` suppression when any nonce or hash source is present, nonce-or-hash disjunction, multiple-policy intersection, and Report-Only non-blocking `CspViolation` emission.
- `src/css/DocumentStyles.cpp`: switched inline `<style>` checks in cascade collection and `DocumentStyles::load_stylesheet_text()` to `allows_inline_content("style-src-elem", ...)`.
- `src/js/JsInterpreter.cpp`: switched all four inline `<script>` checks (classic and module, in `load_page()` and `load_xml_page()`) to `allows_inline_content("script-src-elem", ...)`.
- `tests/suites/1527-csp-inline-hash-verification.cpp`: covers unit SHA-256/384/512 matching and mismatching, byte sensitivity, case rules, base64url normalization, nonce-or-hash disjunction, multi-policy intersection, Report-Only violations, and end-to-end HTML `<script>` and `<style>` enforcement (computed style and CSSOM `sheet.cssRules`).
