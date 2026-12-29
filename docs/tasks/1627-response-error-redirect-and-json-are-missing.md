# Response.error(), Response.redirect() and Response.json() are missing

**Found while probing the Fetch API** against Chromium 158 on `main` `5a58280`. The `Response`
constructor exists, and `Response.error()`, `Response.redirect(url, status)` and
`Response.json(data, init)` do not: each throws a `TypeError` (the property is not a function),
where Chromium answers a network-error response, a redirect with a Location header, and a JSON
response.

**Still open:** the three static methods of Fetch §5.5, with the headers guard "immutable" that the
first and second answer with (a change of their headers throws a `TypeError`, as Chromium's does).

## Files

`src/net/Fetch.cpp`, `include/litebird/net/Fetch.hpp`, `src/js/JsInterpreter.cpp`, `src/js/VM.cpp`.

## Described in

Fetch §5.5 (`Response` static methods), §5.2 (`Headers` and its guards), the Fetch API of the
Living Standard.

## Note

Phase and finding are this task's pull request's number.
