# Phase 694 — fetch network errors reject as TypeError, Response.type is basic/cors

Task: [A fetch network error rejects with the engine's own string, not a TypeError](../tasks/688-fetch-network-error-is-a-bare-string.md).
Finding 694.

## 1. What was wrong

`fetch` against a hostile server that answered `GARBAGE\r\n\r\n` (or a truncated body, or any loader refusal) rejected its promise with a bare string: `src/net/Fetch.cpp:1427` built `err` as `resp.error_message` when the loader stated one and `"Network request failed"` otherwise, then `Promise::reject(pdata, JsValue::make_string(err))`. The page measured `typeof e === 'string'`, `e instanceof TypeError` false, and `String(e)` equal to the loader's internal wording — `Malformed HTTP status line`, `Truncated HTTP response body`, `Missing final HTTP response`, etc. — which both leaks engine internals and varies with the failure. The WHATWG Fetch standard rejects every network error with `TypeError("Network request failed")`, one message for every failure.

The same surface measured `Response.type` as `undefined`. The standard defines the type states `basic` (same-origin), `cors` (cross-origin CORS), `opaque` (`no-cors`), etc., and a same-origin `200` must expose `r.type === "basic"`. `ResponseObject` had no `type` member and never set the property on the JS `Response` instance; `clone()` could not preserve it.

`tools/fuzz/fuzz_network.py` proved it through the real CLI: case `fetch-garbage-rejects` served `GARBAGE` and recorded `FETCH-REJECT typeof=string|isTE=false|str=Malformed HTTP status line`, marked `known` against the row. `make_type_error_value` already existed in `Fetch.cpp` for argument-validation rejections.

## 2. What changed

All of it is in `src/net/Fetch.cpp` and `include/litebird/net/Fetch.hpp`:

* **`ResponseObject::type` stored and exposed.** Added `std::string type{"default"}` to `ResponseObject`, threaded through `create_js_instance(..., type="default")` as a parameter, stored on `self->type`, set on the JS object as `inst.set_property("type", JsValue::make_string(self->type))`, and preserved by `clone()` (`self->type` forwarded). Default remains `"default"` for constructor paths that do not specify a type.
* **`FetchAPI::fetch` computes the type state.** At resolve time, after filtering visible headers, `response_type` is `basic` for same-origin (`resp.cross_origin` false) and, when cross-origin, `cors` for `RequestMode::Cors`, `opaque` for `NoCors`, `basic` otherwise — matching the standard's type states and the existing `cross_origin` taint from `ResourceLoader`.
* **Network failures reject as `TypeError`.** The `else` branch now does `Promise::reject(pdata, make_type_error_value("Network request failed"))` — no `error_message` is read, no internal wording reaches script. `make_type_error_value` is the same helper the fetch argument checks use.

## Verified

* `python3 tools/fuzz/fuzz_network.py --binary build/litebird --timeout 10`: **57 curated + 150 mutations, 0 findings**, controls 4/4 — the former KNOWN case `fetch-garbage-rejects` now matches `identity: TypeError` and its `known` flag is struck from `tests/fuzz/network/corpus.json`. The remaining informational KNOWNs are untouched.
* `make suite SUITE=fetch_network_error_is_a_type_error`: **PASSED** — the suite drives the real `ResourceLoader`/`fetch` path against a loopback mock server (garbage status line, truncated `Content-Length:14` body, same-origin `200` with `NETFUZZ-MARKER`), pumping `EventLoop::run_until_idle` until the promise settles. It asserts `instanceof TypeError`, `name === "TypeError"`, `message === "Network request failed"`, `typeof e === "object"`, `String(e) === "TypeError: Network request failed"`, no leak of `Malformed`/`Truncated`/`GARBAGE`, and `r.type === "basic"` plus `status/ok/text` for the `200`.
* `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_rows.py`: pass (the new suite is named `694-…` after this PR's number, as `#688` is the finding that opened the row).

## What the gate caught while this was built

The FIXED gate earned its keep on the first run after the `make_type_error_value` edit: `fetch-garbage-rejects` stopped reporting `KNOWN` and reported `the KNOWN case now matches the standard — strike …` as a finding, which failed `Build & unit tests` (run 47165312616) until the corpus `known` was struck. The build that had the old `ResourceLoader` informational handling behind it also rebased cleanly onto `origin/main`'s `load_http_single_hop` informational loop (Phase 696) — the fetch `type`/`TypeError` logic is orthogonal to the 1xx connection-survival logic.
