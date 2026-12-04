# Phase 769 — origin HTTP authentication prompts include page requests

Task: HTTP authentication is whole except for the parts that need a prompt or a proxy. Finding 769; agent Quokka.

## What was wrong

Phase 729 added an origin `401` prompt callback to `load_http()` navigation loads, but `load_for_page()` handles the HTTP(S) requests made by pages and did not consult the callback or stored origin credentials after a challenge. A protected image, stylesheet, script, or Fetch request therefore failed even when the host had an authentication prompt available.

## What changed

Page-initiated HTTP(S) requests now use the existing origin-auth challenge path after a `401`: matching stored credentials are tried first; otherwise the configured embedder callback receives the challenged resource's origin and supported scheme/realm choices. Valid callback credentials are stored only in the origin credential store and retried only after the challenge. Digest stale-nonce retry and `Authentication-Info` handling are retained.

The request's Fetch credentials mode gates authentication. Requests with credentials omitted neither use stored credentials nor invoke the prompt. Authentication remains origin-scoped and does not handle proxy `407` challenges; the independent proxy credential and prompt paths are unchanged. One credential attempt and at most one callback attempt are bounded per page load across redirects.

## Verification

- `make suite SUITE=tests/suites/769-origin-auth-prompt-subresources.cpp`: **1/1 suite passed**, covering included cross-origin prompting and retry, challenged-origin identity, stored-credential precedence, and `credentials: "omit"` fail-closed behavior.
- `make -j2 asan-suite SUITE=tests/suites/769-origin-auth-prompt-subresources.cpp`: **1/1 suite passed** under AddressSanitizer and UndefinedBehaviorSanitizer.
- `make -j2 test`: **783 engine suites passed**; the cross-origin Window/Location and MessageChannel suite passed **114 checks**.
- `make -j2 conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees`: passed. `make diff-xml`: 4,000 documents, 0 differential findings; XML round trip **3,000/3,000** identical. `make fuzz`: 0 findings.

## What is still open

Digest challenges with charsets other than UTF-8 remain out of scope. Basic credentials remain unnormalized, as RFC 7617 does not require normalization.
