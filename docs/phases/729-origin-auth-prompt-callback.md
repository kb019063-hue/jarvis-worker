# Phase 729 — origin HTTP authentication can ask its embedder

Task: HTTP authentication is whole except for the parts that need a prompt or a proxy. Finding 729; agent Quokka.

## What was wrong

An origin that answered `load_http()` with `401 Unauthorized` could be retried only with credentials already stored through `ResourceLoader::set_auth_credentials`. There was no optional host/embedder decision point, so an application could not obtain credentials at challenge time. Proxy `407` challenges use separate credentials and must not be exposed as origin authentication.

## What changed

`ResourceLoader` now offers `set_auth_prompt_callback` and public challenge metadata. During a `load_http()` navigation, the callback receives the challenged origin and supported scheme/realm choices. It may cancel or select an offered realm and supply its username/password. Existing stored credentials are attempted first. The callback runs without credential locks held, is caught if it throws, is limited to one prompt attempt per load, and its selected realm and header-safe credentials are validated before an authorization header is retried or the credentials are stored.

Only supported, usable Basic and Digest challenges are offered; unsupported-only challenges do not trigger a prompt. Cancellation, exceptions, an unoffered realm, and unsafe or unusable callback output fail closed. The callback handles origin `401` only; proxy `407` handling and proxy credentials remain independent. No callback is installed by default, preserving the previous fail-closed behavior.

## Verification

- `make suite SUITE=tests/suites/729-origin-auth-prompt-callback.cpp`: **1/1 suite passed**, covering the no-callback case, prompt/retry, stored-credential precedence, cancellation, unsafe credentials, unoffered realm, callback exception, and proxy `407` isolation.
- `make -j2 test`: **762 engine test suites passed**; cross-origin Window/Location and MessageChannel suite: **114 checks, 0 failures**.
- `make suite SUITE=tests/suites/434-proxy-authorization.cpp`: **1/1 suite passed**.
- `make security-https`: **36 HTTPS cases, 0 failures**.
- `make -j2 asan-suite SUITE=tests/suites/729-origin-auth-prompt-callback.cpp`: **1/1 suite passed** under AddressSanitizer and UndefinedBehaviorSanitizer.

## What is still open

The callback applies to `load_http()` navigation loads, not page-initiated subresource loads. Prompting for proxy `407` remains out of scope; proxy credentials continue to use their separate stored-credential path. Digest challenges with non-UTF-8 charsets are out of scope. The callback is synchronous, and each navigation load makes at most one callback attempt.
