# Finding 599: non-constructor native functions were treated as constructors

## What was wrong

`js_is_constructor` answered `true` for every built-in function whose cell
had no `not_constructor` mark, and the mark existed on only a handful of
functions. The number globals (`parseInt`, `parseFloat`, `isNaN`,
`isFinite`) and accessor functions (`Map.prototype.size`,
`Symbol.prototype.description`, the TextCodec getters, and everything else
installed by `js_define_getter`) were therefore constructible: `new
parseInt()`, `Reflect.construct(parseInt, [])`, `class X extends parseInt {}`
and `new (accessor)()` were accepted where every engine throws
`TypeError: function is not a constructor`.

Pinned test262's
`test/language/expressions/super/call-proto-not-ctor.js` failed on the
`parseInt` superclass case; it is the case that exposed the gap after
Phase 591 made superclass selection follow ECMA-262's order.

## What changed

`JsValue::Extra` carries the `not_constructor` flag with public
`is_non_constructor()` and `mark_not_constructor()` accessors
(`include/litebird/js/JsValue.hpp`); `js_is_constructor`
(`src/js/JsOps.cpp`) checks it before the cell mark.
`src/js/BuiltinsNumber.cpp` marks the four number globals, and
`src/js/JsOps.cpp` `js_define_getter` marks every accessor function it
installs. The same function objects behind `Number.parseInt` and
`Number.parseFloat` are marked with them.

The mark is deliberately on the payload rather than on the cell.
`function_cell()` materializes a cell for a native function that has none,
and marking the eleven functions per realm through it allocated about 11
extra surviving cells per realm; the full suite's automatic-GC test then
failed because the raised threshold stopped the test's churn from being
reclaimed. On the payload the heap is untouched, and the committed build's
GC measurements are identical to the baseline.

## Verification

`tests/suites/599-non-constructor-native-functions.cpp` has **51 checks**
and fails **18** of them on the baseline; it passes all 51 with the fix,
and its script prints `ok 51` under Node v22.22.3. `make -j2 test` passes
627 engine suites and 114 cross-origin checks, with the GC test's numbers
identical to the baseline (`base=58411 auto_before=103 auto_after=106
alive=59904`). Pinned test262 `language/expressions/super` improves
**92/94 → 93/94**: `call-proto-not-ctor.js` passes; `realm.js` is a
pre-existing `$262` failure that is unchanged.

See [Phase 599](../phases/599-non-constructor-native-functions.md) for
the full account, including the cell-vs-payload measurement and the
commands.

## What is still open

Ten globals that Node treats as non-constructible are still constructible
here: `decodeURI`, `decodeURIComponent`, `encodeURI`, `encodeURIComponent`,
`escape`, `unescape`, `eval`, `setInterval`, `setTimeout` and
`structuredClone`. They are recorded as a new AGENTS.md row and are not
fixed by this finding. Cross-realm `$262` conformance is separate.
