# Response.error(), Response.redirect() and Response.json() exist

**Phase 1627** adds the three static methods of `Response` (Fetch §5.5) and the headers guard that
two of them need. Before this phase the constructor was there and the statics were not: each call
threw a `TypeError`. Finding 1627 says what was measured.

The row is `docs/tasks/1627-response-error-redirect-and-json-are-missing.md`, in the open table of
AGENTS.md, struck through when this phase landed.

What changed, in four files:

- `include/litebird/net/Fetch.hpp`: `HeadersGuard::Immutable`, and `ResponseObject::create_constructor`
  takes the context a `Request` is made in (the page's base URL), since `Response.redirect`
  resolves its URL against it.
- `src/net/Fetch.cpp`:
  - `Response.error()`: type `error`, status 0, no body, immutable headers.
  - `Response.redirect(url, status = 302)`: the URL is parsed against the page first (a `TypeError`
    when it does not parse), then the status is checked (a `RangeError` unless it is 301, 302, 303,
    307 or 308); the result has a `Location` header with the serialised URL, no body, and immutable
    headers.
  - `Response.json(data, init)`: the data as the page's `JSON.stringify` writes it (a `TypeError` for
    `undefined`, a function, a symbol or a cycle, as Chromium's does), a `application/json` content
    type unless the init gave one, and the init's status and headers.
  - `Headers.set`, `append` and `delete` throw a `TypeError` for an immutable guard, after their
    name and value checks, as Fetch §5.2 orders them.
  - The init dictionary is read by one helper for the constructor and for `Response.json`.
- `src/js/JsInterpreter.cpp`, `src/js/VM.cpp`: both pass the request context to the constructor.

## Verification

- Chromium 158.0.0 and the engine agree on the 29 lines of the phase's probe
  (`.scratch-next/feat/combined.js`, not committed), all with absolute URLs: the three statics'
  results, their status, `ok`, `statusText`, `url`, `type`, body (null for the first two and a
  stream for `json`), the `Location` header, the content type with and without the init's, the
  immutable headers' throws and the `json` headers' acceptance, and the `TypeError`s and
  `RangeError` of the bad inputs.
- The suite `tests/suites/1627-response-error-redirect-and-json-are-missing.cpp` holds those 29 lines.
- `make test`: exit 0 with 1364 `PASSED` lines and no failure, the new suite among them.

## Still open

- A relative URL in `Response.redirect`. The engine resolves it against the page's base (a
  `file:` page resolves `/x` to that file's root); Chromium's probe page had no base, and its
  answer was a `TypeError`. That case needs a page with a real base, which the reference harness
  here does not load, so it is not in the suite.
- The status range of `new Response(body, { status })` and `Response.json(data, { status })`: the
  constructor does not check it today (Chromium answers a `RangeError` below 200 and above 599),
  and this phase does not change the constructor's checks.
- `new Headers(...)` and the `Headers` of a constructed `Response` keep their guard as before:
  only the headers of the three statics' responses are immutable.
