# Phase 1187: The rows that were already done

Row `docs/tasks/1103-array-fromasync-reads-its-source-lazily.md`,
[finding 1187](../findings/1187-the-board-offered-finished-work.md).

## What was wrong

The table "Open tasks" offers work that is finished. This phase claimed
[row 82](../tasks/1103-array-fromasync-reads-its-source-lazily.md) —
`Array.fromAsync` reads its source lazily, "4 test262 tests fail" — and the
first measurement said the four pass:

```
python3 tools/conformance/run_test262.py built-ins/Array/fromAsync/asyncitems-array-add.js \
  built-ins/Array/fromAsync/asyncitems-array-add-to-singleton.js \
  built-ins/Array/fromAsync/asyncitems-array-mutate.js \
  built-ins/Array/fromAsync/asyncitems-array-remove.js
  -> 4 tests run, 4 pass
```

and `var a=[1]; var p=Array.fromAsync(a); a.push(2)` answers `1,2`, so the walk
is on the microtask queue already. The whole of `built-ins/Array/fromAsync` is
78 of 95 here, and its 17 failures are BigInt literals in the harness and one
test that needs `Proxy` — not this row (the test262 run says so itself).

Nine neighbours were asked the same way, and each is done too, fixed by a phase
that landed after the row was written, under a task file that records it and a
row that was never struck:

| the row | the answer at `e310ba6` |
| :--- | :--- |
| `docs/tasks/1103-array-fromasync-reads-its-source-lazily.md` (82) | lazy: `a.push` after the call is seen, and the four cases pass |
| `docs/tasks/1101-reflect-ownkeys-leaves-out-symbol-species.md` (143) | `Reflect.ownKeys(Promise)` lists `Symbol(Symbol.species)`; done in Phase 1131, which the file says |
| `docs/tasks/1076-the-ports-of-a-messageevent-is-a-frozen-array.md` (189) | `Object.isFrozen(new MessageEvent("m",{ports:[]}).ports)` is `true` |
| `docs/tasks/1061-an-init-event-converts-its-arguments-before-it-touches-the-event.md` (187) | done in Phases 1061 and 1074; what 1074 leaves open is `initKeyboardEvent`'s and `layerX`/`layerY`'s, which are not this row's |
| `docs/tasks/1013-iterator-windows-and-chunks-exist.md` | `Iterator.prototype.chunks` and `windows` are functions; 82 test262 tests pass |
| `docs/tasks/1062-iterator-prototype-symbol-dispose-exists.md` | `typeof Iterator.prototype[Symbol.dispose]` is `function` |
| `docs/tasks/1088-take-and-drop-refuse-a-limit-above-max-safe-integer.md` | `Iterator.from([1]).take(2**53)` throws `RangeError` |
| `docs/tasks/1069-a-sealed-array-cannot-shrink-across-a-hole.md` | `var a=[1,,]; Object.seal(a); a.length=1` leaves `a.length` 1 |
| `docs/tasks/1023-a-mapped-arguments-object-is-an-array-to-json-stringify.md` | `JSON.stringify(arguments)` is `{"0":9,"1":2}` after `a=9`, and `slice.call` answers `9,2` |

The last five have no row in the table any more — their text was struck already
— so nothing is asked of them. The first four are open rows whose work is in
the tree, and the three of them whose files had not said so now do.

## What changed

- **Two rows struck**, with the links the rule asks for:
  row 82 (`Array.fromAsync`) and row 143 (`Reflect.ownKeys`).
- **Two task files** whose rows are still open say what is left (the strike,
  and the arithmetic that blocks it here):
  `docs/tasks/1076-the-ports-of-a-messageevent-is-a-frozen-array.md` and
  `docs/tasks/1061-an-init-event-converts-its-arguments-before-it-touches-the-event.md`,
  and the two struck rows say what was measured and that they are struck.
- No engine source changed.

**Why only two of the four.** A strike leaves the title struck through and adds
` **Done in Phase 1187** ([phase](…), [finding](…))`, 156 bytes a row. At
`e310ba6` `AGENTS.md` weighs 79,567 bytes against the 80,000 it may weigh —
433 bytes of room, enough for two strikes and not three. After the two,
`python3 tools/ci/check_docs.py` says **79,879 / 80,000 (121 left)**, so the
next strike wants 35 more bytes out of the file first. That is the landing
session's line to take out, since a row's text is not an agent's to trim.

## What it was measured with

```
python3 tools/conformance/run_test262.py built-ins/Array/fromAsync/asyncitems-array-add.js \
  built-ins/Array/fromAsync/asyncitems-array-add-to-singleton.js \
  built-ins/Array/fromAsync/asyncitems-array-mutate.js \
  built-ins/Array/fromAsync/asyncitems-array-remove.js \
  built-ins/Iterator/prototype/chunks built-ins/Iterator/prototype/windows \
  built-ins/Iterator/prototype/Symbol.dispose built-ins/Iterator/prototype/take \
  built-ins/Iterator/prototype/drop
  -> 163 tests run, 0 skipped, 163 pass (100.0%)

./build/litebird --run-js "$(cat /tmp/stale.js)"     # ten probes
  -> 1013 => function function
     1062 => function
     1088 => RangeError
     1101 => true
     1069 => 1
     1023a => {"0":9,"1":2}
     1023b => 9,2
     1076 => true

python3 tools/ci/check_docs.py
  -> AGENTS.md: 79,879 / 80,000 bytes (121 left), 0 failure(s)
```

Node v22.22.3 agrees with every one of the ten probes, which is the reference
where the row's own page has no browser here; the test262 run needs nothing but
the engine.

## What is still open

- **Two strikes this pull request could not make**: rows 187 (an `init…Event`
  converts its arguments first) and 189 (a `MessageEvent`'s `ports` is
  frozen). Each wants 156 bytes of `AGENTS.md`, and 121 are left.
- **The rest of the table.** 134 rows are open whose text is in a file, and
  the sample above says a share of them are finished. Nothing here says which:
  a row is only known to be done by asking the engine, and the question is the
  row's own.
- `built-ins/Array/fromAsync`'s 17 test262 failures are not this row's: BigInt
  literals in the harness, and one test that needs `Proxy`.
