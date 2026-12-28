# Finding 1138 — The wake was the whole cost

- **Phase:** [1138 — A generator's value is a hand-over that does not sleep](../phases/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.md)
- **Task:** [A generator's value is a hand-over between two threads](../tasks/a-generators-value-is-a-hand-over-between-two-threads.md), row 995
- **Suite:** `tests/suites/1138-a-generators-value-is-a-hand-over-that-does-not-sleep.cpp`
- **Date:** 2026-12-14

## Root cause

A suspendable frame runs on a thread of its own so that it has a native stack
to park at a `yield` (`include/litebird/js/Generator.hpp`). Every value is
therefore a hand-over between two threads, and the handshake was the strictest
one there is: the side that hands the value over sets the state under `mtx`,
notifies the other condition variable, and then **parks** in its own
`wait`. Neither side ever stayed awake, so every step of a generator cost two
wakes of a thread that had gone to sleep — four `futex` calls and two
scheduler decisions.

On one core that is 8 µs a value: the woken thread runs where the sleeper was,
in its timeslice. On two idle cores the system puts the two threads on one
core each, and every wake has to bring a parked core back up: 46 to 58 µs a
value. The task's figures — 2.9 s for fifty thousand values against 0.4 s
pinned — were reproduced exactly on `main` at `284f44a`:

```js
function* g(n) { for (var i = 0; i < n; i++) yield i; }
var t = Date.now(), s = 0;
for (var x of g(50000).drop(10).take(49980)) s += x;
```

```text
build/litebird --run-script t.js page.html        2303 to 2886 ms
taskset -c 0 build/litebird --run-script t.js ...  394 to 415 ms
```

The task said the `await` side of the same machinery had never been measured.
It was worse: twenty thousand awaits of an already-settled promise took 1002
to 1122 ms unpinned and 87 ms pinned, 50 to 56 µs an await against 4.4, so
**twelve times**: a page's `await` was paying for a core wake every time.

## The fix

Both sides spin before they park, for at most about forty microseconds, and
only when the peer is on another core.

- `handover_cpu()` is `sched_getcpu()` — the kernel's record, read through the
  vDSO for a few cycles — and each side records the core it is on under
  `mtx` before it releases the lock. A side spins only if it knows the peer's
  core and it is a different one. On one core the spinner would be spending
  the other thread's time, so nothing changes there, and on a platform with no
  `sched_getcpu` the answer is "unknown" and nothing changes either.
- `handover_relax()` is `pause` on x86 and `yield` on arm: the core is told to
  give the other thread its execution units.
- `kHandoverSpins` is 4,000 turns, about 40 µs at a desktop clock — the order
  of the cost of waking a sleeping core, which is what the spin is there to
  avoid — and no more: a consumer that goes away between two steps pays it
  once.
- While a side spins it says so (`gen_spinning`, `main_spinning`), and the
  side handing the value over **skips the notify** for a thread that is
  already looking. Nothing can be lost by that: each spinner clears its flag
  *before* it takes the mutex again, and every state it waits for is written
  under that mutex, so the check before the park sees what the waker wrote
  whether or not a wake was sent. A waker that reads the flag clear still
  notifies, which is what a parked thread needs.
- `waiting` and `finished` — the two states the handshake turns on — became
  `std::atomic<bool>` so the spin can read them without the mutex. Every write
  to them is still under `mtx`; only the spin's read is not.

The first version unlocked around the spin unconditionally and left the lock
unlocked on the no-spin path; the first page that used a generator hung. The
whole of `make test` was run after the fix, and the suite below repeats two
thousand hand-overs in one page, so a hand-over that does not complete is a
failure and not a slow test.

## Bite proof

`make test` passes all 1,022 suites (1,021 on `main` and this phase's) (`deep_nesting_…`, the
frame-nesting suites and the ones that abandon a parked frame among them), and
`make js-conformance` is 1,154/1,158 both ways; the change moves time, not
answers. The numbers, three runs each on two idle cores of this sandbox
(2 vCPU), the same build directory, `main` at `284f44a` and this head:

| the program | pinned to one core | two idle cores, `main` | two idle cores, this head |
| :--- | :--- | :--- | :--- |
| 50,000 generator values (`drop(10).take(49980)`) | 394–415 → 370–401 ms | 2303–2886 ms | **240–269 ms** |
| 20,000 `await` of a settled promise | 87 → 86–87 ms | 1002–1122 ms | **40–47 ms** |
| 5,000 async-generator steps | 94 → 91–95 ms | 785–878 ms | **84–89 ms** |

Per value: 46–58 µs → 4.8–5.4 µs for a generator, 50–56 → 2.0–2.4 for an
`await`, 157–176 → 17–18 for an async-generator step. Both are now **faster on
two idle cores than pinned to one**, which is what the task asked for: the
hand-over no longer pays for a core that went to sleep, and the two threads
running at once is then a gain rather than a loss.

## What the probe found beside it

Nothing in the answers: the thirteen lines of the suite are Node v22.22.3's
line for line, and the ten the browser lane can answer are Chromium 158's too.
The suite's three promise lines cannot be asked of the browser through
`tools/selectors/select_ask.cjs`, whose door returns the page's own synchronous
string, so they are Node's alone.
