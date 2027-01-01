# Finding 1812: the spread read the target and not the trap

`Object.keys` on a Proxy has asked its `ownKeys` trap since Phase 1323, and
`Object.assign` and `for…in` go through the same ordinary paths. Object spread
and object rest did not.

`copy_data_properties` is the one §7.3.24 in this engine: the tree-walker's
object literal calls it, and so does the bytecode VM's `OpObjectSpread`. It
wrote the spec's order in its comment — snapshot `[[OwnPropertyKeys]]`, check
each key's live own-enumerability, read with `[[Get]]`, write with
`CreateDataProperty` — and implemented it against the source's property map.
For an ordinary object that is exactly the same thing. For a Proxy the map
belongs to the target, so:

- a proxy over `{}` whose `ownKeys` names two keys spread to `{}`, and never
  asked `getOwnPropertyDescriptor` or `get` at all;
- a proxy over `{x: 1}` whose `ownKeys` names only `x` copied the target's
  `x` (the target's value, not the `get` trap's);
- an excluded key of a rest pattern never reached the trap that would have
  said whether it is enumerable.

Six files of the pinned test262 set measured it, all of them in
`language/expressions/object`, three for spread and three for rest: the trap
order, the `gopd` a non-excluded key gets, the `get` a non-enumerable key does
not, and the order `ownKeys` returns.

The fix is a branch at the top of the helper: when the source is a Proxy, walk
it with `js_proxy_own_keys`, `js_proxy_get_own_property_descriptor` and
`js_proxy_get_with_receiver`, which are the trap entry points the Proxy
implementation already exposes; everything else keeps the snapshot walk, and
both interpreters share the one answer. test262 15,669 → **15,678**, six
gained and none lost.

What the finding says about the engine: a helper that reads a value's own
property map is reading its *target's* map when the value is a Proxy, and no
compiler catches it. The six tests catch it, and they were the only six in the
corpus that asked.
