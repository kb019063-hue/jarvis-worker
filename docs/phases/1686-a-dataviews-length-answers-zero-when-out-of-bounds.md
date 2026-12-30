# Phase 1686: A DataView's length answers zero when it is out of bounds

Finding [1686](../findings/1686-the-dataview-getters-refused-what-the-spec-answers.md).
`DataView.prototype.byteLength` and `byteOffset` refused a view whose buffer
had shrunk beneath it or been detached; §25.3.3.4 and §25.3.3.5 answer `+0`.

## What was wrong

The getters routed through `require_dataview`, which throws a TypeError when
`is_out_of_bounds` holds — the same refusal the *element* accessors make. But
the getters are questions about a view's geometry, not doors into the bytes:
the spec's

> If `IsViewOutOfBounds(viewRecord)` is true, return `+0𝔽`.

hands back zero for all three out-of-bounds shapes — a **fixed** view whose
resizable buffer shrank beneath its end (`ab.resize(2)` under a view at
`[1, 3)`), a **tracking** one whose buffer shrank *past* its offset, and a
**detached** buffer. test262 had the getters throwing until
[tc39/test262 #5137](https://github.com/tc39/test262/pull/5137)
("Expect `DataView.prototype.{byteLength,byteOffset}` not to throw when out
of bounds", 26 October 2026) put the tests back on the return-`+0` reading;
the pinned corpus `2e58f87d8350` (cut 11 November 2026) carries them. **Node
v22.22.3 and Chromium 158.0.0 still throw a TypeError here — both measured 29
December 2026** (`ab.resize(2)` under `new DataView(ab, 1, 2)` throws in
both, `b.transfer()` under `new DataView(b)` throws in both). The engine
follows the spec against both oracles, as with the 1532 fork.

The tracking view's boundary is its own case, which IsViewOutOfBounds's NOTE
keeps *in* bounds: a 0-length view whose `[[ByteOffset]]` is the buffer's
length answers `byteLength` 0 and `byteOffset` **1** — its own offset — not
0; only a shrink past the offset (or to nothing) makes both 0. The typed
array's getters already answered this way (`IsTypedArrayOutOfBounds` → 0,
since the resizable work), which is why this was one defect and not two.

## What changed

`src/js/TypedArray.cpp`: the two getters now ask `require_dataview_slot`
(the no-refusal lookup) and answer `effective_byte_length` /
`effective_byte_offset` — helpers that already held the spec's answer, one
of them (`effective_byte_offset(DataViewData)`) written for this phase beside
its TypedArrayData twin. `require_dataview` keeps its throw for the callers
that are doors into the bytes. Nothing else moved: the element accessors'
RangeError/TypeError is the spec's too (§25.3.5.1 and friends refuse an
out-of-bounds access), and `buffer` already answered the detached buffer
object.

## Verification

```
$ python3 tools/conformance/run_test262.py --binary before=/tmp/lb-before-1686 --binary now=build/litebird built-ins/DataView
  6 pass in now and not in before; 0 pass in before and not in now
$ python3 tools/conformance/run_test262.py --binary now=build/litebird built-ins/DataView/prototype/byteLength built-ins/DataView/prototype/byteOffset
  22 pass (84.6%) [fail 4]   # the four are the SAB pair, SharedArrayBuffer's row
```

The graded default directories are **15,669 on both binaries, nothing
moved**. js-conformance 1,202/1,203, dom-conformance 678/678, url 1,188/1,188,
xml 1,718/1,718, tree-conformance 1,973/1,973, wpt 19,863/20,837 (main's
floor), diff-trees 1,500/1,500, diff-xml, verify-bytecode 0 failures,
fuzz's four non-asan parts 0 findings. `tests/suites/1686-...cpp` pins the
fixed view through shrink-and-grow, the tracking view through the boundary
(the NOTE's in-bounds 0-length case, byteOffset still 1), the detached pair,
the element door's TypeError, and the typed-array control. The `make test`
worker `wait_for` family flakes under this sandbox's load on `main` too —
`worker_event_target_error_and_message_dispatch` tripped at the same line on
the before-tree binary (measured), each suite passing alone.

## Still open

The four SAB tests of the same shape wait for SharedArrayBuffer (its row).
`getInt8`–`setBigInt64` keep their refusal, which the spec's own accessors
ask for; only the two geometry getters answered.
