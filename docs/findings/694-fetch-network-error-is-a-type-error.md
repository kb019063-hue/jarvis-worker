# Finding 694 — fetch network errors rejected as a string, Response.type was undefined

Status: **resolved in Phase 694**
([`docs/phases/694-fetch-network-error-is-a-type-error.md`](../phases/694-fetch-network-error-is-a-type-error.md)).

## The finding

`fetch` that could not load — a garbage status line (`GARBAGE`), a truncated body, any loader `network_ok === false` — rejected with a bare string whose value was the loader's `error_message` when one existed: `Malformed HTTP status line`, `Truncated HTTP response body`, `Missing final HTTP response`, etc. The WHATWG Fetch standard says a network error rejects with `TypeError("Network request failed")`, one message for every failure. Through `tools/fuzz/fuzz_network.py` the page recorded `FETCH-REJECT typeof=string|isTE=false|str=Malformed HTTP status line`. The same surface measured `Response.type` as `undefined` where the standard says `"basic"` for same-origin responses (`"cors"` for CORS, per the type states). Both are the same rejection-and-response surface from Phase 688's fuzzer.

## Why it happened

`src/net/Fetch.cpp:1427` (pre-694):

```cpp
std::string err = resp.error_message.empty() ? "Network request failed" : resp.error_message;
Promise::reject(pdata, JsValue::make_string(err));
```

The internal wording wins whenever it exists, and is exposed verbatim to script. `make_type_error_value` already existed in the same file and was used for argument-validation rejections, but not for network failures. `ResponseObject` had no `type` member; `create_js_instance` never set `r.type` on the JS object, so it stayed `undefined`, and `clone()` could not preserve it. `FetchAPI::fetch` never consulted `resp.cross_origin` or `RequestMode` for a type.

## Resolution

`src/net/Fetch.cpp` / `include/litebird/net/Fetch.hpp`:

* `ResponseObject::type` added (`std::string type{"default"}`), threaded through `create_js_instance(..., type="default")`, stored, exposed as `r.type`, and forwarded by `clone()`.
* `FetchAPI::fetch` computes `response_type` at resolve time: `basic` for same-origin, otherwise `cors` for `Cors`, `opaque` for `NoCors`, `basic` otherwise, from `resp.cross_origin` and `RequestMode`.
* The network-error branch now does `Promise::reject(pdata, make_type_error_value("Network request failed"))` — no `error_message` is read.

`tests/fuzz/network/corpus.json`: case `fetch-garbage-rejects`' `known` flag struck.

`tests/suites/694-fetch-network-error-is-a-type-error.cpp`: in-process loopback mock server, `TestPage` + `EventLoop::run_until_idle`, asserting `instanceof TypeError`, message, `String(e)`, no leak, and `r.type === "basic"` for the `200`.

## Verification

`python3 tools/fuzz/fuzz_network.py --binary build/litebird` — 0 findings; `make suite SUITE=fetch_network_error_is_a_type_error` — PASSED. See phase doc for full numbers.
