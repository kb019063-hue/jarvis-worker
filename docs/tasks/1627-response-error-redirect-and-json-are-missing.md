# Response.error(), Response.redirect() and Response.json() are missing

**Found while probing the Fetch API** against Chromium 158 on `main` `5a58280`. The `Response`
constructor exists, and `Response.error()`, `Response.redirect(url, status)` and
`Response.json(data, init)` do not: each throws a `TypeError` (the property is not a function),
where Chromium answers a network-error response, a redirect with a Location header, and a JSON
response.

**Done in Phase 1627** ([phase](../phases/1627-response-error-redirect-and-json-answer-what-the-browser-does.md),
[finding](../findings/1627-response-statics-were-not-functions.md)): the three statics, and the
immutable headers of the first two (a change throws a `TypeError`, as Chromium's does). What stays
open is named in the phase: a relative URL in `Response.redirect` needs a page with a base, and the
status range of the constructor's own `status`.

## Files

`src/net/Fetch.cpp`, `include/litebird/net/Fetch.hpp`, `src/js/JsInterpreter.cpp`, `src/js/VM.cpp`.

## Described in

Fetch §5.5 (`Response` static methods), §5.2 (`Headers` and its guards), the Fetch API of the
Living Standard.

## Note

Phase and finding are this task's pull request's number.
