# Array reflection still defines a plain index through Set.

**Done in Phase 629 (finding 629).** Phase 617 found that
`Reflect.defineProperty` on an array hole invoked an inherited setter and
failed to create an own property; the plain-attributes shortcut also accepted
configurable:true on a sealed dense index. Growing beyond readonly length
threw even with Reflect's false-returning mode. JSON bypassed this path,
but direct Object/Reflect definitions still needed validated own-index
semantics.

Phase 629 validates a real array index's own descriptor before any storage
mutation, completes missing fields according to property existence/kind,
and only grows length after success. All-true data descriptors share Array
methods' own-index storage writer. Explicit attributes/accessors use the
map, with bounded nearby dense holes and sparse storage for huge gaps.
A narrow Set guard makes later sparse assignments honor those own mapped
descriptors. Arguments and the array-length descriptor algorithm are not
changed.

The 472-check standalone suite agrees with Node v22.22.3; the saved base
fails 72 checks. Paired test262 remains 4,842/5,024 across the relevant
Object/Reflect/Array/JSON directories, with zero gains/losses. This closes
the index-definition defect, not the broader array-length/descriptor family.

## Files

`src/js/BuiltinsObject.cpp` (`define_array_index_descriptor`),
`src/js/JsValue.cpp` (mapped sparse index Set guard),
`tests/suites/629-array-reflection-defines-own-indices.cpp`.

## Described in

Phase 617 / finding 617; [Phase 629](../phases/629-array-reflection-defines-own-indices.md),
[finding 629](../findings/629-reflected-array-indices-went-through-assignment.md).

## Note

Closed for the reported index-definition operation. Partial descriptor
attributes, sealed/frozen no-ops, sparse accessors and Object's throwing versus
Reflect's false-returning mode are covered. Array-length descriptor behavior
remains a separate task.
