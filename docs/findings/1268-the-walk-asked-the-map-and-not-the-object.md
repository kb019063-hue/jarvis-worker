# Finding 1268 — the walk asked the map and not the object

Row 42, `docs/tasks/what-a-function-is-in-small.md`.

The row had carried one sentence for months — *a property of a prototype that
cannot be written does not stop an assignment to the object that inherits it* —
and it read like a corner of `[[Set]]`. It is not a corner. It is the
difference between the two ways this engine makes a property read-only:

```
Object.defineProperty(p, 'x', { writable: false })   refused at every door, right
Object.freeze(p)                                     refused at every door but the walk
```

`freeze` sets a bit on the **object** and leaves the property map's `writable`
bits where they were. Every door that reads a descriptor synthesises
`writable: false` from that bit — `getOwnPropertyDescriptor`, `Object.isFrozen`,
`Object.keys`' order, an own `[[Set]]`, a strict-mode throw. The prototype walk
in `JsValue::set_property` read `it->flags & PropertyMap::Writable` and nothing
else, so the one road that does not go through a descriptor was the one that
missed it:

```js
var p = Object.freeze({ x: 1 });
var o = Object.create(p);
o.x = 2;
console.log(o.x, o.hasOwnProperty('x'));   // Node 22: 1 false;  main: 2 true
```

A second, older shape hid under the same sentence: an array keeps its elements
**beside** the property map, and `length` with them. The walk looked in the map
only, so a frozen array on the prototype was invisible to it — `o[0] = 9` and
`o.length = 5` both grew an own property on the receiver, where the
`defineProperty` reading of the same array was already right because that
property *is* in the map. The `super.x = v` walk (`js_set_with_receiver`) had
the array branch and the frozen bit already; the ordinary `[[Set]]` walk had
neither.

## What it says about the reading

Every rule about permissions here is stated once, in the engine, as *the
descriptor*: §10.1.9.1 step 2.b.i refuses the write when the inherited property
is a data descriptor with `writable: false`. Three walks asking a prototype's
property is one walk written three times, and the bits they ask differ from
each other because each was written against the case that made it fail. The
control that kept the fault hidden is the one that is a *test262* shape: the
suite has `Object.defineProperty`-made read-only properties by the hundred and
a frozen property written through an inheritor by none — the four directories
run here answer 11,143 of 11,392 both before and after, nothing gained and
nothing lost.

## Where it stands

Fixed in Phase 1268 (`docs/phases/1268-a-frozen-property-on-the-prototype-stops-the-write.md`).
A `Proxy` on the prototype is still not asked, because the engine has none;
row 42's other half — async and generator functions having `Function.prototype`
itself as their prototype — is untouched.
