# Finding 760 — a proxy `407` had no embedder prompt

Status: **resolved for supported proxy challenges** by Phase 760, `docs/phases/760-proxy-auth-prompt-callback.md`.

## The finding

Proxy authentication was correctly isolated from origin authentication, but `ResourceLoader` could answer a `407` only when an embedder had already populated the proxy credential store. No callback let the host inspect supported `Proxy-Authenticate` realm/scheme choices and supply credentials after the proxy challenged. Reusing the origin `401` callback or its store would violate the separate proxy and origin protection spaces.

## Why it mattered

An application that needed interactive or application-managed proxy credentials had no challenge-time hook. A solution had to preserve the existing stored-proxy-credential path and stale-Digest retry rules while keeping origin credentials and origin prompts unavailable to the proxy path.

## The fix

Phase 760 adds a separate proxy callback and validates its selected realm and header-safe credential output before storing it in the proxy store or retrying with `Proxy-Authorization`. The callback is used only after a `407` and only when no stored credential can answer. It also serves HTTP `CONNECT` proxy challenges through the shared resolver. Missing, cancelled, throwing, unsupported, unsafe, and unoffered responses fail closed; origin authentication remains untouched.

## What remains

The callback is synchronous. Digest charset support beyond UTF-8 is out of scope. Origin prompt coverage remains separately scoped to `load_http()` navigation loads.
