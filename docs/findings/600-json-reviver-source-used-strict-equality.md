# Finding 600: Reviver source matching treated opposite signed zeros as equal

`internalize` in `src/js/BuiltinsJson.cpp` compared a property's current
value with the parser's recorded value using `strict_equals`. Strict
equality equates `-0` and `+0`, but InternalizeJSONProperty requires
SameValue. If an earlier reviver changes the sign of a later zero, that
later callback must receive an empty context, not the original text.

For example, parsing `{"first":1,"target":-0}` with a reviver that sets
`this.target = 0` while visiting `first` incorrectly passed `{source:"-0"}`
when visiting `target`. The same error occurred in the opposite direction,
for array elements, after underflow to signed zero, and through a getter.

Replace the comparison with the existing `js_same_value` helper. It
preserves ordinary value equality while distinguishing signed zeros. No
change to parsing, source recording, traversal or property write behavior.

The 62-check suite fails 18 checks on the saved base and passes all 62 on
the fixed engine and Node v26.13.1. Node v22.22.3 has a separate four-case
object-property quirk and is not the authority for those expectations; the
pinned standard explicitly requires SameValue. The selected test262 JSON
corpus is unchanged at 140/166 because it has no signed-zero source mutation
case at the pinned revision.

See [Phase 600](../phases/600-json-reviver-same-value.md) for references,
reproduction and broader verification.
