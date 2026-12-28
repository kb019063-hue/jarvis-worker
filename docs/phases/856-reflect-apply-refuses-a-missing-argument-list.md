# Phase 856 — `Reflect.apply` refuses a missing argument list

**`Reflect.apply` refuses a missing argument list.** The third argument is
read by CreateListFromArrayLike (ECMA-262 §28.1.1 step 3), which has no
nullish clause: a missing list, `null` and `undefined` are each a TypeError
in Node v22.22.3 — `TypeError: CreateListFromArrayLike called on non-object`
— and this engine answered them with the empty list. The list it read them
as was `Function.prototype.apply`'s (§20.2.3.1 step 2.a gives that method an
empty list for exactly `null` and `undefined`), through the shared helper
`array_like_to_vector`, whose first line is that clause. The clause was
right for one caller and wrong for the other, and nothing at the call site
said which was which. test262's `built-ins/Reflect/apply/
arguments-list-is-not-array-like.js` is the failing test the row names;
finding 841 had diagnosed it, with the two `Reflect` defects beside it.

## The fix

1. **The list is checked where it is read (`src/js/BuiltinsObject.cpp`,
   the `apply` body of `Reflect`)** — `js_arg(args, 2)` is asked
   `is_object_like()` before `array_like_to_vector` is called, the same
   check `construct` makes of its list, and the TypeError is
   CreateListFromArrayLike's own sentence. An object list reads as before:
   `{}` is the empty list, `{length: 1, 0: 7}` takes its one place, an array
   takes all of its.

2. **The target is refused first (step 1 before step 3)** — a
   non-callable target throws before the list is touched, in the words
   `js_call` already answered with, so `Reflect.apply(5, null, [1])` and
   `Reflect.apply(5, null, null)` say the same thing, and a `length` getter
   in the list does not run for a non-callable target — Node v22.22.3 does
   not run it either (measured: the getter's own error escapes only when
   the target is callable). Without this check the new list check would
   have answered *CreateListFromArrayLike* where the engine used to answer
   *not a function*, a regression the nullish shortcut had been hiding.

`Function.prototype.apply` is not touched: its own body still reads
`array_like_to_vector` directly, and the helper keeps its `is_nullish`
line for it — `f.apply(null, undefined)` and `f.apply(null, null)` still
take the empty list, `f.apply(null, 5)` still throws, all three as Node
v22.22.3 does.

## Measured

- **Oracle: Node v22.22.3** — every refusal above is its sentence, and
  every acceptance (`{}`, array-like, array, the two nullish
  `Function.prototype.apply` cases) is its answer; probes in the session
  that ran the phase.
- **test262, whole suite, two binaries** (pinned corpus `2e58f87d8350`,
  `run_test262.py --binary before=main --binary now=build/litebird`):
  **15444 → 15445 pass of 15686, 0 regressions** — the one flip is
  `built-ins/Reflect/apply/arguments-list-is-not-array-like.js`
  (`built-ins/Reflect`: 141 → 142 of 153, `Symbol.toStringTag.js` still
  failing, row 94's, #855's).
- **Oracle: suite 856** (`tests/suites/856-reflect-apply-refuses-a-missing-argument-list.cpp`,
  one `TEST`, no includes) — the eleven non-object lists including a
  missing third argument, `Symbol`, `NaN` and the infinities; the three
  object lists with their argument counts; the `length` getter running for
  a callable target and not for a non-callable one; `g` never called; and
  the three `Function.prototype.apply` contrasts. Green in the full run
  (**834/834**) and alone under `make -j2 asan-suite SUITE=…` after the
  push.
- `check_suites.py`, `check_docs.py --base origin/main`, `check-numbers`,
  `security-worker`, `dom-conformance`: the gates of "What done means".

## The finding

`docs/findings/856-the-empty-list-of-function-apply-answered-for-reflect.md`
records why the helper was wrong where it was right: a per-caller clause of
the standard had been put in the shared reader.
