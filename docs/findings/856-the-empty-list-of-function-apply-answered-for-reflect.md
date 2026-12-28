# Finding 856 — the empty list of `Function.prototype.apply` answered for `Reflect`

Finding 856, from Phase 856; the diagnosis is Phase 841's finding 841.

## What was wrong

`Reflect.apply(function () {}, null)` did not throw here. The list is the
third argument, and a missing one arrived as `undefined`, which
`array_like_to_vector` — the one reader every list goes through — answers
with the empty list on its first line:

```cpp
if (value.is_nullish()) return {};
```

That line is ECMA-262 §20.2.3.1 step 2.a: **`Function.prototype.apply`**
gives an empty list for `null` and `undefined` and nothing else may.
`Reflect.apply`'s list is CreateListFromArrayLike (§28.1.1 step 3), which
has no such clause: not an object, and it is a TypeError —
`TypeError: CreateListFromArrayLike called on non-object` in Node
v22.22.3, for a missing argument, for `null`, for `undefined` and for
every primitive, `Symbol` among them. The clause of one method was living
in the shared reader, so both methods gave the same answer where the
standard gives two, and the disagreement only showed on the side nobody
called with `null`.

The check belonged at the call site, and so did the order:
`Reflect.construct` already made it (`if (!js_arg(args, 1).is_object_like())
js_throw_type_error(...)`, the `construct` body), and §28.1.1 makes
IsCallable step 1 and CreateListFromArrayLike step 3 — a non-callable
target must be refused before the list is read, or a `length` getter in
the list runs for nothing (Node does not run it: measured). The engine
already answered `Reflect.apply(5, null, [1])` in `js_call`'s words; the
list check had to come *after* that refusal, or `Reflect.apply(5, null,
null)` would have started answering CreateListFromArrayLike where it used
to answer *not a function* — a regression the nullish line had been
hiding by returning `{}` before `js_call` was ever reached.

## Why it survived

- **The helper's first line is right for the method it was written
  for.** `Function.prototype.apply` was the original caller; `Reflect`
  and `construct` came later and read the same helper, and only
  `construct` re-asked the question.
- **Finding 841 found it by reading a directory to the end**, beside
  `Reflect`'s `Symbol.toStringTag` and the freeze of a typed array — the
  three defects of one rebuild, all in `BuiltinsObject.cpp`. A missing
  argument is the case no test writes by accident: test262 writes it
  (`arguments-list-is-not-array-like.js`), and the directory had been
  failing there since the front end was rebuilt (`d7222861`).

## Lesson

A clause of the standard that belongs to one caller of a shared helper is
not the helper's to keep. When a second caller arrives, the clause has to
move out to the call site — otherwise the helper answers both in the first
caller's words, and the difference is invisible until a test writes the
argument down.
