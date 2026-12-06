# `Reflect.apply` refuses a missing argument list

**Still open.** `Reflect.apply(function () {}, null)` does not throw here. The list
is the third argument, and a missing one is read as an empty list. Node v22.22.3
throws `TypeError: CreateListFromArrayLike called on non-object`. `Reflect.construct`
checks its list (`BuiltinsObject.cpp`, the `construct` body), so the two methods
disagree. The test is test262 `built-ins/Reflect/apply/arguments-list-is-not-array-like.js`.

## Files

`src/js/BuiltinsObject.cpp` (the `apply` body of `Reflect`: check
`js_arg(args, 2)` with `is_object_like()` before `array_like_to_vector`). The file is
named by open PR #828.

## Described in

Node v22.22.3 (measured), ECMA-262 §28.1.1 (`Reflect.apply` step 3), Phase 841 finding 841
