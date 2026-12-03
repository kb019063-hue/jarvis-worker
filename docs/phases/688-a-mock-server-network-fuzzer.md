# Phase 688 — Fuzzing expansion: a mock-server network fuzzer

ROADMAP row 40 ("**Fuzzing expansion** — layout/render fuzzers (parser/XML ones exist) + a mock-server network fuzzer", size M) has two halves. The layout/render half already existed: `tools/fuzz/fuzz_pipeline.py` mutates pages and embedded image seeds behind a pixel cap, `tools/fuzz/fuzz_parser.py` and `tools/fuzz/fuzz_xml.py` mutate the file side, and `tools/conformance/verify_media_webgl_codecs.py` grades media with its KNOWN/FIXED gates. Nothing had ever mutated the bytes the engine reads from a **server**: the status line, the headers, the framing, the encodings, the redirects and the drips a response can be made of. `src/net/ResourceLoader.cpp` parses all of it — the same parse-hardening family finding 17 hardened on the request side — and the only network-facing tool before this phase was `tools/security/verify_https.py`, a fixed list of TLS and proxy semantics, not a fuzzer. This phase is the other half of row 40.

## What was built

### 1. `tools/fuzz/fuzz_network.py` — a mock server behind the real CLI

A loopback server on an ephemeral port (the pattern of `verify_https.py`: the real binary, `--dump-dom`, stdout/stderr/exit code as the oracle) whose responder is the case's own bytes, sent as written: no framing the engine would have to be kind about. One thread per connection, so a drip never blocks the accept loop; a part list with a per-part gap for slow-drip cases; an `SO_LINGER`-zero close for reset cases; every request the server receives is recorded.

Three surfaces are graded, because the engine reads a response three ways and they have disagreed in the past:

* **nav** — the CLI loads the hostile response as the page itself. The verdict is the exit code, the reason the CLI prints after `Error loading '<url>': `, and whether the served marker reached the dump;
* **fetch** — a served page runs `fetch('/case')` and records the resolved `Response` (status, `ok`, `type`, body) or the rejection's identity (`typeof`, `instanceof TypeError`, the string) in its title;
* **xhr** — a served page runs a synchronous `XMLHttpRequest` and records the status, the body, or the name of what `send()` threw; a `cookie` page variant also echoes `document.cookie` and a second request's status.

A case fails the run on a crash (a signal, an exit above 1), a hang (the per-case timeout), a sanitizer report, a request the server received that is not a well-formed HTTP/1.1 request (finding 17's family, checked server-side on every recorded request: token method, token header names, no control bytes, no obs-fold, within the 64 KiB cap), or a verdict that differs from the corpus's.

### 2. `tests/fuzz/network/corpus.json` — 51 curated cases, every one measured first

No case was written from what the engine was assumed to do: each fixture was served to the real binary first (probes 1–7 of the claim session), and the corpus pins what was measured, graded against what the standard says. 14 cases the standard accepts and the engine accepts — 200, 204, 304, HTTP/1.0, valid chunked, `TE` beating a declared `CL`, a declared length shorter than the bytes sent (the declared bytes are the message, RFC 9110 §6.3), `Content-Encoding: identity`, valid gzip, two identical `Content-Length` headers, a 150 ms drip, a 60 KiB pad header, an empty `Location` (the 302's own body renders), an 8 KiB URL path. 37 the standard refuses or grades, by exact reason: garbage, sub-100 and non-three-digit status lines (`Malformed HTTP status line`), an empty response (`Empty HTTP response`), a body that stops short (`Truncated HTTP response body`), disagreeing lengths (`Conflicting HTTP Content-Length headers`), `TE: compress` and a multi-token `TE` (`Unsupported HTTP Transfer-Encoding: <first token>`), bad, unterminated and overflowing chunk sizes (`Malformed or oversized HTTP chunked response body`), corrupt gzip/deflate/Brotli (`Malformed or oversized <encoding> HTTP response body`), the 64 KiB header cap (`HTTP response headers exceed 64 KiB size limit`), a redirect loop (`Too many HTTP redirects` — `MaxRedirects` is 10, so 11 requests), `Location: file://` (`Redirect to non-HTTP(S) scheme refused`), `Location` port 0 (`Invalid HTTP port`), a percent-encoded CRLF in a `Location` (followed literally, looping: no header injection), a reset before the header terminator, a URL over 64 KiB (refused before connect, zero requests), and 404/500/999 navigations.

Every case built to be malformed carries `fixture_must_be` and is checked against its own bytes before it runs — a "malformed status line" fixture whose status line parses proves nothing about malformed status lines, and the run says `FIXTURE IS WRONG` (the lesson of `verify_https.py`'s named reasons).

### 3. Controls, and the KNOWN/FIXED gate

Four negative controls run before the corpus: a planted wrong verdict, a planted wrong reason on a genuinely malformed fixture, a fixture-integrity violation, and synthetic crash/hang/sanitizer reports. A control the harness does not catch stops the run with exit 2 — the fuzzer's verdicts are only as good as its ability to fail.

A curated case whose expectation is the standard's and which the engine is known to miss carries `"known"`: a row of `AGENTS.md`. Its mismatch is reported as KNOWN and does not fail the run; when the engine starts matching, the fuzzer prints `the KNOWN case now matches the standard — strike <row>`. Four cases are KNOWN against the two rows Phase 688 opens (below).

### 4. `tests/suites/688-a-hostile-server-is-graded-by-its-own-bytes.cpp`

The same verdicts held at the loader level, in process: the suite's own loopback server (the pattern of `434-proxy-authorization.cpp`, deadlines on every accept and recv), `ResourceLoader::load_http` against each fixture, exact `error_message` assertions, the `network_ok`-without-`success` distinction for 404, and the two documented leniences pinned as measured — each with the open row or finding that says what the standard wants, so tightening them is a decision that changes the suite on purpose.

### 5. CI

One step in the build job of `.github/workflows/ci.yml`, after the Brotli step: `python3 tools/fuzz/fuzz_network.py --binary build/litebird --timeout 10` — 51 curated + 150 seeded mutations in about 45 seconds. The Makefile half of the wiring (`make fuzz-network`, `FUZZ_PARTS`, `asan-fuzz`) is an open row of its own: the Makefile is held by #565 and #689, and this pull request changes no file another open pull request holds.

## What the corpus measured

The full verdict tables are the corpus; what belongs in a finding is where the engine and the standard part company, or where the engine's own two surfaces disagreed:

* **A fetch network error rejects with a bare string** carrying the loader's internal wording (`typeof e === 'string'`, `instanceof TypeError` false, `str=Malformed HTTP status line`), where the standard rejects `TypeError("Network request failed")` with no internal wording; `Response.type` reads `undefined` where the standard says `"basic"`. Row: `docs/tasks/688-fetch-network-error-is-a-bare-string.md`.
* **An informational response is treated as the final one.** `ResourceLoader.cpp` has no 1xx handling at all: `fetch` against `100`-then-`200` resolves `status=100|ok=false`; sync XHR records `status=100`; XHR against `100`-then-close throws nothing; the navigation exits 1 with no reason. Row: `docs/tasks/688-informational-responses-are-treated-as-final.md`.
* **The empty-reason family.** Every navigation the loader refuses *without* a stated error message exits 1 printing `Error loading '<url>':` and nothing after it: statuses 999, a final 100, and — measurably — 404 and 500, where browsers render the response as an error page. Every other refusal names its reason. No row: what a 404 navigation should render is a design question, but the silence is a fact worth the corpus pinning it.
* **Lenient parses, accepted silently and identically by nav and XHR** (probe parity measured case by case): a NUL byte inside a header value, an empty header name (`: value`), an obs-fold continuation line, and a status line whose version is not HTTP/1.x (`HTTP/2 200 OK` loads like a 200). RFC 9110 §5's grammar allows none of them; the tolerant-receiver argument is recorded here rather than rowed, and the suite pins the `HTTP/2` one so tightening it is deliberate.
* **What held.** Duplicate identical `Content-Length` headers accepted while disagreeing pairs are refused; `TE` precedence over `CL`; declared-length truncation; valid drip and gzip; percent-encoded CRLF in a `Location` is *not* decoded (no header injection); port 0 and `file://` redirects refused; the URL cap (paths over 64 KiB refused before connect, 8 KiB fine); cookies stored and resent (`a=1`), CRLF injected into a `Set-Cookie` value blocked, a 100 KiB cookie dying at the 64 KiB cap; and 150 seeded mutations of five seed responses through two surfaces — no crash, no hang, no sanitizer report, no malformed request the engine sent. One cookie observation is recorded without a row: a `Set-Cookie` with an empty name (`Set-Cookie: ============`) is stored and resent (`Cookie: ===========`), where the WHATWG cookie storage says to ignore it.

## Verified

`python3 tools/fuzz/fuzz_network.py --binary build/litebird`: 51 curated + 150 mutations, **0 findings, 4 KNOWN**, controls 4/4, 42 seconds. `make -j4 suite SUITE=tests/suites/688-a-hostile-server-is-graded-by-its-own-bytes.cpp`: PASSED. `python3 tools/ci/check_suites.py`: ok, 377 suites. `python3 tools/ci/check_docs.py` and the claim/merge gates of `tools/ci/check_pr.py` per the claim protocol.

## What is deliberately not here

* **The Makefile wiring** — `make fuzz-network`, `FUZZ_PARTS`, `asan-fuzz` membership, and the sanitizer run of the corpus. Row: `docs/tasks/688-wire-fuzz-network-into-make-and-ci.md`.
* **Timing assertions on subresource loads.** A `<img>` against a `200 image/png` with junk bytes fired neither `onload` nor `onerror` before `--dump-dom` captured the title, so no corpus case grades image loads through events; the surfaces here are the three that answer deterministically.
* **A row for the lenient-parse family** (NUL values, empty names, obs-fold, `HTTP/2` status lines): recorded in this finding and pinned by the suite where it matters, but rowing a tightening is a judgement about tolerant receivers, not a measurement.
