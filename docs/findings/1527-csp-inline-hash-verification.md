# Finding 1527: Inline `<script>` and `<style>` CSP hash sources never matched

## Bug / gap

Before Phase 1527, `ContentSecurityPolicy` parsed `'sha256-...'`, `'sha384-...'`, and `'sha512-...'` source tokens into `CspSource::Kind::Hash`, and `allows_inline()` correctly suppressed `'unsafe-inline'` when a hash was present — but it never received the inline element's text and never computed or compared digests. As a result, any policy relying on CSP hashes blocked every inline `<script>` and `<style>`, even when its digest matched exactly.

## Fix

- Added `ContentSecurityPolicy::allows_inline_content()` with self-contained FIPS 180-4 SHA-256/384/512 digests, Base64 encoding, and CSP3 base64url (`-` -> `+`, `_` -> `/`) normalization.
- Wired inline `<style>` checks in `src/css/DocumentStyles.cpp` and inline `<script>` checks in `src/js/JsInterpreter.cpp` to pass the element's text content.
- Existing `DomStyleBindings.cpp` fallback at line 9905 was intentionally left untouched to avoid overlapping 7 open PRs: when a `<style>` hash matches, `DocumentStyles::load_stylesheet_text()` returns `true` so the fallback is skipped; when it fails, `allows_inline()` also returns `false` because a hash source is present.

## Verification

- `make -j2 suite SUITE=tests/suites/1527-csp-inline-hash-verification.cpp`
- Re-ran `tests/suites/1470-csp-enforces-directives.cpp` and `tests/suites/1508-csp-report-only-violations-and-navigation.cpp` (both adjacent CSP suites).
