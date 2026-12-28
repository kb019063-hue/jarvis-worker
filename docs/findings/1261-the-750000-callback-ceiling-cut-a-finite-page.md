# 1261. The 750,000-callback ceiling cut a finite page

Row `docs/tasks/a-pages-callbacks-are-cut-after-100000-without-a-word.md`,
partly mended by [phase 1261](../phases/1261-a-finite-page-gets-one-million-settlement-callbacks.md).

## What was wrong

The 750,000-callback settlement ceiling fixed the finite 500,001-turn page
from Phase 1192, but it still cut a finite 800,001-message `MessageChannel`
chain before its completion marker. Chromium 158 finished the same page. An
endless chain still needed a count guard as well as the independent wall-time
limit.

## What changed

`kPageSettleCallbackLimit` increased to 1,000,000. `src/main.cpp` uses the
shared value and reports it in `--help`; the one-shot wall-time bound and its
cutoff diagnostic are unchanged. This lets the measured 800,001-message page
finish while keeping a count backstop for an endless channel.

## What it was measured with

- Chromium `HeadlessChrome/158.0.8127.0`: `finite channel => done 800001`.
- The pre-change `main` binary: stopped after 750,000 callbacks in 3.483 s,
  with no completion line.
- The phase binary: same `done 800001` in 3.941 s.
- The endless control: stopped at 1,000,000 callbacks in 4.559 s, before the
  10-second wall limit, and printed the count-cutoff diagnostic.
- Re-ran row 137's original 240 ms `Date.now()` poll by zero-timeout on this
  head. Chromium 158 printed `done after 62 turns`; `build/litebird --dump-dom
  --virtual-time-budget=16 /tmp/1261-row137-clock-poll.html` exited 0 in
  0.008 s, printed `done after 66 turns`, and wrote nothing to stderr. The
  focused `1186-a-zero-timeout-chain-waits-four-milliseconds-past-five-levels`
  suite passed too.
- `make -j2 all`: passed.
- `make -j2 suite SUITE=tests/suites/1261-an-800001-callback-page-settles-before-the-count-limit.cpp`:
  passed.
- `make -j2 test`: all 1,122 engine suites passed; the cross-origin
  Window/Location and MessageChannel suite had 114 checks and 0 failures.
- `make -j2 asan-suite SUITE=tests/suites/1261-an-800001-callback-page-settles-before-the-count-limit.cpp`:
  passed.
- `make conformance` 1973/1973; JS 1154/1158 (0 crashes/timeouts); DOM
  678/678; URL 1188/1188; XML 1718/1718; WPT 9570/9824 (254 listed, 0
  unlisted). `make diff-trees`: 0 corrected-tree differences;
  `make diff-xml`: 0 differences across 4,000 documents;
  `make fuzz`: 0 findings.
- `NODE_PATH=build/reference/node_modules LD_LIBRARY_PATH=build/reference/lib/lib node tests/dom/1261-measure-message-channel-settlement.cjs build/litebird`:
  browser and engine agree on the finite completion marker; the endless
  control hits the count ceiling.
- The `tools/watch/try.sh` setup control: 1 line, no differences from the
  reference browser on `main` or with this phase.

## What is still open

Pages requiring more than 1,000,000 ready callbacks may still be cut. Raising
the count helps longer finite pages but also lets an endless stream run
longer; the count and wall-time bounds remain a policy trade-off.
