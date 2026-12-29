# Phase 1508: CSP Report-Only, violations, form-action, frame-src, and WebSocket connect-src

Follow-up slice to Phase 1470 (`ROADMAP.md` Wave 4 row 33, "Still open: CSP").

## What changed

- `include/litebird/net/ContentSecurityPolicy.hpp` and `src/net/ContentSecurityPolicy.cpp`:
  - Added `CspViolation` (`document_uri`, `blocked_uri`, `violated_directive`, `effective_directive`, `original_policy`, `disposition`).
  - Preserved `original_policy` on `CspPolicy` and returned the matched directive name from `effective_directive()` so `violatedDirective` accurately reflects fallback directives (e.g. `default-src` when `img-src` falls back).
  - Added `Content-Security-Policy-Report-Only` support (`add_report_only_header()`, parsed alongside `content-security-policy` in `add_headers()`, `has_enforced()`, `has_report_only()`, `report_only_size()`). Report-only policies never block and emit violations with `disposition == "report"`.
  - Added optional `std::vector<CspViolation>* violations = nullptr` out-parameter to `allows_url()`, `allows_inline()`, and `allows_eval()` (preserving existing call signatures).
  - Marked `form-action` as having no fallback to `default-src` per CSP3 §6.1.1 (matching `base-uri`).
- `include/litebird/dom/Document.hpp`: added `add_csp_report_only_header()`.
- `src/net/WebSocket.cpp`: enforces `connect-src` inside the `WebSocket` constructor, dispatches `securitypolicyviolation` events on `document`, and throws `SecurityError` when refused by an enforced policy.
- `src/js/DomWindowBindings.cpp`:
  - Added `dispatch_csp_violations()` dispatching bubbling `SecurityPolicyViolationEvent` (`securitypolicyviolation`) on `document`.
  - Wired `form-action` enforcement in `navigate_form()`.
  - Wired `frame-src` enforcement in `schedule_iframe_navigation()` (releasing parent load delay when blocked).
  - Wired violation event dispatch for `XMLHttpRequest` (`connect-src`) and dynamic `<script src>` (`script-src-elem`).
- `tests/suites/1508-csp-report-only-violations-and-navigation.cpp`: covers Report-Only non-blocking behavior, violation fields, `form-action` / `frame-src` fallback rules, `<meta http-equiv="Content-Security-Policy-Report-Only">` rejection, `WebSocket` `SecurityError` + violation event, `XMLHttpRequest` report-only pass-through, and `form-action` / `frame-src` blocking.
