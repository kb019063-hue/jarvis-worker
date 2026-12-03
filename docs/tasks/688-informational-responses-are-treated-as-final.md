# An informational response is treated as the final one, in fetch and sync XHR

A `1xx` response ends the load instead of preceding the final one. `ResourceLoader.cpp` has no informational handling at all (no `100`, no `Continue`, no skip loop): the status-line acceptance takes the first line as the response, and `:4525` marks every code from 100 to 599 `network_ok`, so a `100` is a valid, non-successful *final* response. Measured through the CLI (`tools/fuzz/fuzz_network.py`, three cases marked `"known"` against this row):

- `fetch('/case')` against `HTTP/1.1 100 Continue\r\n\r\n` **then** a full `200` + body resolves with `status=100|ok=false` — the standard skips the informational response and resolves the `200`;
- a synchronous `XMLHttpRequest` against the same two-part response records `status=100` — the standard ignores the `1xx` and reports the final response;
- a synchronous `XMLHttpRequest` against `100` then a closed connection records `status=100` and throws nothing — where a connection that ends without a final response is a network error and `send()` must throw;
- the CLI navigation itself against `100`-then-close exits 1 with `Error loading '<url>':` and **no reason at all** (the empty-reason family, recorded in finding 688).

The standard's half: RFC 9110 §15 — a `1xx` status code indicates an informational response, and the final response follows it; the WHATWG Fetch standard filters informational responses out of what a script sees, and XMLHttpRequest's spec does the same (a `100 Continue` does not complete the request).

**Still open:** the read loop must treat a `1xx` status line as informational — consume what it frames (a `100` without a body framing ends after its headers), keep reading, and return the final response — and fail with a stated reason when the connection ends before any final response. `tests/suites/688-a-hostile-server-is-graded-by-its-own-bytes.cpp` pins today's behaviour (`status_code == 100`, `error_message.empty()`) so the change is deliberate; the three KNOWN cases of `tools/fuzz/fuzz_network.py` (`fetch-informational-is-not-final`, `xhr-informational-is-not-final`, `xhr-informational-then-close-throws`) are the gate that says when the row can be struck, and the pinned suite block changes with them.

## Files

`src/net/ResourceLoader.cpp`, `tests/suites/688-a-hostile-server-is-graded-by-its-own-bytes.cpp`, `tests/fuzz/network/corpus.json`

## Described in

[`docs/findings/688-the-wire-side-was-never-fuzzed.md`](docs/findings/688-the-wire-side-was-never-fuzzed.md); RFC 9110 §15, the WHATWG Fetch standard, the XMLHttpRequest standard

## Note

The corpus cases use a two-part response (`parts_hex` with a drip gap of 0), so the server sends the `100`, then the final response, on one connection — the fix must not wait for the connection to end before reading the second part. Start from the status-line acceptance in `ResourceLoader.cpp` (~`:4190`) and the `network_ok`/`success` split at `:4525`.
