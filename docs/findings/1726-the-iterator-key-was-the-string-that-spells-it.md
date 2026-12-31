# Finding 1726: a symbol's key was the string that spells it

Three defects, one cause: nothing distinguished a symbol's property key from
a string.

## 1. The key

`JsOps.cpp`'s `kIteratorKey` was `"@@iterator"`, and a script's `"@@iterator"`
is that same string. The property table is keyed by strings, so both named
one slot: `'@@iterator' in []` answered `true`, `[]['@@iterator']` was
`Array.prototype.values`, and an object whose only iterator key was the
*string* spread into `[...o]` where Node throws `TypeError`. The corpus case
`iteration.dat: no property is named 'Symbol.iterator' or '@@iterator'` had
been failing on this since the corpus was written, and it was the corpus's
only failure.

## 2. The aliases that made it worse

Nine sites defined the literal string `"Symbol.iterator"` (and two, the
string `"@@iterator"` again) beside the symbol, "so both key lookups share
one identity" — so `'Symbol.iterator' in []` was `true` as well, and
`Object.getOwnPropertyNames(Array.prototype)` listed a name no browser has.
`Worker.cpp` even registered `"Symbol.iterator"` as a *symbol key*, which
made the string a symbol for the registry's purposes. A script could not
tell the alias from the symbol, and neither could `Object.keys`.

## 3. The filter that guessed by spelling

`is_hidden_key` and `hidden_key` asked `key[0] == '@' && key[1] == '@'` to
mean "this is a symbol", which hid a script's own `@@anything` property from
`Object.keys`, `JSON.stringify`, `for…in` and `Object.getOwnPropertyNames`:
`JSON.stringify({'@@iterator': 1})` was `{}` where Node writes
`{"@@iterator":1}`. Two engine markers (`@@typedarray-kind`,
`@@typedarray-base`) had the same spelling and were *not* symbols, which is
why the old filter could not simply be inverted.

## The cost that only a block count saw

The first fix asked `js_symbol_from_key` per key. That function builds the
`JsValue` its second argument names, and a `JsValue` costs a string block:
6,000 pushes into an array went from 19 blocks to 12,019 in
`js_string_built_half_a_pair_at_a_time_costs_what_it_writes`, because
`Array.prototype.push` enumerates keys. `js_is_symbol_key` answers without
building the value, and the count is 19 again. A filter that runs per key is
not free, and the suite that counts blocks is what said so.

## What it means

A symbol's key must be a key no string can be. One byte after the `@@` is
enough for the iterator, and it is what `Symbol.iterator`'s slot, its
`[[OwnPropertyKeys]]` answer and every proxy trap around it read today. The
other well-known symbols still carry their names as keys, and the same byte
is the whole of the fix for them — with the bindings' own definitions to
follow, which is why they are a row and not this phase.
