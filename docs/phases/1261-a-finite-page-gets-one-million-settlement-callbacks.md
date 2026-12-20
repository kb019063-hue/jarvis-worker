# Phase 1261: A finite page gets one million settlement callbacks

Row `docs/tasks/a-pages-callbacks-are-cut-after-100000-without-a-word.md`,
[finding 1261](../findings/1261-the-750000-callback-ceiling-cut-a-finite-page.md).

## What was wrong

Phase 1192 raised the page-settlement ceiling to 750,000 so a finite
500,001-turn `MessageChannel` chain could finish. A finite 800,001-turn chain
was still cut at that ceiling: the engine returned before its completion
message, although Chromium 158 completed it. The count was still needed to
stop a page that continually posts ready work, so removing the limit was not a
safe fix.

## What changed

The shared `kPageSettleCallbackLimit` is now 1,000,000. The CLI help and the
settlement comment in `src/main.cpp` say the same value and explain the
trade-off. The independent wall-time limit and the existing cutoff diagnostic
are unchanged. This is a measured increase, not a claim that every finite
chain will fit below the cap.

The new unit suite runs an 800,001-task finite chain through
`EventLoop::run_until_idle` with the shared page limit. The independent
MessageChannel fixture checks the page-settlement path against Chromium and
runs an endless chain as a bound control.

## What it was measured with

- Chromium `HeadlessChrome/158.0.8127.0` completed the 800,001-message chain
  and printed `finite channel => done 800001`.
- A saved binary of `main` at the pre-change commit stopped at 750,000
  callbacks in 3.483 s; it printed the setup line but no completion line.
- This phase's binary printed the same completion line in 3.941 s.
- The endless `MessageChannel` control stopped at the new 1,000,000-callback
  ceiling in 4.559 s, before the 10-second wall limit, with the cutoff
  diagnostic. The increased count therefore still bounds the stream without
  making it run to the wall limit in this build.
- Re-ran row 137's original 240 ms `Date.now()` poll by zero-timeout on this
  head. Chromium 158 printed `done after 62 turns`; `build/litebird --dump-dom
  --virtual-time-budget=16 /tmp/1261-row137-clock-poll.html` exited 0 in
  0.008 s, printed `done after 66 turns`, and wrote nothing to stderr. The
  focused `1186-a-zero-timeout-chain-waits-four-milliseconds-past-five-levels`
  suite passed too.
- `make -j2 all` passed.
- `make -j2 suite SUITE=tests/suites/1261-an-800001-callback-page-settles-before-the-count-limit.cpp`
  passed.
- `make -j2 test`: all 1,122 engine suites passed; the cross-origin
  Window/Location and MessageChannel suite had 114 checks and 0 failures.
- `make -j2 asan-suite SUITE=tests/suites/1261-an-800001-callback-page-settles-before-the-count-limit.cpp`:
  passed.
- `make conformance` 1973/1973; `make js-conformance` 1154/1158 (0 crashes,
  0 timeouts); `make dom-conformance` 678/678; `make url-conformance`
  1188/1188; `make xml-conformance` 1718/1718.
- `make wpt` 9570/9824, with 254 listed failures and none unlisted;
  `make diff-trees` found 0 corrected-tree differences in its four 1,500-page
  sets; `make diff-xml` found 0 differences in 4,000 documents and 3,000/3,000
  round-trips unchanged; `make fuzz` reported 0 findings.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`
  and `git diff --check` passed.
- `NODE_PATH=build/reference/node_modules LD_LIBRARY_PATH=build/reference/lib/lib node tests/dom/1261-measure-message-channel-settlement.cjs build/litebird`
  matched the finite browser result and stopped the endless control at the
  count limit.
- `WATCH_STATE=/tmp/1261-watch TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1261-message-channel setup`
  compared the MessageChannel setup control: 1 line, 0 differences from the
  browser on `main` and with this phase.

## What is still open

A finite page that needs more than 1,000,000 ready callbacks may still be
painted before its end. A hard count cannot distinguish a finite long chain
from an endless stream before it stops one; a higher cap lets more finite work
finish but also lets endless work run longer. Further changes need another
finite browser case and an endless-stream measurement. The wall-time and count
bounds remain a policy trade-off, not a completed rule.
