# Finding 607: JSON source records followed moved objects

The reviver's source table is keyed by holder identity and property name.
`internalize` correctly checked the current value against the recorded
value, but did this lookup independently at every recursion level. An
object moved by a reviver into another parse location could therefore
recover its descendants' original source records.

For example, while parsing `{"from":{"leaf":1.00},"to":{}}`, the callback
for `from` can set `this.to = value`. The two later visits to `leaf` must
receive different contexts: `{source:"1.00"}` through the original `from`
occurrence and `{}` through the replaced `to` occurrence. The old code
supplied source both times because the leaf's holder identity was the same.

InternalizeJSONProperty explicitly empties the child entry/element records
when a value does not match its parse record. That emptiness propagates
through the entire replacement subtree; object identity cannot restore it.

The fix carries source eligibility through recursion. The root starts
eligible; a child may consult the source table only if its parent matched
its own eligible record. Existing SameValue checks still decide whether
each individual property matches, and eligibility is local to that call,
not a global state that could affect siblings or nested JSON.parse calls.

The 42-check suite passes in Node v22.22.3, fails 40 checks on the saved
base, and passes all 42 after the fix. The pinned JSON test262 corpus is
unchanged at 140/166 with zero regressions; it does not exercise moving
already-parsed containers between occurrences.

See [Phase 607](../phases/607-json-reviver-source-ancestry.md) for references,
reproduction and the complete validation scope.
