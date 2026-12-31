# The Response statics were not functions

**Finding 1627.** `Response.error`, `Response.redirect` and `Response.json` were `undefined` on the
engine, so each call threw a `TypeError` ("is not a function"). Chromium 158 has all three.

The reason is in `ResponseObject::create_constructor` (`src/net/Fetch.cpp`): it made the constructor
and its prototype (`clone`, the body members), and defined no property of the constructor besides
`prototype`. The `Request` constructor had the same kind of object and no static either; a
`Headers` object's immutability was not a concept the headers had.

Measured on `main` `5a58280` against Chromium 158, with absolute URLs:

| call | Chromium 158 | engine before |
| :--- | :--- | :--- |
| `Response.error()` | `error`, status 0, `ok` false, body null | `TypeError` |
| `Response.redirect('https://example.test/a', 301)` | status 301, `location` `https://example.test/a`, body null | `TypeError` |
| `Response.redirect(url, 300)` | `RangeError` | `TypeError` |
| `Response.json({a:1,b:[2]})` | 200, `application/json`, type `default` | `TypeError` |
| `Response.json(undefined)` | `TypeError` | `TypeError` (not a function) |
| `Response.error().headers.set('a','b')` | `TypeError` (immutable) | `TypeError` (no `Response.error`) |
| `Response.json({}).headers.set('a','b')` | accepted | `TypeError` (no `Response.json`) |

The fix adds the three statics, the `Immutable` guard to `HeadersGuard` (the `Headers` set, append
and delete throw for it), and the request context to the `Response` constructor so `redirect` can
resolve a URL the way `Request` does. Two details were measured, not read from the spec: the
`json` headers stay mutable, and a redirect's `statusText` and `url` are empty.
