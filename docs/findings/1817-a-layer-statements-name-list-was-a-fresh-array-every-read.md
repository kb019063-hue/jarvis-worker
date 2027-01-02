# Finding 1817 — a layer statement's `nameList` was a fresh array every read

**Status: fixed** (Phase 1817).

**Severity:** a script reading `document.styleSheets[0].cssRules[0].nameList`
for `@layer b, a;` got a new, unfrozen plain `Array` on every access:
`rule.nameList === rule.nameList` was false, `Object.isFrozen(...)` was
false, and writes to the returned array took effect on that copy. CSSOM
6.4.13 gives one frozen ObservableArray per rule — the same object every
read, which no write can change.

**Cause.** The getter built `JsValue::make_array(names)` afresh per read and
returned it unfrozen. Its own comment named the gap ("This engine has no
ObservableArray, so it is a plain Array") but stopped at the elements
reading the same; identity and freezing were left unclaimed even though the
engine already had both halves elsewhere — the `cached()` identity slot
(`navigator.languages`, the rule style getters) and the heap cell's
`frozen`/`extensible` bits that freeze takes.

**Fix.** The getter answers through `cached(...)` under the rule wrapper,
freezing the one array it builds. The names, their order and the statement
rule itself are unchanged; the block rule's `name` is unaffected. What
remains unbuilt is ObservableArray itself (observation) — named as such in
the phase, not claimed.

**Beside it, found while claiming:** the row's other written remainders
were already whole on `main` — the `@supports` condition is asked
(Phase 1007) and the `@layer` order decides the computed cascade
(suite 1218) — both re-probed in Phase 1817 and struck in the task file.
The escaped-identifier `@keyframes` name (`@keyframes \31 23` reading back
escaped where the name is `123`) is still open there.
