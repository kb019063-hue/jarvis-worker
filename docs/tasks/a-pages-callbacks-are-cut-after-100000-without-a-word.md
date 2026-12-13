# A page's callbacks are cut after 100,000 without a word: a page that waits 240 ms by asking the clock in zero timeouts never gets there

Found by the landing session on 13 December 2026 while it tried #1049 (the
settle before a page is painted), on `main` at `5da8354`: no pull request
brought it. #1049 (Hobby, open) is in this loop now; its return of that day
names a road that would mend this as well.

Before a page is painted or dumped, its callbacks are run until
nothing is due (`run_page_loop` in `src/main.cpp`, which calls
`EventLoop::run_until_idle(budget, 100000, wall_limit)`). The second argument
is a count of callbacks: at 100,000 the loop stops, and nothing is said on
standard error (the 10 s limit of real time says so; this one does not). A
page that ends, but takes more turns than that, is painted before its end:

| the page (each ends; the browser has its last line 1.5 s after the load) | Chromium 158 | `main` `5da8354`, three runs |
| :--- | :--- | :--- |
| `poll-the-clock-with-zero-timeouts-for-240ms` | `done` | nothing, after 0.14 s |
| `poll-the-clock-with-zero-timeouts-for-1000ms` | `done` | nothing, after 0.13 s |
| `poll-the-clock-with-a-message-channel-for-600ms` | `done` | nothing, after 0.49 s |
| `poll-the-clock-with-a-message-channel-for-1000ms` | `done` | nothing, after 0.51 s |
| `poll-the-clock-with-post-message-to-self-for-1000ms` | `done` | nothing, after 0.67 s |
| `poll-the-clock-with-a-promise-and-a-zero-timeout-for-1000ms` | `done` | nothing, after 0.9 s |

The same pages for 100 ms (zero timeouts) and for 300 ms (a message channel)
end with `done` on `main`: the count is not reached.

Two things make the count come early here:

- **A chain of zero timeouts is not slowed down.** In a browser a timer set
  from a timer more than five deep waits at least 4 ms (HTML, the timer
  initialisation steps), so 240 ms of asking the clock is about 60 turns
  there. Here it is 100,000 turns in 0.14 s.
- **A message channel's turn costs about 5 microseconds**, so 100,000 of them
  are half a second: a page that waits longer than that this way, or does more
  than 100,000 small pieces of work one a turn, is cut.

And beside them, on the same pages: after a wait of 300 ms a timer of 5 ms is
not run (`poll-with-a-message-channel-for-300ms-then-a-5ms-timer`: `polled late` in the browser, `polled` on `main`), because
the settle's budget is charged for the real time the callbacks took. That one
is #1049's own task.

## What a mend wants

The nesting rule for timers (4 ms from the sixth level), which is the
standard's and removes most of the turns; a limit that is said on standard
error when it ends a page; and the limit itself where a page that never
yields is still stopped (the endless pages of the set: a chain of zero
timeouts, of message channel turns, of `postMessage` to itself, each after one
logged line). The 41 pages of the landing session's note 7664646009 in #1049
say whether it holds: none of the pages `main` ends may be lost.

## Files

`src/main.cpp` (`run_page_loop`), `src/js/EventLoop.cpp` (`run_until_idle`,
the timers), `include/litebird/js/EventLoop.hpp`

## Described in

#1049, comment 7664646009 (13 December 2026): the pages, how they are asked,
and the seconds
