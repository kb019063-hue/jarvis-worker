# A fetch network error rejects with the engine's own string, not a TypeError

A `fetch` that cannot load — a garbage status line, a truncated body, a refused redirect — rejects with a **bare string** carrying the engine's internal wording, where the standard rejects with a `TypeError` whose message is `"Network request failed"`. Measured through the CLI (`tools/fuzz/fuzz_network.py`, case `fetch-garbage-rejects`, marked `"known"` against this row): a page running `fetch('/case')` against a server that answers `GARBAGE\r\n\r\n` records `FETCH-REJECT typeof=string|isTE=false|str=Malformed HTTP status line` — the rejection is `typeof e === 'string'`, its constructor is `String`, `e instanceof TypeError` is false, and the message is the loader's internal reason, which names engine internals to the page and varies with the failure the server happened to produce. The same probe measured `Response.type` as `undefined` where the standard says `"basic"` (WHATWG Fetch, the `Response` type states) — the same rejection-and-response surface, measured in the same run, and worth fixing in the same pass.

The code is `src/net/Fetch.cpp:1427`: when `resp.network_ok` is false the promise rejects with `JsValue::make_string(err)`, where `err` is `resp.error_message` when the loader stated one and `"Network request failed"` when it did not — the internal wording wins whenever it exists. `make_type_error_value` is already in the same file (line 157) and is what the argument-validation rejections use.

**Still open:** the rejection must be `TypeError("Network request failed")` — one message for every network failure, no internal wording — and `Response.type` must read `"basic"` for same-origin responses (`"cors"` for cross-origin CORS responses, per the standard's type states). The fix is small; the work is the suite: one `TEST` per sink in `tests/suites/688-*.cpp` form asserting the rejection identity (`instanceof TypeError`, message equal to the standard's) for a garbage-status fixture and a truncated-body fixture, and `r.type` for a same-origin 200. `tools/fuzz/fuzz_network.py` carries the KNOWN gate: case `fetch-garbage-rejects` expects the identity the standard wants and reports KNOWN until the engine matches, then says the row can be struck.

## Files

`src/net/Fetch.cpp`, `tests/suites/688-fetch-network-error-is-a-type-error.cpp` (new)

## Described in

[`docs/findings/688-the-wire-side-was-never-fuzzed.md`](docs/findings/688-the-wire-side-was-never-fuzzed.md); the WHATWG Fetch standard (`fetch`, network errors, `Response` type states)

## Note

Measure with `python3 tools/fuzz/fuzz_network.py` and watch the KNOWN line change to the FIXED note. Do not leak any other internal wording through a rejection message while fixing this: the row is the message, not the identity alone.
