# Phase 1138 — A generator's value is a hand-over that does not sleep

- **Finding:** [1138 — The wake was the whole cost](../findings/1138-the-wake-was-the-whole-cost.md)
- **Task:** [A generator's value is a hand-over between two threads](../tasks/a-generators-value-is-a-hand-over-between-two-threads.md) (row 995)
- **Suite:** `tests/suites/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.cpp`
- **Pull request:** `#1138`
- **Date:** 2026-12-14

## What was asked

The row, found by the landing session on 12 December 2026 while it timed #1088
(`take` and `drop`): a value of a generator costs seven times more on an idle
machine than pinned to one core, and an `await` parks the same way and had not
been measured. What was asked: a value of a generator, and an `await`, costs on
an idle machine what it costs pinned to one core, or less. How was the agent's,
and the header offered two ways — a frame whose stack is switched in place
instead of a thread, or the same threads with a hand-over that does not sleep.
This phase takes the second.

## What changed (`include/litebird/js/Generator.hpp`)

1. **Both sides spin before they park.** `yield_to_main()` on the frame's
   thread and `resume()` on the resumer's set the state under `mtx`, send the
   wake, and then, instead of parking at once, look at the one thing they are
   waiting for for up to `kHandoverSpins` turns of `handover_relax()`
   (`pause` on x86, `yield` on arm) before they take the condvar's park. The
   spin is about 40 µs, the order of the cost of a wake.
2. **Only when the peer is on another core.** `handover_cpu()` is
   `sched_getcpu()`, read for a few cycles through the vDSO, and each side
   records its core under `mtx` before releasing the lock. A side whose peer is
   on the same core — or whose peer's core is not known, which is every
   platform without `sched_getcpu` — goes straight to the park it used before,
   because there the spin would be spending the other thread's time.
3. **The wake of a thread that is already looking is skipped.** Each spinning
   side says so (`gen_spinning`, `main_spinning`), set under `mtx` before the
   lock is released and cleared before it is taken again, and the side handing
   the value over notifies only if the other one is not spinning. That cannot
   lose a wake: the spinner clears its flag before it takes the mutex, and the
   state it waits for is written under that mutex, so the check it makes just
   before parking sees it — and a thread that is really parked has its flag
   clear and is notified.
4. **Two states became atomic.** `waiting` and `finished`, the states the
   handshake turns on, are `std::atomic<bool>` so the spin can read them
   without the mutex. Every write to them stays under `mtx`.

What did not change: the thread, the strictness of the handshake (only one of
the two ever runs), the close sites, the nesting bound, and the answers.

## Oracle

`tests/suites/1138-…cpp` holds thirteen lines. They are Node v22.22.3's line for
line, and the ten a browser can answer are Chromium 158's too: the same program
printed them through `node`, through `tools/watch/chrome.sh` and through
`build/litebird`, and the three outputs were identical before the suite was
written. The three promise lines are the browser lane's own limit: its door
(`tools/selectors/select_ask.cjs`) returns the page's synchronous string, so a
reaction that runs on the microtask queue cannot be asked of it.

What the lines hold: `next()` with values sent in, `for…of` over twenty
thousand values, a `break` that runs the `finally`, `throw` into a suspension,
`return()`, `yield*` three levels deep with a value handed back up, a hundred
generators parked inside one another, two generators interleaved step by step,
an exception raised after a resume, the object's tag, an async function whose
five awaits and their microtasks come out in order, an async generator consumed
by `for await`, five hundred awaits of `Promise.resolve`, and two thousand
hand-overs in one page — which is also what makes a hand-over that does not
complete a failure rather than a slow test.

```text
make test                      1022 engine test suites (1,021 on main + this one), all passed; cross-origin suite 114 checks, 0 failures
make suite (this one)          passed
make -j2 asan-suite (this one) passed (ASan + UBSan)
make js-conformance            1,154/1,158 before and after
make dom-conformance           unchanged
node /tmp/probe/hs.js          the thirteen lines, identical to the engine
tools/watch/chrome.sh … hs2.js the ten synchronous lines, identical to both
```

test262 was not run: the sandbox has no checkout of it, and a change in time
rather than in answers cannot move it.

## The numbers

Three runs each, two idle cores of this sandbox, one build directory, `main` at
`284f44a` and this head:

| the program | pinned | `main`, two idle cores | this head |
| :--- | :--- | :--- | :--- |
| 50,000 generator values | 394–415 → 370–401 ms | 2303–2886 ms | **240–269 ms** |
| 20,000 `await` of a settled promise | 87 → 86–87 ms | 1002–1122 ms | **40–47 ms** |
| 5,000 async-generator steps | 94 → 91–95 ms | 785–878 ms | **84–89 ms** |

## What is still open

Nothing from this row. The header's other way — a frame that switches its stack
in place instead of owning a thread — remains open as an idea, not as a task:
the row asked for the cost, and the cost is now below the pinned figure.
`SharedArrayBuffer` and `BigInt` are other rows.

## Files

`include/litebird/js/Generator.hpp`,
`tests/suites/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.cpp`,
`docs/tasks/a-generators-value-is-a-hand-over-between-two-threads.md`, `AGENTS.md`
