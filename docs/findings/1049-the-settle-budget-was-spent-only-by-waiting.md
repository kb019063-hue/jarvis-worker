# The settle budget was spent only by waiting

## What was wrong

A one-shot host — `litebird --render-png page.html`, the command every real
page in `tools/real_pages/` is opened with — lets a page settle before it
paints: `notify_document_loaded`, then `EventLoop::run_until_idle(16 ms)`. The
budget is the point where the page is painted whether or not its timers have
gone quiet.

`run_until_idle` charged that budget for the time it **skipped** forward to
the next timer and for nothing else. The loop was:

```
tick(now)
if (!has_pending_tasks()) break
wait = time_until_next()
if (wait == 0) continue                    // more work is due right now
if (spent + wait > budget) break           // the next timer lies beyond it
skip_time(wait)
```

`spent` is `current - start` measured on the loop's clock, real time plus
skips. When a callback takes longer than the delay it is scheduled with — a
frame that draws for 38 ms and re-arms `requestAnimationFrame` for 16 ms, which
is what Hextris does — the next frame is already due when the callback ends.
The loop took the `wait == 0` branch, skipped nothing, made no progress on its
budget, and asked again. It left through the 100,000-callback cap or the 10 s
wall limit, whichever came first, and on Hextris it was the wall limit:
**10,303.3 ms** for a page whose first frame was ready long before.

Nothing said so in the exit status; finding 1030 found the ten seconds printed
as a page load and taught the benchmark to withhold the ratio. The engine was
still unable to paint a page that never goes quiet.

## What changed

The budget is now charged before the "due right now" branch, against time
spent rather than time skipped:

```
tick(now)
if (!has_pending_tasks()) break
spent = current - start
if (spent >= budget) break                 // the budget is spent, working or waiting
wait = time_until_next()
if (wait == 0) continue
if (spent + wait > budget) break
skip_time(wait)
```

and the CLI says which limit ended the settle. A wall stop keeps its old line;
a budget spent with work still due prints "the page's callbacks were cut off
after 16 ms of virtual time with work still due (--virtual-time-budget=MS
allows more); what was painted is the frame it had reached". Both are printed
only when a callback was due at the stop, so a page with a timer five seconds
out stays silent.

## What it costs, and what it does not fix

A page whose post-load work legitimately runs longer than the budget is now cut
at the budget instead of running on: a 16 ms budget means 16 ms of settling,
where before a slow chain of zero-delay timers could run for ten seconds. That
is the change of meaning, and it is the point — the budget was documented as
time and behaved as a number of skips. Pages whose work is genuinely longer
need `--virtual-time-budget=MS` said out loud, and `--run-script` and `--run-js`
already pass 60 s.

It does not make the steady state of an animation measurable: the engine still
has no "run for N frames" mode, and a frame rate is not something this loop can
report.

## Reproduce

```
make -j2 all
python3 tools/real_pages/capture.py /tmp/real-sites
./build/litebird --render-png /tmp/hex.png --map-origin=http://bench.test=/tmp/real-sites \
    --url=http://bench.test/hex/index.html /tmp/real-sites/hex/index.html
```

prints the cut-off line and returns in **391 ms** with a title screen in
`/tmp/hex.png`; on `main` it returns after **10,399 ms** with the wall-limit
line. Three runs write the same PNG (md5 `77a32c8c…`). The suite
`tests/suites/1049-a-page-that-animates-is-painted-at-its-first-frame.cpp`
fails on `main` and passes with this change.
