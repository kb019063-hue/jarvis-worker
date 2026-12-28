# Finding 610: JSON reviver arrays were walked as enumerable objects

`internalize` enumerated own enumerable keys for every object, including
arrays. InternalizeJSONProperty instead captures an array's length once
and visits every integer index below it, regardless of whether that index
is an own property or is enumerable. Named properties are not visited.

An earlier reviver callback can delete an array element before the array
is walked, grow it with holes, hide an index, add a named getter, or replace
it with a sparse array. The old implementation skipped required callbacks
for holes/hidden indices, could not observe an inherited hole value or a
later-filled hole, and invoked extra named properties it should ignore.

The fix shares the existing child visit/write-back code, but selects a
captured-length index loop for genuine arrays and retains key enumeration
for objects. Arguments use array backing storage internally but remain
objects for IsArray, so they explicitly stay on the object path. Keys are
streamed rather than allocated as a list proportional to array length.

The regression has 29 checks. Node v22.22.3 passes all 29; the saved base
fails 16; the fixed plain engine passes all 29. The pinned JSON test262
corpus remains 140/166, with zero changed statuses: its missing cases need
Proxy, BigInt or realm support rather than this traversal correction.

See [Phase 610](../phases/610-json-reviver-array-indices.md) for the pinned
standard, reproduction and broader validation. Existing write-back and
non-array traversal behavior are not changed by this task.
