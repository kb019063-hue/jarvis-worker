# 1186. The 4 ms floor of the timer nesting rule was a cost of the turn, and the settle's budget charged it

Row `docs/tasks/a-pages-callbacks-are-cut-after-100000-without-a-word.md`,
mended by [phase 1186](../phases/1186-a-zero-timeout-chain-waits-four-milliseconds-past-five-levels.md).
It is one defect with two faces, and it is the reason the task's road was not
taken before.

## What was wrong

**The nesting level was missing altogether**, so a chain of zero timeouts was
a microsecond a turn and a page that waited 240 ms by asking the clock never
got there: 100,000 turns, 0.14 s, the loop's count of callbacks, and the page
painted with `done` unwritten. Chromium 158 answers `done`; HTML's timer
initialisation steps make that chain wait 4 ms a turn once five timers have
set timers, which is 60 turns.

**And the floor, put in alone, spends the settle's budget.** Before a page is
painted, `run_page_loop` calls `EventLoop::run_until_idle(budget, 100000,
wall_limit)`, and the budget is the skipped time a page may ask for before it
is painted: the rule of
[finding 1049](../phases/1049-a-page-that-animates-is-painted-at-its-first-frame.md),
that a page whose callbacks are always due is painted when the time they asked
for is spent. A zero-timeout chain asks for 0 ms a turn -- a hundred of them
are 0.4 ms in a browser, and the browser paints the chain's last line -- but
each turn now skipped 4 ms of the loop's clock, so the same chain spent 400 ms
of a 16 ms budget and the frame came first. Measured on `/tmp/poll.html` with
the floor and nothing else changed, `--dump-dom` at a budget of 300 printed no
`done` at all: the set of pages that 1049 mends went the other way.

So the two rules meet head on: the clock cannot move without the floor, and the
budget must not be spent by it.

## What the answer turned out to be

The floor's 4 ms is not a wait the page asked for. It is the browser slowing
its own turn down, and the settle's budget counts what the page asked for --
which is why a browser paints a chain of a hundred zero timeouts in 0.4 ms and
a poll of 1,000 ms in 250 turns. So the time the floor adds is skipped, but it
is not charged:

- `TimerTask::nesting_floor` says which timers had their delay raised;
- `EventLoop::next_wait_is_uncharged()` answers whether the wait about to be
  skipped is one of those and nothing else is due -- no microtask, no task, no
  zero-delay or already-due timer, which is what keeps a chain that is *not*
  floored (a message channel's turn, a promise's) charged as before;
- `run_until_idle` counts that time in `uncharged_skipped` and leaves the
  budget alone.

Everything else follows: a page's turns against the budget are its own turns,
1049's rule holds unchanged (`tests/suites/1049-…cpp` passes untouched), and
the count of callbacks is what ends a page that never yields.

## What it was measured with

`tests/suites/1186-a-zero-timeout-chain-waits-four-milliseconds-past-five-levels.cpp`,
three blocks: five free turns and then 4 ms at the sixth level, tick by tick,
with the seventh turn still running at a budget of 0; a 100 ms timer that is
still charged, so the budget still stops it; an interval whose repetitions
raise its level, 100 repetitions against a 5 ms budget and a clock that moved
about 385 ms.

```
make -j2 suite SUITE=tests/suites/1186-a-zero-timeout-chain-waits-four-milliseconds-past-five-levels.cpp
  -> 1 suite(s) passed
make -j2 suite SUITE=tests/suites/1049-a-page-that-animates-is-painted-at-its-first-frame.cpp
  -> 1 suite(s) passed
```

And the 41 pages of #1049's note 7664646009, asked with its own `ask.py` and
one run each: 20 clock polls `done`, 11 count pages `done N`, 4 turns-of-work
pages `done N`, `polled late` for the 300 ms poll that ends with a 5 ms timer,
5 endless pages stopped with their lines. None lost (the phase file has the
table and the seconds).

## What is still open

The count of callbacks, 400,000, is the only bound left on turns that the
floor does not slow -- a message-channel poll of about 2 s or more, or more
than 400,000 small pieces of work one a turn, is still cut, with the line that
says so. The task keeps that trade deliberately.
