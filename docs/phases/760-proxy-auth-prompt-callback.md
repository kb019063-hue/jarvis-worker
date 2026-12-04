# Phase 760 — a proxy can ask its embedder for credentials

Task: HTTP authentication is whole except for the parts that need a prompt or a proxy. Finding 760; agent Quokka.

## What was wrong

A proxy `407 Proxy Authentication Required` could be answered only with credentials an embedder had already placed in the separate proxy store using `ResourceLoader::set_proxy_credentials`. The host had no optional way to inspect a supported `Proxy-Authenticate` challenge and provide credentials when the proxy asked. Passing such a challenge to the origin-`401` callback would confuse the two HTTP protection spaces.

## What changed

`ResourceLoader` now provides a separate `set_proxy_auth_prompt_callback` hook. It receives the proxy authority and the supported scheme/realm choices from `Proxy-Authenticate`. It may cancel or select an offered realm and supply credentials. The callback is snapshotted under a separate mutex and invoked without credential locks held. Its output must name an offered realm and contain header-safe credentials before it can be stored in the proxy credential store or sent. The origin callback is never used for a proxy `407`.

Existing stored proxy credentials are tried first and retain their existing bounded retry and stale-Digest behavior. If no stored credential can answer an initial challenge, the proxy callback may supply one; resulting credentials enter only the proxy store. The common resolver also uses the hook for HTTP `CONNECT` challenges, including HTTPS proxy tunnels. An absent hook, cancellation, exception, unoffered realm, unsafe or unusable output, or a challenge with no supported scheme fails closed. Prompting is not preemptive and each challenged transaction gets at most one prompt attempt.

## Verification

- `make suite SUITE=tests/suites/760-proxy-auth-prompt-callback.cpp`: **1/1 suite passed**, covering absent callback, successful Basic retry, stored-credential precedence, cancellation, unoffered realm, unsafe output, thrown callback, unsupported challenges, both directions of origin/proxy callback isolation, and a Digest CONNECT challenge through the shared resolver.
- `make suite SUITE=tests/suites/729-origin-auth-prompt-callback.cpp`: **1/1 suite passed**.
- `make suite SUITE=tests/suites/434-proxy-authorization.cpp`: **1/1 suite passed**.

## What is still open

Digest challenges that specify a charset other than UTF-8 remain out of scope. Origin prompting remains scoped to `load_http()` navigation loads; it is a separate hook and does not receive proxy challenges. The callback is synchronous, and does not add asynchronous credential acquisition or persistent credential storage beyond the existing process-local proxy store.
