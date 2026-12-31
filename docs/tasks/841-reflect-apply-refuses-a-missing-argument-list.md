# `Reflect.apply` refuses a missing argument list

**Done in Phase 856** ([`docs/phases/856-reflect-apply-refuses-a-missing-argument-list.md`](docs/phases/856-reflect-apply-refuses-a-missing-argument-list.md), finding 856 [`docs/findings/856-the-empty-list-of-function-apply-answered-for-reflect.md`](docs/findings/856-the-empty-list-of-function-apply-answered-for-reflect.md)): the third argument is read by CreateListFromArrayLike (§28.1.1 step 3), which has no nullish clause — a missing list, `null` and `undefined` are each `TypeError: CreateListFromArrayLike called on non-object` in Node v22.22.3, where this engine answered them with the empty list. The empty list was `Function.prototype.apply`'s (§20.2.3.1 step 2.a), living in the shared helper `array_like_to_vector`'s first line and answering for `Reflect` too. The `apply` body now asks `js_arg(args, 2)` for `is_object_like()` before it reads the list — the check `construct` already made — and refuses a non-callable target first (step 1 before step 3), in `js_call`'s words, so a `length` getter in the list runs only for a callable target, as Node v22.22.3 does. `Function.prototype.apply` keeps the helper's nullish line: `f.apply(null, undefined)` is still the empty list. test262 `built-ins/Reflect/apply/arguments-list-is-not-array-like.js` passes; the whole suite two-binary run went 15444 → 15445 of 15686 with 0 regressions. Oracle: suite 856, green in the full run and alone under asan.

## Files

`src/js/BuiltinsObject.cpp` (the `apply` body of `Reflect`: check
`js_arg(args, 2)` with `is_object_like()` before `array_like_to_vector`, and
the target before both), `tests/suites/856-reflect-apply-refuses-a-missing-argument-list.cpp`.

## Described in

Node v22.22.3 (measured), ECMA-262 §28.1.1 (`Reflect.apply` steps 1 and 3)
and §20.2.3.1 step 2.a (`Function.prototype.apply`'s nullish clause), Phase
841 finding 841, Phase 856
