# Phase 1778 — a spread and a rest ask a proxy for its keys

Agent: Kagu. Finding 1778. Roadmap Wave 2 row 9 ("Language tier 2") — the
Proxy work of Phase 1323, seen from the algorithm that calls it — and the
default directories of test262, whose seventeen remaining failures this began
from. Base `63c47eb` (`main`).

## What was wrong

`{...source}` and `({...rest} = source)` are one algorithm, ECMA-262 §7.3.24
`CopyDataProperties`, and two of its steps are the proxy's own:

```
5. Let keys be ? from.[[OwnPropertyKeys]]().
6. For each element nextKey of keys in List order, do
     c. If excluded is false, then
          i.  Let desc be ? from.[[GetOwnProperty]](nextKey).
          ii. If desc is not undefined and desc.[[Enumerable]] is true, then
                1. Let propValue be ? Get(from, nextKey).
                2. Perform ! CreateDataPropertyOrThrow(target, nextKey, propValue).
```

The engine snapshotted the source's own property table and asked that table
whether each key was enumerable. A proxy has no table: its properties live in
its target or nowhere at all, so every key the `ownKeys` trap returned was
filtered out as non-enumerable without `getOwnPropertyDescriptor` ever being
asked, and `get` was never asked either. `{...proxy}` was `{}` and
`({...rest} = proxy)` was an empty object, for every proxy, whatever its
traps said.

```
const p = new Proxy({}, { ownKeys: () => ['a'],
                          getOwnPropertyDescriptor: () => ({ value: 1, enumerable: true }),
                          get: () => 9 });
{ ...p }       before: {}        Node v22.22.3: { a: 9 }
```

## Measured first

`python3 tools/conformance/run_test262.py --show 40` over the twenty-one
default directories, at `63c47eb`: **15,669 of 15,686 pass, 17 fail**, and
they were four clusters:

| the failing tests | why |
| :--- | :--- |
| `built-ins/Object/seal/seal-sharedarraybuffer`, `language/expressions/class/subclass-builtins/subclass-SharedArrayBuffer`, `language/statements/class/subclass-builtins/subclass-SharedArrayBuffer` | `SharedArrayBuffer` does not exist (task 68's row) |
| `language/expressions/call/tco-*` (six) | no proper tail calls — Phase 1708's row |
| `language/expressions/object/object-spread-proxy-*` (four), `language/expressions/object/dstr/object-rest-proxy-*` (two) | this phase |
| `private-class-field-on-nonextensible-objects`, `private-class-field-on-nonextensible-return-override` | test262 asks for a `TypeError` where V8 does not throw one — see the last section |

Two fixture pages, run in Node v22.22.3 and in this engine, said the same
thing the corpus did. The traps were not called at all: the engine's answer
for the spread above was `keys= a=undefined seen=ownKeys` — the key list, and
then nothing.

## What changed

`copy_data_properties` (`src/js/JsEval.cpp` — the one definition the bytecode
VM's object literal and rest pattern also call) has a proxy branch before the
table walk. It asks the source the two questions `Promise.all` already asks of
an object — `js_own_property_keys` ([[OwnPropertyKeys]]: the `ownKeys` trap's
list, symbols among the strings in the trap's order, with §13.3.10's
invariants) and `js_own_property_is_enumerable` ([[GetOwnProperty]]'s
`[[Enumerable]]`) — and reads each copied value with `get_property`, which is
[[Get]] and so the `get` trap.

A plain object keeps the table path it had: the fast path's work is the same,
and the answers are the same answers. What the proxy branch costs is one
descriptor object per key, which is what §7.3.24 asks the proxy for.

The order of the trap calls is part of the answer and comes out as
§7.3.24's: for each key, `getOwnPropertyDescriptor` then `get`, then the next
key. Node v22.22.3's order over the same fixture is
`ownKeys|gopd:a|get:a|gopd:b`, and so is this engine's now.

## What it moved

- **test262, the twenty-one default directories**:
  `--binary before=/tmp/litebird-before --binary now=build/litebird` →
  **6 pass in now and not in before; 0 pass in before and not in now**,
  15,669 → **15,675 of 15,686**. The six are
  `language/expressions/object/object-spread-proxy-get-not-called-on-dontenum-keys`,
  `object-spread-proxy-no-excluded-keys`,
  `object-spread-proxy-ownkeys-returned-keys-order`,
  `language/expressions/object/dstr/object-rest-proxy-get-not-called-on-dontenum-keys`,
  `object-rest-proxy-gopd-not-called-on-excluded-keys` and
  `object-rest-proxy-ownkeys-returned-keys-order`; the whole of
  `language/expressions/object` is **1,169 of 1,169**.
- **The suite**: `tests/suites/1778-a-spread-and-a-rest-ask-a-proxy-for-its-keys.cpp`,
  nineteen answers, each asked of the tree-walker and of the bytecode VM, each
  Node v22.22.3's: the trap order, a non-enumerable key passed over with its
  descriptor still asked, a descriptor of `undefined`, symbols in the trap's
  order, a throw from `ownKeys` and from `get`, a revoked proxy, the
  duplicate-key invariant, the array target's indices, the excluded key of a
  rest pattern, and the primitives and ordinary objects whose answers did not
  move.
- **The same run on the head that has `main` in it** (`01681e5`, which is
  after `SharedArrayBuffer` landed): **15,678 of 15,686, 8 fail** — the six
  tail calls and the two private-field cases below, and the three
  `SharedArrayBuffer` cases the earlier run counted now pass.
- **The full unit suite**: **1,492 of 1,492 engine suites** green
  (`tools/ci/run_stretches.py ./build/test_suite 2`; one stretch was re-run by
  itself after the other ran out of memory beside it, and passed), this
  phase's suite included.

## What is left

At the phase's base, eleven failures, none of them this algorithm; on the
head that has `main` in it, eight, because `SharedArrayBuffer` has landed
since:

- ~~three want `SharedArrayBuffer`~~ **done on `main`** (task 68's row, and the
  three `seal-sharedarraybuffer` / `subclass-SharedArrayBuffer` cases pass on
  `01681e5`);
- six want proper tail calls, Phase 1708's row, which is open;
- two want a `TypeError` when a private field is added to a non-extensible
  object (`language/statements/class/elements/private-class-field-on-nonextensible-objects`
  and `.../private-class-field-on-nonextensible-return-override`). **V8 does
  not throw it**: `new ClassWithPrivateField(true)` in Node v22.22.3 answers
  the constructed object and no error, and this engine agrees, for the reason
  `JsValue::define_private` writes down — the private slots are
  `[[PrivateElements]]`, and the spec's step that appends to them does not ask
  whether the object is extensible. Following test262 here means leaving
  Node, so it is a row of its own rather than a mend in this phase
  ([task](../tasks/1778-a-private-field-on-a-nonextensible-object.md)).
