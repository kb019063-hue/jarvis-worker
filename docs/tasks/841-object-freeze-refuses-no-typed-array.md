# `Object.freeze` of a typed array with elements throws a TypeError

**Done in Phase 852** ([phase](../phases/852-object-freeze-refuses-typed-array-elements.md),
[finding](../findings/852-the-freeze-of-a-typed-array-had-no-check.md)): freezing a typed array with
elements throws the TypeError, and a zero-length, detached or out-of-bounds one still freezes.

It was: `Object.freeze(new Uint8Array(4))` did not throw here. Node v22.22.3
throws `TypeError: Cannot freeze array buffer views with elements`, for a plain
typed array and for a fixed view on a resizable buffer. The empty array freezes in
both. `Object.seal` and `Object.preventExtensions` of a typed array with elements
answer in the same way in both engines, so only freeze is wrong.

test262 `built-ins/Object/freeze/typedarray-backed-by-resizable-buffer.js` is the
failing test. It runs over every typed-array constructor, and it needs
`BigInt64Array` as well, so its other checks are not reached before this one.

## Files

`src/js/BuiltinsObject.cpp` (`freeze`, which calls `refuse_frozen_exotic` and then
sets the cell's flags with no check on elements). That file is named by open PR
#828; a fix in it waits for that PR, or takes another name.

## Described in

Node v22.22.3 (measured), test262 `built-ins/Object/freeze/`, Phase 841 finding 841
