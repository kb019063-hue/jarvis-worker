# Finding 1548: the names pay for the frame they save

## The mechanism

A pooled call frame carries two things into its next call: an empty-shaped
binding vector with the *names* kept and the values dropped, and the
`FunctionNode` that shaped it. The names are what let `frame_reusable`
recognise the frame as the same function's (`m_bindings.size() ==
m_frame_slot_count` holds only while the shape is intact) and let the
binder overwrite each slot in place — a flag-ful struct write per slot,
no string copy, no `has_own` walk per `var`. Drop the names and every one
of those steps comes back, per call, forever.

Phase 1459 made the names look idle: name lookup now goes by slot hint and
never reads the vector's names on a hot path. But idle in the read path is
not idle in the build path — the names are the frame's shape, and the shape
is what the next call buys. The bound (names dropped at release, so the
gate can never match) prices the buy-back: `call` 0.85×/0.86×,
`recursion` 0.84×/0.85×, `method` 0.94×, two runs each way — roughly the
whole of what Phase 1206's kept frames won, still won, three phases later.

That is the finding's lesson, and the reason it is recorded as a number
rather than a tidy-up: a piece of state can look obsolete to every reader
added since it was written and still be load-bearing for the one writer
that runs before them. The pool's names are read by the *gate* and the
*binder*, not by the evaluator — and the gate and the binder run on every
call.

## What a suite can and cannot see

Nothing here changes an answer, so no suite is added: the machinery's
observable behaviour (values dropped so nothing pins, the gate refusing a
changed shape, the binder re-checking every name it writes,
`frame_done` normalising) is exactly what
`tests/suites/1206-kept-frames-keep-their-names.cpp` pins with its
mutation ledger. The instrument for this finding is the bench, because the
thing measured is a cost, not a behaviour; the one way this could break —
a future change dropping or truncating the kept names — shows up as a
`call` regression long before it shows up as a wrong answer.

## Why ④ retires as "kept"

The row's four costs close as: ① taken (slot hints, 1.05× total), ②
retired (whole stack ≤1–3%), ③ taken down to a guarded canvas check
(1.01–1.02×), ④ measured and deliberately kept (dropping it costs
0.85× `call`). None of the four is any longer an *unexamined* cost; the
remaining distance to Node on `call` lives in the call machinery itself
and in the bytecode VM the roadmap defers to.

## Files

`include/litebird/js/JsInterpreter.hpp` (unlisted-by-experiment only;
unchanged in this phase), `tests/suites/1206-kept-frames-keep-their-names.cpp`
(read; unchanged)
