# Phase 1348: EUC-JP restores the byte after a fatal error

ROADMAP.md Wave 4 row 24; [finding 1348](../findings/1348-euc-jp-lost-a-byte-restored-before-a-throw.md),
[finding 1328 item 3](../findings/1328-the-encoding-script-tests-find-five-decoder-defects.md).

## What was wrong and what changed

EUC-JP restores an ASCII byte that invalidates a multi-byte sequence before
reporting an error. The queue was local to the decoder call, so a fatal
streaming throw lost that byte. The EUC-JP decoder now reports the restored
byte separately; `TextDecoder` keeps it across the reset after a streaming
throw and consumes it once at the front of the next call. Neither unread input
nor a pending tail from the failed call survives. A non-streaming throw does
not keep the byte. Replacement mode continues to process the restored byte
within the same call.

## Verification

- `make -j2 -l1 suite SUITE=tests/suites/1348-euc-jp-restores-byte-after-fatal-stream.cpp`:
  one suite passed, including all 128 ASCII bytes, multi-byte lead forms,
  chunk boundaries, repeated errors, empty flush, replacement and one-shot
  controls.
- Before #1337 landed, `python3 tools/conformance/run_wpt.py --filter
  encoding/textdecoder-mistakes.any.js --jobs 1 --quiet`: 105/108 pass; 3
  listed failures, 0 unlisted. The EUC-JP subtest is no longer listed.
- `TRY_LOT=build/litebird tools/watch/try.sh --cases / tests/dom/1348-eucjp-recovery`:
  Chromium, 547 readings, 145 mended, 0 differing after the change and LOST 0;
  181 cases, all matching after the change. The browser trial covers fatal
  streaming/non-streaming, replacement mode, all ASCII bytes, failed and
  split sequences, unread trailing bytes and a UTF-8 control. The baseline
  used the same build with `TextCodec.cpp` and `TextEncoding.cpp` from the
  main parent linked in place of this branch's objects; the numbers were
  unchanged on the post-merge tree.

- After merging main at `1c0aa9328`, `make -j2 -l1 test`: 1,194 suites
  and 114 cross-origin checks passed. Tree construction: 1,973/1,973;
  JS: 1,201/1,203; DOM: 678/678; URL: 1,188/1,188; XML: 1,718/1,718.
- After merging main, `make -j2 -l1 wpt`: 10,129/10,384, 255 listed
  failures, 0 unlisted.
  `make -j2 -l1 diff-trees`: 6,000 corrected parse5 comparisons, no
  differences. `make -j2 -l1 diff-xml`: 0 differences across 4,000
  generated documents, 3,000/3,000 round trips (after installing `lxml`).

- `make -j2 -l1 asan-suite SUITE=tests/suites/1348-euc-jp-restores-byte-after-fatal-stream.cpp`
  passed; `make -j1 fuzz` passed, including media, network, color and Brotli.
  `check_suites.py`, `check_docs.py --base origin/main` and `check_numbers.py`
  passed.

## Still open

Other encodings' restored bytes after fatal streaming errors are outside this
slice. Finding 1328's other decoder issues were fixed separately
by #1337; the slow `encodeInto` WPT page remains open.
