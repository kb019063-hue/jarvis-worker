# A for-in loop does not visit a property deleted before its turn

**`for…in` collects its keys when the loop starts, but a key deleted
before its turn comes is skipped, not visited.** The enumeration
iterator (§7.4.9 with §14.14.4.3) asks `HasProperty` on the object at
each step and moves past keys that no longer exist — whether the key
was own or inherited, and in array indices as in plain objects.
Litebird's `exec_for_each` (and the bytecode VM's for-in) snapshot
the key list and visit every collected key, so deleting `ba` during
the `aa` iteration still visits `ba` and the body reads `undefined`
for it. Chromium 158 probed differentially: deleted own and
prototype keys are skipped; a key deleted and re-added before its
turn is visited at its collected place with the new value (the
existence ask is live); a key made non-enumerable mid-loop is still
visited (existence, not enumerability, is asked); a prototype key
added mid-loop is not visited (never collected); deleting the key
just visited changes nothing. Measured on the pinned test262
(2e58f87d8350): `language/statements/for-in/S12.6.4_A7_T2.js` — a
nested loop deletes keys of the object the outer loop is enumerating
— fails on this alone. Phase 1706 fixed the completion-value cases
beside it (`language/statements/for/cptn-*`); enumeration is this
task, completion was that one.

## Files

`src/js/JsEval.cpp` (`exec_for_each`'s for-in branch; #1708 and
#1726 also name this file — different regions), `src/js/VM.cpp`
(the VM's for-in, same snapshot behaviour),
`include/litebird/js/VM.hpp` (the for-in state keeps its subject)

## Described in

Phase 1757 / finding 1757; ECMA-262 §7.4.9
(`EnumerateObjectProperties`) with §14.14.4.3; test262
`language/statements/for-in/S12.6.4_A7_T2.js` at the pinned commit.
