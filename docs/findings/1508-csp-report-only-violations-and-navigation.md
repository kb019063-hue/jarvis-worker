# Finding 1508: CSP Report-Only, violation events, form-action, frame-src, and WebSocket connect-src were not wired

## Before

After Phase 1470 landed basic `Content-Security-Policy` enforcement (`script-src-elem`, `style-src-elem`, `img-src`, `connect-src` for XHR/`fetch()`), the following CSP3 behaviors remained missing:
- `Content-Security-Policy-Report-Only` headers were ignored.
- No `securitypolicyviolation` (`SecurityPolicyViolationEvent`) events were dispatched, and `ContentSecurityPolicy` did not record `violatedDirective`, `effectiveDirective`, `originalPolicy`, or `disposition`.
- `form-action` fell back to `default-src` (against CSP3 §6.1.1) and was never enforced in `navigate_form()`.
- `frame-src` was never enforced in `schedule_iframe_navigation()`.
- `new WebSocket(...)` did not check `connect-src` or throw `SecurityError`.

## Fix

Added `CspViolation` and Report-Only policy lists to `ContentSecurityPolicy`, prevented `form-action` from falling back to `default-src`, enforced `connect-src` in `WebSocketObject::create_constructor`, enforced `form-action` and `frame-src` in `DomWindowBindings.cpp`, and dispatched `securitypolicyviolation` events on `document` across those sites as well as XHR and dynamic `<script src>`.

## Remaining follow-ups

- `'unsafe-eval'` wiring in `src/js/JsEval.cpp` (avoided here to stay conflict-free with open PRs `#1474` and `#1485`).
- `<base>` (`base-uri`) enforcement in `src/js/DomBindings.cpp` (avoided here to stay conflict-free with open PR `#1498`).
- Inline script/style SHA-256/384/512 digest verification (hashes still suppress `'unsafe-inline'`, per CSP3 §6.7.2.3).
- `securitypolicyviolation` dispatch for parser-time blocks in `JsInterpreter.cpp` / `DocumentStyles.cpp` and async `fetch()` calls.
