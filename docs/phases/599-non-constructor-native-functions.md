# Phase 599 — non-constructor native functions are not constructors

Task: AGENTS.md row 20, "Non-constructor native functions are treated as
constructors"; finding 599; agent Goshawk.

## What was wrong

`js_is_constructor` took every built-in function to be constructible unless
its heap cell carried a `not_constructor` mark, and only a handful of
functions were marked. The number globals and accessor functions were not
among them, so `new parseInt()`, `Reflect.construct(parseInt, [])`,
`class X extends parseInt {}` and `new (getter)()` were all accepted where
every engine throws `TypeError: function is not a constructor`. Pinned
test262's `language/expressions/super/call-proto-not-ctor.js` failed on
exactly that: after `Object.setPrototypeOf(C, parseInt)`, `new C()` reached
the constructor instead of throwing.

## What changed

The mark moves from the cell to the payload:

- `JsValue::Extra` gains `not_constructor`, with public
  `is_non_constructor()` and `mark_not_constructor()` accessors next to the
  existing `forwards_construct` pair (`include/litebird/js/JsValue.hpp`).
- `js_is_constructor` (`src/js/JsOps.cpp`) checks the payload flag before
  the cell mark, so the refusal holds whether or not the function has a
  cell.
- `src/js/BuiltinsNumber.cpp` marks `parseInt`, `parseFloat`, `isNaN` and
  `isFinite`. The same function objects are installed as `Number.parseInt`
  and `Number.parseFloat`, so the mark covers both spellings.
- `src/js/JsOps.cpp` `js_define_getter` marks every accessor function it
  installs, which is what `Map.prototype.size`, `Set.prototype.size`,
  `Symbol.prototype.description`, the TextCodec getters and the rest share.

**The flag lives on the payload, not on the cell, and that is the point of
the placement.** `function_cell()` materializes a cell for a native function
that has none — it allocates one and copies the property table into it.
Marking the eleven functions per realm through `function_cell()` allocated
about 11 extra surviving cells per realm, and the full suite's
`automatic_gc_reclaims_churn_without_calling_gc` then failed: the extra cells
raised the automatic-GC threshold high enough that the test's churn was no
longer reclaimed (`base=59464 auto_before=102 auto_after=104 alive=86255`
against the baseline's `base=58411 auto_before=103 auto_after=106
alive=59904`, reproducibly, with a standalone repro of the same heap logic
passing and every chunk of the file-suites passing on its own — the cells
accumulated across suites). Storing the mark on the payload leaves the heap
untouched; the committed build's GC numbers are identical to the baseline.

## Verification

`tests/suites/599-non-constructor-native-functions.cpp` has **51 checks**:
`new`, `Reflect.construct` and `class X extends f {}` for each marked
function and each accessor, controls that constructible built-ins still
construct, `Number.parseInt`/`Number.parseFloat`, superclass argument
evaluation, and the error messages. The baseline fails **18** of the
non-constructor checks; the fixed engine passes all 51, and the suite's JS
prints `ok 51` under the Node v22.22.3 oracle for the same script.

`make -j2 test` passes **627** engine suites and **114** cross-origin
checks. With temporary heap diagnostics (removed before commit), the GC
test reports `base=58411 auto_before=103 auto_after=106 alive=59904` —
identical to the unmodified baseline, and the first file-suite's live-cell
count is identical to baseline (638).

`python3 tools/conformance/run_test262.py language/expressions/super`
reports **93/94**: `call-proto-not-ctor.js` passes (the baseline fails it
and `realm.js`; `realm.js` needs `$262` and is an unrelated pre-existing
failure). Probe results agree with Node v22.22.3: `TypeError: function is
not a constructor` for `new`, `Reflect.construct` and `class extends` on
the marked functions, and unchanged behavior for constructible built-ins.

AGENTS.md row 20 is struck through as done in Phase 599, and a new row
records the ten globals that are still treated as constructible here but
are not in Node (`decodeURI`, `decodeURIComponent`, `encodeURI`,
`encodeURIComponent`, `escape`, `unescape`, `eval`, `setInterval`,
`setTimeout`, `structuredClone`) — an independent task, not fixed here.

## Still open

The ten remaining non-constructible globals above. Cross-realm `$262`
conformance and the full sanitizer and deep runs remain for CI in the
landing session before merge.
