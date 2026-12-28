# `assign_keys` asked the property cell for the symbols of a native function

**Finding 1131, Phase 1131.** The row
[`Reflect.ownKeys` and `Object.getOwnPropertyDescriptors` leave out
`Symbol.species` on `Promise`, `Array`, `RegExp`, `Map` and
`Set`](../tasks/1101-reflect-ownkeys-leaves-out-symbol-species.md) was found
by Phase 1101 and closed here. The wrongness was one table read through the
wrong door.

A value in this engine keeps its own named properties in one of two places: a
heap cell (`property_cell`), which ordinary objects, arrays, wrappers and
script functions have, or — for a native function, whose few properties are
installed beside its payload — the loose table (`loose_properties`), which is
moved into a cell only when something later needs the function to be a cell
(as its `prototype` materialisation does; `function_cell` "moves its property
table into the cell, and from then on it is stored the way a script function
is"). The symbol keys of a native constructor live in the loose table from
the installer until that move. `Object.getOwnPropertySymbols`,
`js_own_property_keys` and the string side of every key list read through
`own_table`, which takes whichever of the two places holds the properties.
`assign_keys` — the list behind `Reflect.ownKeys`,
`Object.getOwnPropertyDescriptors` and `Object.assign` — alone walked
`object.property_cell()` directly, so on a native function that still kept
its properties loose it saw no symbol key at all.

That is why the defect had the shape it had, and why it hid. The property is
there: `hasOwnProperty`, `in`, the descriptor read and the symbol list all
answer for it. It went missing only from the three built-ins that take
`assign_keys`, and only for the five constructors whose cell is never made
in ordinary work — `ArrayBuffer`'s is, which is why it was "the one
constructor whose `Reflect.ownKeys` does list it". A symbol written on a
native function by hand (`Promise[Symbol('x')] = 1`) went missing the same
way, from all three doors at once: not listed by `Reflect.ownKeys`, not
described by `Object.getOwnPropertyDescriptors`, not copied by
`Object.assign({}, Promise)` — while Node v22.22.3 did all three. Nothing
else moved: for anything with a cell, `own_table` returns that cell's own
table, so the ordinary-object, array, wrapper and script-function answers
are bit for bit what they were, and the `enumerable_only` filter and the
strings-then-symbols order are the same code that was there.

The fix is the one the row's note asks for: `assign_keys` walks
`own_table(object, false)` for the symbol keys, as its three fellow readers
already do. What it pointedly does not touch: the string-key order the
engine answers (`Promise.try`, `allKeyed`, `allSettledKeyed`, `RegExp.escape`
are this engine's own answers, some ahead of Node v22.22.3, and not this
row's question), the species installers themselves, and
`js_own_property_keys`, which was correct and stays correct.
