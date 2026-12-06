# Finding 841 — three defects sat among the undiagnosed test262 failures

Finding 841, from the diagnosis in Phase 841.

## What was wrong

1. **`Object.freeze` does not refuse a typed array with elements.** Node v22.22.3
   throws `TypeError: Cannot freeze array buffer views with elements` for
   `Object.freeze(new Uint8Array(4))`, and for a fixed view on a resizable
   buffer. This engine freezes it and answers. `seal` and `preventExtensions`
   answer the same way in both engines, so the gap is freeze alone. The empty
   array (`Uint8Array(0)`) freezes in both.
2. **`Reflect.apply(fn, null)` does not throw.** Its list is the third argument.
   A missing list is read as empty, where Node throws
   `CreateListFromArrayLike called on non-object`. `Reflect.construct` does
   check its list, so the two methods disagree.
3. **`Reflect` has no `Symbol.toStringTag`.** Node gives it an own property,
   `{ value: 'Reflect', writable: false, enumerable: false, configurable: true }`.
   This engine has none, so `Object.prototype.toString.call(Reflect)` is
   `[object Object]`.

## Where they came from

All three were in the file the engine was first written in, the rebuild of the
JavaScript front end and standard library, `d7222861` (2026-11-11). Checked by
`git show d7222861:src/js/BuiltinsObject.cpp`: the `freeze` body has no
typed-array check, the `apply` body reads `array_like_to_vector(args[2])` with
no check, and `Reflect` is created with no `toStringTag`. Phase 56
(`e0349442`) added the cross-origin check to `freeze`; it did not add the
missing one, and is not the origin of it.

## Why they survived

- **The test262 directories were never read to the end.** The defineProperty
  directories pass at 99.6 per cent, so the failures sit in a long tail that
  nothing names.
- **Each failure is a missing feature in its message, except three.** A
  `ReferenceError` for `Proxy` looks like the same gap as the rest, so it hides
  whatever else is in the test.

## Lesson

A test that fails on a feature the engine lacks can still hide a second
failure in the same test. Read the message, then the check it runs after it.
