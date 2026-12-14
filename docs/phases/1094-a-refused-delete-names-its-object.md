# Phase 1094 — a refused delete names its object, and says the right sentence

Phase 1073 taught a refused `[[Set]]` to name the object it refused. The
refusal on the *other* half of the same operator, `[[Delete]]`, had its own
private copy of the naming rule — older and narrower, written for `delete`
alone. It agreed with the shared rule on objects that have a cell, which is
most of them, so nothing caught the disagreement. Three faults came out of
it, and all three are measured against Node v22.22.3:

1. **A string primitive's characters were not refused at all.** `delete
   'ab'[0]` under `'use strict'` answered `true`. The characters are
   non-configurable (§10.4.3), and V8 throws `Cannot delete property '0' of
   [object String]`. The write side already knew — `is_wrapped_string_index`
   refuses `'ab'[0] = 'x'` — but a primitive has no cell, and `[[Delete]]`
   only asked the cell.
2. **`pop`, `shift` and `splice` named nothing.** `DeletePropertyOrThrow` in
   the array helpers threw `Cannot delete property '1' of object`; V8 says
   `… of [object Array]`. This is the same missing-name fault `[[Set]]` had
   before 1073, in the one refusal road 1073 did not reach.
3. **`defineProperty` past a read-only `length` said a sentence no engine
   says:** `Cannot define property past a read only length`. An index at or
   past the length is a new element the array cannot take, so V8's words are
   the non-extensible ones, naming the index: `Cannot define property 5,
   object is not extensible`.

## The fix

One naming rule, not two. `JsValue::set_refusal_text` and its V8
`NoSideEffectsToString` spelling in `set_refusal_object_name`
(`src/js/JsValue.cpp`) is now reachable as `JsValue::describe_for_refusal()`
(`include/litebird/js/JsValue.hpp`), and every refusal sentence that names an
object uses it:

* `delete_refusal_message` (`src/js/JsEval.cpp`) lost its private copy of
  the rule — `printed_tag` and the `#<Ctor>` lookup — and calls the shared
  one. Its 45 lines became 5.
* `delete_place_or_throw` (`src/js/BuiltinsArray.cpp`) names the object it
  could not change.
* `JsValue::delete_property` (`src/js/JsValue.cpp`) answers `false` for a
  primitive string's characters and its `length` before it looks for a cell.
* `set_refusal_object_name` names a *primitive* by its wrapper's tag, which
  it could not do before: it fell through to `[object Object]` because a
  primitive has no cell.
* Both roads into the read-only-`length` rule (`BuiltinsObject.cpp`, the
  `[[DefineOwnProperty]]` path and the descriptor-array path) say V8's
  sentence and name the index.

## The matrix

Measured on Node v22.22.3, each source against both engines.

| case | Node v22.22.3 | before | after |
| :--- | :--- | :--- | :--- |
| strict `delete 'ab'[0]` | `Cannot delete property '0' of [object String]` | `true` — no refusal | matches |
| strict `delete 'ab'.length` | `Cannot delete property 'length' of [object String]` | `true` — no refusal | matches |
| strict `delete 'ab'[1]` | `Cannot delete property '1' of [object String]` | `true` | matches |
| strict `delete new String('ab')[0]` | `… '0' of [object String]` | matches | matches |
| sloppy `delete 'ab'[0]` | `false` | `false` | `false` |
| `Object.seal([1,2]).pop()` | `Cannot delete property '1' of [object Array]` | `… of object` | matches |
| `Object.seal([1,2]).shift()` | `… '1' of [object Array]` | `… of object` | matches |
| `Object.seal([1,2,3]).splice(1,1)` | `… '2' of [object Array]` | `… of object` | matches |
| `Object.seal({length:1,0:'a'})` + `[].pop.call` | `… '0' of #<Object>` | `… of object` | matches |
| `defineProperty` at a read-only `length` | `Cannot define property 1, object is not extensible` | `… past a read only length` | matches |
| `defineProperty` past a read-only `length` | `Cannot define property 5, object is not extensible` | `… past a read only length` | matches |
| `defineProperty` on a frozen array, new index | `Cannot define property 5, object is not extensible` | `… past a read only length` | matches |
| `defineProperty` *inside* a read-only `length` | succeeds | succeeds | succeeds |
| strict `delete` of an own non-configurable property | `… of #<Object>` | matches | matches |
| strict `delete a[0]`, `delete a.length` | `… of [object Array]` | matches | matches |
| strict `delete` of a Date's, a RegExp's, a class instance's | `[object Date]`, `[object RegExp]`, `#<C>` | matches | matches |
| strict `delete` of inherited, getter, `fn.name`, `arguments[0]`, `map.size` | `true` | matches | matches |

`Proxy` is absent from this engine (`ReferenceError: Proxy is not defined`),
so the proxy case cannot be measured here; it is the same gap 1073 recorded.

## How a read-only length is measured

The boundary is `index >= oldLen`, and it is exactly V8's step 4.a of
§10.4.2.4: with a read-only length, an index **at** the length and an index
**past** it are both new elements, and both refuse. An index *inside* the
length already exists and is definable, which is why the test asks `>=` and
not `>`:

| `a = [1, 2]`, `length` read-only | Node v22.22.3 |
| :--- | :--- |
| `defineProperty(a, '0'\|'1', …)` | succeeds |
| `defineProperty(a, '2', …)` | `Cannot define property 2, object is not extensible` |
| `defineProperty(a, '5', …)` | `Cannot define property 5, object is not extensible` |

## What Lander's `dl` trial found

Lander built the branch alone on `main` and ran a new page, `dl` (825
readings): 28 mended and **1 lost**. The lost line was an Error whose `name`
had been changed — `var e = new Error("m"); e.name = "Mine";` with a fixed
property `k`, deleted in strict code — which said `of Error: m` where the
browser and `main` both said `of Mine: m`.

The fault was wider than the line. The error was named from its **own
properties only**, so the name a `TypeError` inherits from
`TypeError.prototype` was never seen and every kind but a plain `Error` fell
back to `"Error"`. V8's `ErrorUtils::ToString` reads `name` and `message`
with `GetDataProperty` **up the prototype chain**, converts neither, and
counts only a string — `e.name = 7` contributes nothing, `e.name = ''` too,
and `e.message = {}` leaves the sentence as the name alone. An object whose
chain reaches an error (`Object.create(new Error('m'))`) is named as one.

Four further families were listed as changed but not counted against the
branch. Two are mended here:

| case | Node v22.22.3 | before | after |
| :--- | :--- | :--- | :--- |
| strict `'ab'.x = 9` (new property) | `Cannot create property 'x' on string 'ab'` | `Cannot assign to read only property 'x' of object '[object String]'` | matches |
| strict `'ab'[0] = 9` (a character) | `Cannot assign to read only property '0' of string 'ab'` | `… of string '[object String]'` | matches |
| strict `true.x = 9` | `Cannot create property 'x' on boolean 'true'` | read-only sentence | matches |
| strict `'ab'[5] = 9` | `Cannot create property '5' on string 'ab'` | read-only sentence | matches |
| `e.name = 'Mine'` | `of Mine: m` | `of Error: m` | matches |
| `new TypeError('t')` | `of TypeError: t` | `of TypeError` (no message) | matches |
| `Object.create(new Error('m'))` | `of Error: m` | `of [object Object]` | matches |

The `[[Set]]` sentence and the `[[Delete]]` sentence beside it word a
primitive **differently** — `of string 'ab'` against `of [object String]` —
because V8 words them in different functions. Sharing one helper between them
made them collide, and that collision is what the `delete` cases caught; the
set path names a primitive itself now.

## What Junco's `errors` trial found, after that

A second trial on a neighbouring page (`errors`, 817 readings) mended 70 and
**lost 3**: an Error, a TypeError and a RangeError whose `name` and `message`
were both set to the empty string still got the word `Error` appended. V8
stops at the empty name: with both empty the sentence ends after `of ` and
names nothing at all, which reads like a bug and is not one.

Chasing that line turned up a rule I had backwards and a rule I had not seen:

| case | Node v22.22.3 | before | after |
| :--- | :--- | :--- | :--- |
| `name=""`, `message=""` | `of ` — nothing after it | `of Error` | matches |
| own `get name` returning `'Got'` | `of m` (the message alone) | `of Error: m` | matches |
| own `get name` that throws | `of m`, getter never called | `of Error: m` | matches |
| `Object.create(new Error('p'))`, `e.name='Mine'` | `of Mine: p` | `of Error: p` | matches |
| `Object.create(Error.prototype)` | `of Error` | `of [object Object]` | matches |
| `Object.create(TypeError.prototype)` | `of TypeError` | `of [object Object]` | matches |

The five rules are now written into `set_refusal_object_name`:

1. `name` and `message` are read with `GetDataProperty` **up the chain**, and
   no getter runs — the sentence is written while a throw is in flight.
2. An accessor is a **barrier**, not an absence. V8 stops at a getter rather
   than reading an inherited data property behind it. This engine passed the
   getter over as though it were not there, which is why `get name(){…}` gave
   the prototype's name instead of none.
3. Only a string counts. `name = 7`, `= null`, `= undefined` and an object all
   contribute nothing; nothing in the sentence is converted.
4. An empty name contributes nothing; an empty message likewise; both empty
   and the sentence ends after `of `.
5. `Error` is the name only when the chain has **no** `name` at all.

An object created over an error reads its own properties first and the error
behind them for the rest. `Object.create(Error.prototype)` is found by
comparing against the seven intrinsic error prototypes, because this engine
keeps those as plain objects whose class says nothing.

All 817 lines of Junco's `errors` page now match Node v22.22.3, and 825 of
`dl` and 215 of `del` are unchanged by this pass.

Still changed, not mended, and not this file's to mend: 11 lines with a
symbol key printed `@@sym:1` where the browser prints `Symbol(s)`; 2 on a
typed array, named `#<Uint8Array>` before and `[object Object]` now, where
the browser says `[object Uint8Array]` — this engine has no typed-array
`@@toStringTag`, which is the gap 1073 recorded; and 1 where
`Reflect.defineProperty` of a new index on frozen `arguments` throws where
the browser answers `false`.

## Verification

* `make suite SUITE=a_refused_delete_names_its_object` — one suite, passed;
  on `main` it fails at its first string assertion (`delete 'ab'[0]`).
* `make -j2 asan-suite SUITE=tests/suites/1094-…` — passed, no sanitizer
  report.
* `make test` — all 998 suites, 114 cross-origin checks, 0 failures.
* `make js-conformance` — 1154/1158, unchanged; Everyday probe 90/90.
* `make verify-bytecode` — 0 failures.
* test262 at `2e58f87d8350` — 15,453 / 15,686, unchanged.

## What is left

The same 127-sentence list 1073 left still has its other families: `Cannot
create property X on string X` is the `[[Set]]` road into a primitive string
and is not a `delete`; `Cannot add property X, object is not extensible` is
`[[Set]]`'s extensibility sentence, which 1073 got right but which
`Object.assign`'s own path may still phrase differently. A typed array's
`@@toStringTag`, and so its name in a refusal, is absent — a separate gap.
