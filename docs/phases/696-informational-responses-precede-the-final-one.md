# Phase 696 — Informational responses precede the final one

The row `docs/tasks/688-informational-responses-are-treated-as-final.md`, opened by Phase 688's mock-server network fuzzer, measured this: `src/net/ResourceLoader.cpp` had no 1xx handling at all. The status-line acceptance took the first line as the response, `bodyless_status` even knew the 100–199 range was bodyless, and `network_ok = (code >= 100 && code <= 599)` then made a `100` a valid non-successful *final* one — so `fetch` against `100`-then-`200` resolved `status=100|ok=false`, a synchronous `XMLHttpRequest` recorded `100`, XHR against `100`-then-close threw nothing, and the CLI navigation exited 1 printing `Error loading '<url>':` with no reason after it. RFC 9110 §15 says a 1xx indicates an informational response and the final response follows it; the WHATWG Fetch and XMLHttpRequest standards skip 1xx and wait. The fuzzer's three KNOWN cases — `fetch-informational-is-not-final`, `xhr-informational-is-not-final`, `xhr-informational-then-close-throws` — expected what the standard wants and reported KNOWN until the engine matched. This phase makes them match, and the FIXED gate fired on the first run.

## What changed

### The read loop skips informational responses

All of it is in `load_http_single_hop`'s attempt loop in `src/net/ResourceLoader.cpp`:

* **The connection survives the rounds.** `HttpConnection conn` and a `conn_open` flag moved out of the attempt body: an informational round reuses the connection the 1xx arrived on, dialling and sending nothing, because the request went out with the head that was answered. `total_wire_bytes` moved out too, so the connection's 16 MiB wire cap counts the whole informational run plus the final response, not each round separately.
* **`awaiting_final` says a round is a continuation** — not the carried buffer's contents: a 1xx head can end exactly at the buffer's end with the final response still in flight, and an empty carry must not be mistaken for a fresh request. (The first cut of this made exactly that mistake: two 100s sent as separate parts resends the GET on the live connection, and the corpus caught it on the first run — see below.)
* **The informational response's framing is consumed and discarded.** A bodyless 1xx frames nothing — the bytes behind its terminator already sit in `wire_body`. A 1xx with `Content-Length` reads and drops the declared bytes; a 1xx with `Transfer-Encoding: chunked` decodes and drops the chunks (`Truncated HTTP response body` and the chunked refusal wordings as everywhere else). What is left becomes `carried_head`, the beginning of the next head on the same connection.
* **The attempt bound grew to `2 + kMaxInformationalResponses + 1`** — the two attempts stay the stale-connection retry, and up to ten informational rounds ride on top; `kMaxInformationalResponses` (10, beside the keep-alive caps) refuses the eleventh with `Too many HTTP informational responses`. A `final_response_read` flag guards the loop's exit: the guard is unreachable while the cap and the bound hold, and kept so a future edit cannot fall out of the loop with a response never read.
* **A connection that ends without a final response now says so.** After informational responses have been seen, an EOF with an empty head refuses with `Missing final HTTP response` instead of `Empty HTTP response`; before any, the wording is unchanged.
* **The header terminator is searched before the read, not after.** An informational leftover can already hold the whole next head; a server that closes after its last part would otherwise turn that complete head into `Malformed HTTP response: missing header terminator` at the first `read_some`. The search-first order is behaviour-identical for every round that starts empty, and the 64 KiB cap checks moved with it.

Per-response state (`resp.status_code`, headers, `body_part`, …) is reset by the attempt loop's existing top-of-body resets, so a skipped 1xx leaves nothing behind: no cookie, no cache entry, no auth challenge, no `requests_served` increment — the informational response is not an answer to anything.

### What the fix did not touch

`bodyless_status`, the framing parses, the body reads, the keep-alive and pooling decisions, the decoding and the commit tail all run for the final response exactly as before; the informational branch is an `if` ahead of the `bodyless_status` chain and `continue`s past all of it.

## Verified

* `python3 tools/fuzz/fuzz_network.py --binary build/litebird`: **57 curated + 150 mutations, 0 findings**, controls 4/4 — the three former KNOWN cases now match and their `known` flags are struck from `tests/fuzz/network/corpus.json` with them, and six cases were added to pin the new behaviour: `xhr-informational-coalesced` (both responses in one arrival), `xhr-informational-with-cl-body`, `xhr-informational-chunked-body`, `xhr-informational-double`, `nav-informational-cap` (eleven 100s refuse by name, one request), `nav-informational-cl-truncated`. `nav-informational-then-close` now pins its stated reason. Seeds re-run (`--seed 7 --iterations 100`): 0 findings. The remaining KNOWN is the fetch-string row of #694, correctly untouched.
* `make -j4 suite SUITE=tests/suites/688-a-hostile-server-is-graded-by-its-own-bytes.cpp`: PASSED — the suite's informational block now holds the four new behaviours (final response wins, framed 1xx body discarded, `Missing final HTTP response`, a run of 100s on one request).
* `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_rows.py`, `check_numbers.py`: pass.
* Connection pooling after an informational run, probed outside the corpus (every corpus fixture says `Connection: close`): one process, `fetch('/a')` answered `100` + a keep-alive `200`, then `fetch('/b')` — the server saw both requests on **one connection** (`conn 2: [/a, /b]`), the second answered from the pool with its body intact (`len=14`). The connection the 1xx rode on is pooled and reusable exactly as a plain `200`'s is.

## What the gate caught while this was built

The FIXED gate earned its keep twice in one session, both times against the fuzzer's own harness rather than the engine: `save_artifact` could not serialize a part-list fixture (the drip and informational cases store `parts_hex` lists — the first FIXED report crashed the artifact writer), and the residual-empty carry bug above, which the `xhr-informational-double` case caught on its first run because two 100s sent as separate parts leave the carry empty. Neither had a test before the standard's expectations moved onto the engine.
