# An informational response is treated as the final one, in fetch and sync XHR

**An informational response is treated as the final one, in fetch and sync XHR** ([phase 696](docs/phases/696-informational-responses-precede-the-final-one.md), opened by [finding 688](docs/findings/688-the-wire-side-was-never-fuzzed.md)). The row's measurement, made by `tools/fuzz/fuzz_network.py` while Phase 688 built the fuzzer: `ResourceLoader.cpp` had no 1xx handling at all — the first status line was the response, and `network_ok = (code >= 100 && code <= 599)` made a `100` a valid non-successful *final* one. `fetch` against `100`-then-`200` resolved `status=100|ok=false`; a synchronous `XMLHttpRequest` recorded `100`; XHR against `100`-then-close threw nothing; the CLI navigation exited 1 printing `Error loading '<url>':` and no reason after it. RFC 9110 §15 and both script standards skip the 1xx and wait for the final response.

Phase 696 made the read loop in `load_http_single_hop` treat a `1xx` as informational: the connection stays open across the rounds (`awaiting_final` says a round is a continuation even when the carried bytes are empty — the first cut mistook an empty carry for a fresh request and resent the GET, which `xhr-informational-double` caught on its first run); the 1xx's framing is consumed and discarded (bodyless frames nothing, `Content-Length` reads and drops, chunked decodes and drops); the bytes behind it become the next head on the same connection; the header-terminator search now runs before the read, so a leftover that already holds a complete head is not lost to an EOF; the run is capped at `kMaxInformationalResponses` (10) with `Too many HTTP informational responses`, the connection's 16 MiB wire cap counting the whole run; and a connection that ends without a final response refuses with the stated reason `Missing final HTTP response`. Per-response state is reset by the attempt loop's existing top-of-body resets, so a skipped 1xx leaves no cookie, no cache entry, no auth challenge behind.

The three KNOWN cases of `tools/fuzz/fuzz_network.py` (`fetch-informational-is-not-final`, `xhr-informational-is-not-final`, `xhr-informational-then-close-throws`) expected what the standard wants; the FIXED gate fired on the engine's first matching run, their `known` flags are struck from the corpus, and six cases were added to pin the new behaviour (`xhr-informational-coalesced`, `xhr-informational-with-cl-body`, `xhr-informational-chunked-body`, `xhr-informational-double`, `nav-informational-cap`, `nav-informational-cl-truncated`), with `nav-informational-then-close` now pinning its stated reason. `tests/suites/688-a-hostile-server-is-graded-by-its-own-bytes.cpp` holds the four new behaviours at the loader level.

## Files

`src/net/ResourceLoader.cpp`, `tests/fuzz/network/corpus.json`, `tests/suites/688-a-hostile-server-is-graded-by-its-own-bytes.cpp`

## Described in

[`docs/phases/696-informational-responses-precede-the-final-one.md`](docs/phases/696-informational-responses-precede-the-final-one.md), [`docs/findings/688-the-wire-side-was-never-fuzzed.md`](docs/findings/688-the-wire-side-was-never-fuzzed.md); RFC 9110 §15, the WHATWG Fetch standard, the XMLHttpRequest standard

## Note

The corpus is the regression gate: any change to the informational path that alters a verdict there fails `make fuzz-network` (once wired) or the direct `ci.yml` step. The suite's informational block and the corpus cases move together — a future tightening or loosening of 1xx handling changes both on purpose.
