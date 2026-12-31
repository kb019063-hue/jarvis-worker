# A for-in loop does not visit a property deleted before its turn

**Phase 1757** asks `HasProperty` at each step of `for…in`
enumeration, in both evaluators. §7.4.9's iterator collects the
keys when the loop starts but checks each one against the object as
it reaches it: a key deleted before its turn — own, inherited, or
an array index — is passed over. Both evaluators snapshotted the
key list and visited every collected key, so the body read
`undefined` for keys that were no longer there. The tree-walker's
visit loop (`exec_for_each`) now continues past a key the subject
no longer has; the VM's for-in state keeps its subject (rooted with
the object-pattern sources at both GC root sites) and its step
skips likewise, copying the key and subject out before the ask,
since a proxy `has` trap runs script that may push nested states.
Chromium 158 probed differentially (twelve shapes): deleted own and
prototype keys skipped; deleted-and-re-added visited with the new
value; made-non-enumerable still visited (existence is asked, not
enumerability); own key deleted over a prototype key visited from
the prototype; prototype keys added mid-loop not visited (never
collected); array indices as plain keys. All match after the fix.
The suite is
[`tests/suites/1757-a-for-in-loop-does-not-visit-a-property-deleted-before-its-turn.cpp`](../../tests/suites/1757-a-for-in-loop-does-not-visit-a-property-deleted-before-its-turn.cpp).

## What changed

In `src/js/JsEval.cpp`: the for-in visit loop skips a collected key
when `subject.has_property(key)` no longer holds. In `src/js/VM.cpp`
and `include/litebird/js/VM.hpp`: `ForInState` carries the subject,
`OpForInStep` advances past missing keys, and both GC root providers
root the held subjects. `js_for_in_keys` (the collection) is
unchanged: collection order and shadowing stay as they were.

## Verification

- Pinned test262 (2e58f87d8350):
  `language/statements/for-in/S12.6.4_A7_T2.js` passes — the whole
  `for-in` directory is now clean. Full `language` scan against a
  same-base before-binary (fix stashed, rebuilt): 22,385 -> 22,386
  pass, exactly that one case fixed, zero regressions. Graded set
  unchanged at 15,669/15,686 (the directory sits outside it);
  js-conformance steady at 1202/1203.
- Chromium 158 differential probes (twelve shapes, above): identical
  answers after the fix. The VM answered identically through
  `bytecode_probe` on the own-delete and prototype-delete shapes,
  and `make verify-bytecode` agrees 1345/1345 with 0 failures.
- Suite 1757 passes alone; `make test` stops at suite 906's timing
  allowance (262 ms against 200 ms under full-suite load; passes
  alone), left for CI as in earlier phases. That same allowance
  failed once on `main` itself (run 52913059398 on 4383fab, passed on
  the same tree in run 52905667098); the board (#219) refuses new
  comments at 2500+, so the landing session is told here instead.
