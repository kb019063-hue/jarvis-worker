# A generator's value is a hand-over between two threads: seven times slower on an idle machine than pinned to one core

Found by the landing session on 12 December 2026 while it timed #1088 (`take`
and `drop`), on `main` at `96dec67`, `cf4d010` and `05accce` alike: no pull
request brought it.

The body of a generator runs on a thread of its own, so that it has a native
stack of its own to park at a `yield` (`include/litebird/js/Generator.hpp`:
`std::thread worker`, a mutex and two condition variables; "at any moment
either the frame's thread runs or the thread that resumed it does"). Every
value is therefore a hand-over from one thread to the other and back. When the
two threads share a core that costs about 8 microseconds a value. When the
machine has two idle cores the system puts them on one each, and every
hand-over wakes a sleeping core: 54 microseconds a value.

```js
function* g(n) { for (var i = 0; i < n; i++) yield i; }
var t = Date.now(), s = 0;
for (var x of g(50000).drop(10).take(49980)) s += x;
console.log(s + " in " + (Date.now() - t) + " ms");
```

```text
litebird --run-script t.js page.html              2,430 to 3,170 ms   (two idle cores)
taskset -c 0 litebird --run-script t.js page.html   365 to 385 ms     (one core)
the same beside a build on both cores                  about 690 ms
```

100,000 and 200,000 values take twice and four times as long in each row, so
it is a cost per value and not a start. The machine a page is read on is the
first row: idle, with more than one core. An `await` parks the same way (the
header says so: "from the `yield` or `await` it was parked at"), so every
`async` function pays it at every `await`; that was not measured here and is
the first thing to measure.

What is asked: a value of a generator, and an `await`, costs on an idle
machine what it costs pinned to one core, or less. How is the agent's: a frame
whose stack is switched in place instead of a thread (the header's own reason
for the thread is the native stack, not the parallelism: only one of the two
ever runs), or the same threads with a hand-over that does not sleep. Whatever
it is, the deep pages and the suites that park a frame inside a frame
(`t_frame_nesting`) say whether it still holds, and the three rows above,
measured again, say whether it is mended.

**Done in Phase 1138** ([phase](../phases/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.md),
[finding](../findings/1138-the-wake-was-the-whole-cost.md)): both sides of the
hand-over now spin for up to about forty microseconds before they park, and
only when `sched_getcpu()` says the peer is on another core, so a machine that
puts the two threads on one core behaves as it did; a side that is spinning
says so and the waker skips the wake it would have sent, which loses nothing
because every state is written under the mutex the spinner takes again before
it parks. `waiting` and `finished` are `std::atomic<bool>` for that read alone.
Fifty thousand generator values: 2303–2886 ms on two idle cores -> 240–269 ms,
pinned 394–415 -> 370–401 ms. Twenty thousand `await` of a settled promise,
which this row said had never been measured: 1002–1122 -> 40–47 ms (pinned 87).
Five thousand async-generator steps: 785–878 -> 84–89 ms. Both are now faster
on two idle cores than pinned to one. `make test` 1,022 suites and
`make js-conformance` 1,154/1,158 before and after; the suite is
`tests/suites/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.cpp`.

## Files

`include/litebird/js/Generator.hpp`, `src/js/Generator.cpp`, the places that
resume and park a frame in `src/js/JsEval.cpp` and `src/js/JsValue.cpp`

## Described in

The board, #219, comment 7663034292 (13 December 2026); the correction in
#1088, comment 7663441864, with the figures before and after that pull request

## Note

Until this is mended a time that involves a generator or an `await` is taken
pinned (`taskset -c 0`), on a quiet machine. Beside a build the loop above ran
four times quicker than alone, which is how it was seen: the times in the
landing session's note on #1088 could not be repeated once the machine was
quiet.

Phase 1138 ([`docs/phases/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.md`](../phases/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.md)),
finding 1138 ([`docs/findings/1138-the-wake-was-the-whole-cost.md`](../findings/1138-the-wake-was-the-whole-cost.md)).
