# formData() reads a body back

**Phase 1513** takes the one item row 42 leaves open
(`docs/tasks/formdata-bodies-reach-the-wire-as-multipart-form-data-since.md`):
"`formData()` of a `Request` or `Response`, which wants a `multipart/form-data`
reader". The engine had the writer — Phase 488's serializer, one boundary per
body — and no reader: `Response.prototype.formData` was `undefined`, so a
script that read a body back could not, and the round trip a service worker or
an upload test wants (`send a FormData`, `read it at the other end`) had no
second half.

## What was wrong

`define_body_members` in `src/net/Fetch.cpp` gives the Body mixin to `Request`
and `Response`: `text`, `json`, `blob`, `arrayBuffer`, `bytes`, `body`,
`bodyUsed`. `formData` was not among them. Nothing parsed a
`multipart/form-data` body anywhere in the engine — the two `multipart` hits in
`src/net/` are content-type *checks* in the request path.

The browser reads two kinds of body, and both are Chromium's
`Body::formData` (`third_party/blink/renderer/core/fetch/body.cc`): by the
content type's MIME type, `multipart/form-data` (through
`FetchDataLoaderAsFormData` and `MultipartParser`) and
`application/x-www-form-urlencoded` (through `URLSearchParams`), and nothing
else — an unsupported type is a network failure, and a multipart body with no
boundary *or* no body at all is `Invalid MIME type`.

## What changed

- `src/js/DomFormBindings.cpp` — the reader, beside the serializer it mirrors:
  a part-header parser (a folded line joins the one above it; a line that is
  not well-formed UTF-8 is a header the browser drops), a `Content-Disposition`
  parser that respects quotes (so `name="a;b"` is one name) and compares the
  disposition type case-sensitively to `form-data`, and Chromium's multipart
  state machine — preamble, transport padding after a boundary, CRLF endings,
  part data up to `CR LF -- boundary`, a close delimiter that needs no CRLF
  after it, an epilogue ignored. A part with a `filename` is a `File`; a part
  without one is text decoded as UTF-8 *strictly* — a byte that is not UTF-8
  fails the whole body rather than becoming U+FFFD, and a byte order mark is
  kept as the character it is. `form_data_from_body` answers with the FormData
  or with the sentence the browser rejects with.
- `src/js/DomFileBindings.cpp` — `make_file_from_part`: a `File` whose type is
  the part's `Content-Type` as written (`TEXT/PLAIN` stays upper case,
  `text / plain` keeps its spaces, and it is empty only when it holds a
  character outside printable ASCII), where a File a script constructs
  lower-cases its own type.
- `src/net/Fetch.cpp` — `formData` in the Body mixin, beside `text()` and
  `blob()`: the body's content type, the body read whole, and a `TypeError`
  with that sentence when it does not parse.
- `include/litebird/js/DomBindings.hpp` — the two declarations.

A body already read keeps the sentence every other Body member already
answered (`Body is unusable: Body has already been read.`), where Chromium
says `body stream already read`; that is one wording difference in the whole
probe and is recorded in the finding rather than changed here.

## How it was verified

Against `build/reference` (Chromium 158.0.0), five probes of 132 lines in all:
each is a page of bodies and one script that reads every one back and prints a
line per case, run in the browser (a puppeteer page that records the console
until the script's last line) and in the engine
(`./build/litebird --run-script SCRIPT.js PAGE.html`) — the same script text in
both, so the two outputs are compared line for line:

| probe | lines | identical | differ |
| --- | --- | --- | --- |
| the shapes a body has (40) | 40 | 39 | 1 (`body-used`, below) |
| headers, urlencoded, no-body (32) | 32 | 32 | 0 |
| bytes a text part may not have (25) | 25 | 25 | 0 |
| disposition and header edges (20) | 20 | 20 | 0 |
| streams, blobs, 200 parts, 1000 pairs (15) | 15 | 15 | 0 |

The one line that differs is the sentence for a body read twice, which is the
engine's for all five Body members and predates this pull request.

- `make suite SUITE=tests/suites/1513-formdata-reads-a-body-back.cpp`:
  `1 suite(s) passed` — 58 recorded Chromium answers. Red first: with the four
  source files reverted the same run aborts on the line count, because the
  script's chain stops at the first `formData` that is not there; restored, it
  passes.
- `make -j2 test`: all 1,341 suites passed, plus the 114 cross-origin checks.
- `python3 tools/ci/check_suites.py`: `ok`.
- `python3 tools/ci/check_docs.py --base origin/main`: `0 failure(s)`.
- `make wpt`: **19,685 of 20,800 subtests pass in 507 files, 1,115 fail as
  listed, 0 fail and are not listed** — 73 rows of
  `tests/wpt/expected-failures.txt` went with it, since they were waiting for
  this reader and now pass: the 3 of `fetch/api/response`
  (`response-error-from-stream.any.js`'s `ReadableStream start()` and `pull()`
  errors propagating to `Response.formData()`, and
  `response-stream-bad-chunk.any.js`'s non-`Uint8Array` chunk) and the 70 of
  `url/urlencoded-parser.any.js` (35 inputs, each read through a `Request` and
  a `Response`), all listed as `no-body-form-data`. The corpus and the floor
  are `main`'s at the merge (19,612 and 20,800 in 507 files at the pin of
  28 December); `WPT_FLOOR` and the ledger move from 19,612 to 19,685 with
  this measurement.

## What is still open

- Row 42's other item stands: the loader's own streaming, since a body is sent
  and received whole and the stream is over the finished bytes. `formData()`
  reads that whole body, so it inherits the limit rather than adding to it.
- The `body stream already read` wording above, shared with `text()`, `json()`,
  `blob()`, `arrayBuffer()` and `bytes()` — a change for all six at once, which
  is its own row.
- `Request.formData()` on a request the engine itself serialised is measured
  (the round trip is one of the 58 answers); a body the *network* delivered —
  a real upload echoed by a server — is not, because the corpus is a page.
