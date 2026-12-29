# Phase 1548: the pooled frames' kept names are measured

## What was wrong

`docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md`
listed, last of the four after Phase 1520: *"the pool keeps holding frames
whose names only save their re-construction, not their lookup."* The row
suggested the kept names had outlived their purpose once Phase 1459's slot
hints took name lookup off the walk. This phase measured whether they had.

## What the measurement found

The bound is the pre-Phase-1206 behaviour: `clear_for_pool` dropping the
bindings wholesale (names and all) instead of keeping the names and dropping
only the values. With names gone, `frame_reusable`'s
`m_bindings.size() == m_frame_slot_count` can never match, so every call
rebuilds its frame through the binder's fresh path — exactly the
reconstruction Phase 1206 removed. The mutant is unsound as a design
(it re-opens the cost 1206 closed) and was never committed; it only prices
what keeping the names saves, against the pre-change binary, 31-rep focused
batches, two runs:

```
python3 tools/bench/bench_js_core.py build/litebird --baseline build/litebird-main \
    --only call recursion method --reps 31 --no-reference
```

- `call` **0.85×/0.86×** (543.6 → 641.9 ms; 546.5 → 638.2 ms),
- `recursion` **0.84×/0.85×**,
- `method` **0.94×**,
- `loop` 0.99× and the top-level cases unchanged, as expected: the bound
  touches only call frames.

So the row's suspicion was half right and half backwards. The "not their
lookup" half is true — since Phase 1459 nothing reads a frame binding by
name on the hot paths, and the hints validate by owner and slot. But the
re-construction the names save is not a leftover to tidy: it is worth
**~15% of the `call` case and ~16% of `recursion`**, more than the slot
hints themselves returned. The names' remaining job — letting the next call
of the same function overwrite its slots in place through the binder,
instead of re-constructing every binding — is the larger half of what the
pooled frame is for.

## What changed

Nothing in the engine. The measurement retires ④ as *measured and kept*:
the pool keeps holding named frames because that is worth 0.85× of `call`
to give up. This is the mirror image of Phases 1499 and 1520, whose bounds
came in at the noise floor and retired their items as costs not worth
claiming; here the bound came in far above it, and the right response is to
keep the design and write the number down. The machinery itself —
`clear_for_pool`'s value-dropping (so pooled frames pin nothing), the
`frame_reusable` gate, the binder's per-put name re-check, `frame_done`'s
normalisation — is already pinned by
`tests/suites/1206-kept-frames-keep-their-names.cpp` with its own mutation
ledger (four mutations killed, three survived as unobservable by
construction), so this phase adds no suite of its own; a second suite
would pin what a suite already pins.

## Verification

- The bound experiment, twice, as above; the restored code measures
  `call` 1.01×/`recursion` 0.97× against the same baseline — identity.
- `make -j2 test`: 1332/1332 suites.
- No engine change, so no test262 claim beyond the bound's own runs.

## Still open

Of the row's four named costs, three are now measured — the scope stack
retired (Phase 1499), the exotic write gauntlet taken down to a guarded
canvas check (Phase 1520), the kept names confirmed worth their keep (this
phase) — and one was taken (the slot hints, Phase 1459). What remains on
the row is the bytecode VM (row 7 of `ROADMAP.md` Wave 2), which supersedes
the walker's answer wholesale, and `call`'s distance to Node
(~14–15× on the focused batches), whose next claims live in the call
machinery itself.
