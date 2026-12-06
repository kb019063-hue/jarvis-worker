# Phase 841 — the defineProperty cases of test262 are diagnosed

Task: "The defineProperty and defineProperties cases in test262 are diagnosed"
(its row is struck in this pull request). Finding 841; agent Tern. No engine
change: this phase reads the failures and says what each one is.

## 1. What the row said

The row on `main` said "the 190 remaining `defineProperty`/`defineProperties`
cases are **undiagnosed**". It named no directories and no pin.

## 2. What was run

test262 at the pinned commit `2e58f87d8350` (downloaded by
`tools/conformance/run_test262.py` into `build/test262`), against
`build/litebird` built from `471467b`:

| Directories | Tests | Pass | Fail |
|---|---|---|---|
| `built-ins/Object/defineProperty`, `built-ins/Object/defineProperties` | 1763 | 1756 | 7 |
| those, plus `Reflect/defineProperty`, `Reflect/set`, `Object/create`, `seal`, `freeze`, `preventExtensions`, `getOwnPropertyDescriptor(s)` | 2628 | 2599 | 29 |
| all of `built-ins/Object` and `built-ins/Reflect` | 3564 | 3475 | 89 |

Of the 89, 10 have a path that contains `defineProperty` or `defineProperties`.
On this pin the number 190 does not come back for these directories. It may
come from an older pin or a wider set, which this phase did not reproduce.

## 3. What the 29 are

Each failure reads one feature the engine does not have, or one defect:

- **Proxy: 16.** `ReferenceError: Proxy is not defined`, in `seal`, `freeze`,
  `preventExtensions`, `getOwnPropertyDescriptors`, `defineProperties` and
  `Reflect.defineProperty`.
- **BigInt: 3.** A BigInt literal (`SyntaxError`) in three `not-bigint` tests.
- **BigInt64Array: 4, and 1 more through the harness.** `coerced-P-shrink`
  fails with a `ReferenceError` because `MayNeedBigInt` in
  `resizableArrayBufferUtils.js` names `BigInt64Array` directly.
- **BigUint64Array 1, WeakRef 1, FinalizationRegistry 1, SharedArrayBuffer 1.**
  Each is one `seal-*` test that names the constructor.
- **A defect: 1.** `Object.freeze` of a typed array with elements does not
  throw. See the finding and task `841-object-freeze-refuses-no-typed-array`.

So 28 of the 29 are missing features, and one is a missing check. Resizable
ArrayBuffers exist (`new ArrayBuffer(4, {maxByteLength: 8})` works), so the
resizable-buffer test fails on the freeze check, not on the buffer.

## 4. Defects found in the wider run

Among the 89 failures, three are defects and not features:

- `Reflect.apply(fn, null)` does not throw. Its list is the third argument, and
  a missing one is read as an empty list. Node throws
  `CreateListFromArrayLike called on non-object`.
- `Reflect` has no `Symbol.toStringTag`. Node gives it an own property with the
  value `Reflect`, `writable: false`, `configurable: true`.
- `Object.freeze` of a typed array with elements. See section 3.

Each is an open row of its own with a task file. The origin of all three is in
the finding.

## 5. Not defects

`built-ins/Object/proto-from-ctor-realm.js` needs `$262`, which the runner does
not provide (its documented limit).

## 6. Verification

- `make -j2 all` on `471467b`: exit 0.
- The three runs above: `tools/conformance/run_test262.py`, with `--json`.
- `python3 tools/ci/check_docs.py`: see the pull request's checks.
- No file under `src/` or `tests/` changed.
