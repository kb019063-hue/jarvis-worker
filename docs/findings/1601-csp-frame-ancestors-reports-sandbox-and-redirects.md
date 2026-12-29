# Finding 1601: HTTP redirects bypassed CSP `connect-src` and `worker-src`, and Level 3 policy helpers were incomplete

## Observation

1. `fetch()` checked `connect-src` only on the initial request URL before calling `ResourceLoader::load_for_page()`, and `Worker.cpp` checked `worker-src` / `script-src-elem` only on the initial worker URL. A `302 Location:` redirect from an allowed origin to a disallowed origin bypassed CSP enforcement (and did not re-apply `upgrade-insecure-requests`).
2. `ContentSecurityPolicy` skipped `frame-ancestors`, `report-uri`, and `sandbox` in `<meta>` policies but had no enforcement or accessor APIs for them, did not support `report-to` or JSON `{"csp-report":{...}}` formatting, and had no `'unsafe-hashes'` handling for inline attribute directives (`script-src-attr` / `style-src-attr`).

## Resolution

- Added `ResourceRequestContext::csp_directive` and re-applied `upgrade-insecure-requests` plus `allows_url(context.csp_directive, ...)` on each HTTP 3xx redirect hop inside `ResourceLoader::load_for_page()`, wired from `Fetch.cpp` (`"connect-src"`) and `Worker.cpp` (`csp_directive`).
- Added `allows_frame_ancestor(s)()`, `allows_inline_attr_content()` with `'unsafe-hashes'`, `report_uris()`, `report_to_groups()`, `has_sandbox()`, `sandbox_tokens()`, and `format_violation_report_json()` in `ContentSecurityPolicy`.
