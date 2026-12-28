# Finding 706 — one `[[Delete]]`, two answers, chosen by spelling

**Severity:** a wrong answer from a valid program, in the language's own core
rather than in a corner. `delete x` and `delete globalThis.x` name the same
property of the same object and are the same [[Delete]] in §13.5.1.2; the
engine answered `false` for the first and `true` for the second. Phase 431 had
already made the *property* spelling agree with the object's own descriptor;
the *identifier* spelling is a second path through `eval_unary` and still asked
a different question.

**Found by:** a full test262 run on `main` (`22de5f06`, then `3f542456` after
the checkout was brought up to date): 15,686 tests, 15,416 pass, 270 fail.
Three of the failures in `language/expressions/delete` named the bare form —
`S11.4.1_A3.2_T1.js` (`x = 1; delete x !== true`), `S11.4.1_A3.3_T1.js` (a bare
`x` after the delete must be a ReferenceError), and `11.4.1-4.a-8.js`
(`var d = delete JSON`). Reading row 36 showed Phase 431 had covered
`delete globalThis.x` only.

**Evidence, engine against Node v22.22.3**, each statement run in a fresh
script (`vm.runInThisContext`, because a bare `var` in a CommonJS module is the
module's and not the global object's — a first probe measured it the wrong way
and reported `true` for `delete globalThis.v1`):

| statement (sloppy, at the top level of a script) | Node | engine before | engine after |
|---|---|---|---|
| `delete JSON` | `true`, then `typeof JSON === "undefined"` | `false`, `"object"` | `true`, `"undefined"` |
| `delete Math` | `true` | `false` | `true` |
| `delete parseInt` | `true` | `false` | `true` |
| `delete RangeError` | `true` | `false` | `true` |
| `x = 1; delete x` | `true`, then a bare `x` throws ReferenceError | `false`, `1` | `true`, throws |
| `eval('y = 2'); delete y` | `true` | `false` | `true` |
| `delete globalThis.JSON` | `true` | `true` (Phase 431) | `true` |
| `var v = 1; delete v` | `false` | `false` | `false` |
| `function f() {} delete f` | `false` | `false` | `false` |
| `delete undefined` / `NaN` / `Infinity` | `false` | `false` | `false` |
| `let l = 1; delete l` | `false` | `false` | `false` |
| inside a function: `var q; delete q` | `false` | `false` | `false` |
| inside a function: `eval('var m = 1;'); delete m` | `true` | `true` | `true` |
| `with (o) { delete p }` where `o` has `p` | `true`, `p` gone from `o` | `true` | `true` |

**The defect.** §19.1.1.4's Global Environment Record has two halves, and a
name is in the one or the other: an own property of the global object, or a
declarative binding that is not a property at all. `[[Delete]]` asks the
object's `[[Configurable]]` for the first and refuses the second outright. The
identifier path had the test for the second kind (`Binding::is_deletable`,
§19.2.1.1.1's sloppy-`eval` `var`) and then returned `false` for everything
that was not it, which swept in every configurable global the object owned.
The property path already asked `is_configurable_binding`, the single table
Phase 431 built for exactly this question.

**The fix** is that both spellings ask that one table: for a binding owned by
the global environment, `is_configurable_binding` decides, and a `true` calls
`remove_own` so the property goes with the name (as Phase 431 established —
`remove_own` alone, with the property left behind, trades one disagreement for
a worse one, since the name would still resolve through the object). The
`with`-ancestor loop got the same clause, because a `with` body can reach the
global record by the same identifier.

**A bug the suite caught in the fix itself, and the reason it is in the
table now.** The first version asked only `is_permanent`, and a top-level
`let x = 1; delete x` then answered `true` and removed the binding. A lexical
binding lives in the global environment's declarative half and is not a
property; Node answers `false` and keeps the value. `is_configurable_binding`
now says so in one line (`if (binding.is_lexical) return false;`) rather than
in each caller, which is the same lesson Phase 431 wrote down from the other
side: a table consulted in two places has to hold the whole answer, or the
third caller derives it again and gets a third answer.

**Measured after:** test262 `language/expressions/delete` 62 → **65** of 69,
the three gained being exactly the three predicted above and nothing lost in
the full 15,686-test run (`built-ins/Object` 3,327 of 3,411 unchanged,
`built-ins/AggregateError` 22 of 25 unchanged). Of the four still failing in
that directory, all four are `super`-property deletes (`Expected a
ReferenceError`) — a separate gap, not a delete of a binding.

**Correction to row 14's text.** It said the last four `AggregateError` tests
"need `Proxy`, `$262`, or a deletable global". Measured on this branch with
the fix stashed: three fail, and they are the `Proxy` and `$262` ones
(`newtarget-proto-custom.js`, `newtarget-proto-fallback.js`,
`proto-from-ctor-realm.js`) — 22 of 25 both before and after, so the
"deletable global" clause was already stale and this fix does not move that
row. The number the row was written against is not the number `main` gives.
