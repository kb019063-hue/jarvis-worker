# 1192. The page callback ceiling cut a finite chain

Row `docs/tasks/a-pages-callbacks-are-cut-after-100000-without-a-word.md`,
partly mended by [phase 1192](../phases/1192-a-finite-page-gets-more-settlement-turns.md).

## What was wrong

After Phase 1186, one-shot settlement allowed 400,000 callbacks before
painting and said on standard error when the callback ceiling stopped it. A
finite chain of 500,001 `MessageChannel` turns therefore ended without its
completion marker, while Chromium 158 completed the same chain. The count was
still necessary to bound pages that perpetually queue ready work, but it cut
this finite page first.

## What changed

The one-shot page-settlement limit is now a named shared constant,
`kPageSettleCallbackLimit`, set to 750,000 and used by `src/main.cpp`. The
existing wall-time limit and callback-cutoff diagnostic are unchanged. The
finite chain now completes; an endless control still stops at the higher count
and leaves the warning visible.

## What it was measured with

- Chromium 158.0.0, Puppeteer `waitForFunction`: 500,001 turns, `done
  500001`, 2.978 s.
- Previous 400,000-cap engine: cut at 400,000, 2.942 s, no completion marker.
- Phase 1192 engine: `done 500001`, 3.531 s.
- Endless control: stopped at 750,000 callbacks, warning printed, 5.271 s.
- `make -j2 suite SUITE=tests/suites/1192-finite-message-channel-chain-passes-the-settle-limit.cpp`: passed.

## What is still open

Pages that need more than 750,000 ready callbacks may still be cut before
completion. The ceiling is still an explicit tradeoff, not a browser rule.
