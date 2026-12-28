# Finding 729 — a challenged origin had no credential prompt hook

Status: **resolved for `load_http()` navigation loads** by Phase 729, `docs/phases/729-origin-auth-prompt-callback.md`.

## The finding

`ResourceLoader::load_http()` retried an origin `401 Unauthorized` only when credentials had already been stored. An embedder had no optional callback through which to inspect the origin's supported challenge realms and provide credentials for a selected realm. Prompting for an origin must remain distinct from proxy `407` authentication: proxy credentials must not be exposed to the origin callback.

## Why it mattered

A host application could not implement interactive or application-managed authentication for a protected navigation, even though it owned the user-facing interface and had a place to ask for credentials. Any such hook also needed fail-closed behavior when absent, cancelled, invalid, or throwing, and could not let a callback select a realm the server had not offered.

## The fix

Phase 729 adds an optional origin-auth callback. Existing stored credentials retain precedence. After an origin `401`, the callback receives origin and supported scheme/realm metadata; it can select an offered realm and supply validated credentials. A missing callback, cancellation, exception, unsupported-only challenges, unsafe output, or an unoffered realm does not create an authorization retry. Proxy `407` is unchanged and remains isolated.

## What remains

The hook is limited to `load_http()` navigations and is synchronous, with at most one prompt attempt per load. Proxy prompting and Digest charsets other than UTF-8 remain outside this finding's scope.
