# A fetch network error rejects with the engine's own string, not a TypeError

**A fetch network error rejects with the engine's own string, not a TypeError** ([phase 694](docs/phases/694-fetch-network-error-is-a-type-error.md), opened by [finding 688](docs/findings/688-the-wire-side-was-never-fuzzed.md)). The row's measurement, made by `tools/fuzz/fuzz_network.py` while Phase 688 built the fuzzer: `src/net/Fetch.cpp:1427` rejected a failed `fetch` with `JsValue::make_string(err)`, where `err` was the loader's internal `error_message` when one existed — the page saw `typeof e === 'string'`, `instanceof TypeError` false, and wording like `Malformed HTTP status line` that names engine internals and varies with the failure the server produced. The same probe measured `Response.type` as `undefined` where the WHATWG Fetch standard says `"basic"` for same-origin responses (`"cors"` for cross-origin CORS). `make_type_error_value` already existed in the same file for argument-validation rejections.

Phase 694 makes the rejection `TypeError("Network request failed")` — one message for every network failure, no internal wording — and sets `Response.type` per the standard: `basic` for same-origin, `cors` for cross-origin CORS, `opaque` for `no-cors`. `ResponseObject::type` is stored on the object and exposed as `r.type`, cloned correctly, and set at `FetchAPI::fetch` from `req_context.mode` and `resp.cross_origin`. The loader's `error_message` no longer reaches script.

The KNOWN case `fetch-garbage-rejects` in `tools/fuzz/fuzz_network.py` expected `identity: TypeError`; the FIXED gate fired on the engine's first matching run and its `known` flag is struck from `tests/fuzz/network/corpus.json`. `tests/suites/694-fetch-network-error-is-a-type-error.cpp` holds the three in-process verdicts (garbage status line rejects as `TypeError("Network request failed")` without leaking `Malformed`, truncated body the same, same-origin `200` resolves with `type === "basic"`).

## Files

`src/net/Fetch.cpp`, `include/litebird/net/Fetch.hpp`, `tests/fuzz/network/corpus.json`, `tests/suites/694-fetch-network-error-is-a-type-error.cpp`

## Described in

[`docs/phases/694-fetch-network-error-is-a-type-error.md`](docs/phases/694-fetch-network-error-is-a-type-error.md), [`docs/findings/694-fetch-network-error-is-a-type-error.md`](docs/findings/694-fetch-network-error-is-a-type-error.md), [`docs/findings/688-the-wire-side-was-never-fuzzed.md`](docs/findings/688-the-wire-side-was-never-fuzzed.md); the WHATWG Fetch standard (`fetch`, network errors, `Response` type states)

## Note

The corpus is the regression gate: any change to the fetch-rejection path that alters the `fetch-garbage-rejects` verdict fails `make fuzz-network` or the direct `ci.yml` step. The suite and the corpus move together.
