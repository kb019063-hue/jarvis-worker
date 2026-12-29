# The Headers object, by the tests browsers share

**Phase 1635** vendors `fetch/api/headers` — the fourteen files WPT gives the
Headers object — runs them with the tests' own harness, and fixes the four rules
they found missing. It is ROADMAP.md row 37's work ("WPT everywhere"), the same
lane Phases 1328, 1440, 1457 and 1525 worked, and it is against ROADMAP.md row
4 as well: every request and response in the engine goes through this object.

## What the family measured

At the pin (`9af3c02fff5c`, 28 December 2026) the fourteen files are 274
subtests. Before this phase the engine passed **124 of them**. What it failed
was the object itself:

| # | What the tests asked | What the engine did |
| :--- | :--- | :--- |
| 1 | A Headers holds a **list**; `set-cookie` keeps one entry per value | one combined string per name, and `set-cookie` silently dropped |
| 2 | `getSetCookie()` | did not exist |
| 3 | `keys`/`values`/`entries`/`@@iterator` return **iterators**, with the standard's counter over a list recomputed every step | returned arrays, and there was no `@@iterator` |
| 4 | the iterator's prototype has `next` (enumerable) and %IteratorPrototype% for its own | nothing |
| 5 | the Web IDL conversions: `null` and `1` are not a `HeadersInit`, a pair is exactly two long, a code unit above 0xFF is not a ByteString, and a value is **trimmed before it is checked** | accepted `null`, read `.length` off anything, and refused `"\rtrace"` as an invalid value instead of normalising it to `trace` and then dropping it as a forbidden method |
| 6 | the record conversion's order is `[[OwnPropertyKeys]]`, then per key `[[GetOwnProperty]]`, then `[[Get]]` | one pass over the property table, no traps in that order |
| 7 | a response's own headers refuse `set-cookie`; a request's refuse the forbidden names, including `Available-Dictionary` and `Dictionary-ID` | `set-cookie` was dropped for every guard, and those two names were not forbidden |

## What changed

- **`include/litebird/net/Fetch.hpp`, `src/net/Fetch.cpp`** — `HeadersObject`
  holds `std::vector<std::pair<std::string, std::string>> list` instead of an
  `unordered_map`: the header list of Fetch §2.2.2, one entry per append.
  `to_map()`/`assign_from_map()` are the combined view the network layer wants
  and the reverse for a cache entry or a worker's message, so `CacheStorage.cpp`
  and `ServiceWorker.cpp` changed three lines each and nothing else.
- The Headers instance now answers `get`, `getSetCookie`, `has`, `set`,
  `append`, `delete`, `keys`, `values`, `entries`, `@@iterator` and `forEach`
  from the standard's algorithms: ByteString conversion both ways (so a value
  is bytes, and `U+00A0` survives a round trip), trimming before validation,
  `HeadersGuard::Response` with the forbidden response-header name, and the two
  forbidden request names the compression-dictionary tests ask for.
- The iterator is `js_make_iterator` over a step that recomputes
  `sorted_combined()` — names sorted, values joined with ", ", `set-cookie`
  apart — with a counter that only goes up. That is why a header deleted before
  its turn is skipped, one deleted after its turn makes the next pair slip by,
  and one appended lands where its name sorts and can be walked twice.
- The Headers iterator prototype is built per realm, with `next` enumerable, and
  rooted through the constructor's captured payload: the map that hands protos
  out holds raw pointers, and a realm's address can be handed to its successor.
- **`tools/conformance/run_wpt.py`** — a `.any.js` page now defines
  `self.GLOBAL` as wptrunner does. Two of the family's files ask
  `self.GLOBAL.isWorker()` before they run anything, and they stopped at the
  harness without it. The same shim took `url/historical.any.js` off the
  failure list: its 8 subtests pass.
- **`tests/suites/1635-headers-object.cpp`** — 31 answers recorded from Node
  v22.22.3 (undici passes the same tests), 29 of them Node's to the letter; the
  two that differ are the wording of one refusal, and the file says so. The
  guards are *not* in that suite because undici applies none; the vendored
  family is the oracle for those, and the engine answers it.

## How it was verified

- **`make wpt` on the merged tree: 20,080 of 21,117 subtests in 527 files, 1,037
  listed, 0 unlisted.** Written first as 19,952 of 21,080 in 521 files on main
  `6a524ddb8`, re-measured as 20,045 of 21,080 after the merge that kept main's
  `Immutable` guard, and measured again at this head once the lot of seven landed
  on main (`dom/abort` ahead of this family, 128 commits). The family reads **210
  of 274 with 64 listed**: 33 `needs-server` and 31 `no-xmlhttprequest`, in the
  three files that fetch a URL or open an `XMLHttpRequest` — this runner serves no
  HTTP and has no XHR. `WPT_FLOOR` and the ledger moved 19,863 → 20,080, and the
  rows main's `dom/abort` family added are still there beside this family's 64.
- `tests/suites/1635-headers-object.cpp`: **31 cases pass**, and the subject of
  the suite did not exist before it (no `getSetCookie`, no iterators).
- `make -j2 test`: the suites this change touches pass — the Streams API's leak
  check (`streams that are over leave no cell`) caught a cycle the first draft
  had (a `forEach` closure holding the object it was a property of), and the
  WebSocket and worker suites that failed in a long run under this sandbox's
  4 GB pass one at a time.
- `check_numbers.py`, `check_docs.py --base origin/main`, `check_suites.py`: no
  failures.

## What is still open

- An **HTTP server** for the runner. 33 of the 64 listed rows are a test
  fetching a URL; a loopback server that serves `tests/wpt` would take those,
  and `headers-no-cors`'s `Loading data…` with them.
- `XMLHttpRequest` for the other 31. The engine has `fetch` and no XHR, and
  these subtests ask both the same question.
- `Headers` methods are own properties of the instance, not of a prototype: no
  test here reads them there, and moving them is its own change.
