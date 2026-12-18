# Phase 1192: A finite page gets more settlement turns

Row `docs/tasks/a-pages-callbacks-are-cut-after-100000-without-a-word.md`,
[finding 1192](../findings/1192-the-page-callback-ceiling-cut-a-finite-chain.md).

## What was wrong

Phase 1186 fixed the zero-timeout timer floor, and `run_page_loop` already
reported when the callback ceiling or wall limit stopped settlement. The
remaining callback ceiling was 400,000. A finite chain of 500,001
`MessageChannel` turns was cut at 400,000 even though Chromium 158 completed
it: `done 500001` after 2.98 seconds. On the old engine build the same page
was cut after 400,000 callbacks in 2.94 seconds, with its last line missing.

The callback ceiling cannot simply disappear: a page that continually queues
ready work must eventually be stopped. But the loop already has an independent
real-time wall limit, so the count can allow more ordinary finite work without
removing that backstop.

## What changed

`include/litebird/js/EventLoop.hpp` now names the one-shot page settlement
ceiling, `kPageSettleCallbackLimit`, as 750,000; `src/main.cpp` uses that same
constant and reports it in `--help`. This is a measured, bounded increase from
400,000, not a removal of the guard. The wall-time limit remains in force, and
the existing stderr diagnostic remains the signal when queued work is still
due at a stop.

The new suite drives 500,001 ready queued callbacks through the event loop
and asserts that a finite chain finishes past the former cap. It also pins that
an explicitly capped always-ready chain remains pending, preserving the loop's
bounded-work behavior. The separate browser measurement below uses an actual
`MessageChannel` page.

## What it was measured with

A 500,001-turn `MessageChannel` page was measured in Chromium 158 using
Puppeteer `waitForFunction` on its completion marker: `done 500001` in 2.978 s.
The same page on the previous 400,000-cap engine ended in 2.942 s without the
completion marker and printed the existing callback-cutoff diagnostic. With
this phase's 750,000 cap, the engine prints `done 500001` in 3.531 s.

The endless `MessageChannel` control still stops: the engine retains its
initial `start` marker, prints `litebird: the page's callbacks were cut off
after 750000 callbacks with more still due (the count a page is given)`, and
returns in 5.271 s. This confirms the count guard still works; the independent
wall-time limit is unchanged.

Verification:

```sh
make -j2 all && make -j2 test
make -j2 suite SUITE=tests/suites/1192-finite-callback-chain-passes-the-page-settle-limit.cpp
make -j2 asan-suite SUITE=tests/suites/1192-finite-callback-chain-passes-the-page-settle-limit.cpp
```

All **1,075 engine suites** and **114 cross-origin checks** pass. The focused
suite passes in both the normal build and ASan/UBSan. The broader checks also
pass at these counts: DOM tree construction 1,973/1,973; JS 1,154/1,158; DOM
678/678; URL 1,188/1,188; XML 1,718/1,718; WPT 9,570/9,824 (254 listed);
`diff-trees` 1,500/1,500 with zero differences; `diff-xml` 3,958 agreements,
zero differences; `make fuzz` reports zero findings across its runs. The
command-line finite and endless pages were run with `build/litebird
--dump-dom`; Chromium's finite-page result was measured with its 158.0.0
packaged reference.

## What is still open

A finite page that needs more than 750,000 always-ready callbacks can still be
cut before its last line; this change does not make the callback bound
unbounded. The 10-second wall-time limit and the deterministic count are still
two different stops, with different costs. The task remains open for a
measured policy that protects finite pages beyond this ceiling without making
an endless task stream unreasonably expensive.
