# Finding 1778: the traps were never asked

`CopyDataProperties` is one algorithm with two call sites in the engine — the
object literal's `{...source}` and the destructuring pattern's
`({...rest} = source)` — and it read the source's own property table where the
standard asks the source two questions. A proxy has no table to read, so both
call sites answered nothing at all for a proxy, and nothing noticed.

## 1. The table instead of the algorithm

The engine's `is_own_enumerable_for_copy` (`src/js/JsEval.cpp`) knew the shapes
it had been taught: a string's indices, a `String` wrapper's, an array's
non-hole indices, a cell's property map with its `Enumerable` bit, and an
exotic's `computed_property`. A proxy is none of those; it is a cell with a
handler and a target, and its own keys live wherever the handler says. Its
answer was therefore always `false`, so §7.3.24 step 6.c.ii's test failed for
every key and the loop copied nothing.

The key *list* was right, which is what hid it: `source.own_keys()` already
went through `[[OwnPropertyKeys]]` and returned the trap's strings, so a page
that only watched `ownKeys` saw its trap run and its keys arrive. Only a
descriptor or a `get` trap showed the hole, and neither was ever called:

```
var seen = [];
var p = new Proxy({}, { ownKeys: () => { seen.push('ownKeys'); return ['a']; },
                        getOwnPropertyDescriptor: (t, k) => { seen.push('gopd:' + k);
                            return { value: 1, enumerable: true }; },
                        get: (t, k) => { seen.push('get:' + k); return 9; } });
({ ...p });
seen.join('|')        before: "ownKeys"                      Node v22.22.3: "ownKeys|gopd:a|get:a"
```

Symbols were a second hole of the same kind: the engine's symbol keys came
from the property table too, so a proxy whose `ownKeys` returned a symbol
spread that symbol not at all.

## 2. Why nothing noticed

No suite spread a proxy, and no fixture page destructured one. `built-ins/Proxy`
was 308 of 310 after Phase 1323 and is measured through the thirteen traps
asked *by name* — `Reflect.ownKeys(p)`, `Object.getOwnPropertyDescriptor(p, k)`,
`p[k]` — every one of which passes through `js_proxy_*` directly. The
algorithm that calls three of them in a row, through `CopyDataProperties`, was
nobody's case. test262 had the six, and the six are what said so.

## 3. The order is part of the answer

§7.3.24 asks per key, not in two passes: descriptor, then value, then the next
key. An implementation that collected all the descriptors first and the values
after would agree on every value and differ in the order a page's traps run —
which is observable, and which the suite pins (`ownKeys|gopd:a|get:a|gopd:b|get:b`).

## 4. What the fix leaves

A plain object's answer cannot move: the table path is unchanged, and the
suite's last three answers (`{...'ab'}`, `{...5}`, `{...[,1]}`) are the ones
the table path gave before. The proxy branch costs one descriptor per key,
which is the object §7.3.24 asks the proxy to build; there is no cheaper way to
ask a proxy whether a key is enumerable.

The two private-field cases this phase measured but did not mend are the
reverse of this one: test262 says a `TypeError`, V8 does not throw it, and this
engine is with V8 and says why in `JsValue::define_private`. Following the
corpus there would mean leaving the oracle the rest of the tree is measured
against, so it is a row rather than a mend
([task](../tasks/1778-a-private-field-on-a-nonextensible-object.md)).
