# Finding 590 — the property and the binding came apart

Phase 590. Status: **fixed.**

## 1. What was wrong

Phase 436's clause described the symptom exactly and the layer not at all:

```
delete globalThis.document   // true
typeof document              // "object" — the name still answers
```

A page's names lived in two stores. The global environment record held
`globalThis`, `self`, `window` and the page `document` as bindings; the Window
interface's setup put every member — `alert`, `print`, `history`, `document`,
`closed` — on `Window.prototype`. `delete` removed a binding and answered
`true`, and the prototype kept the name alive. The clause blamed
`dom::attach_window`, and that was right in spirit and wrong in address: the
fix is not to teach the record about page globals but to give the window the
own properties Web IDL §3.6.3 says a `[Global]` interface's instance has, and
take the names back out of the record.

## 2. Three traps behind one clause

**The collector kept the document's listeners alive through the binding.**
The first cut moved the members, took `document` out of the record, and
`gc_keeps_state_reachable_only_from_listeners_and_frames` answered `initial`
where it wanted `live:1`: a click listener stopped firing after a collection.
The `document` binding was a root the collector walked to reach the
document's script-object cell, and `JsObject::trace`'s DOM walk of that cell
is what marked every element wrapper — each wrapper carrying the listener
store its `addEventListener` filled. With the binding gone the cell was
balanced (handles 0, seen 0), unreachable, and collected; `document`
afterwards answered through a fresh stateless wrapper whose listener store
was empty, and nothing threw anywhere. An instrumented dump of every
DOM-backed cell's handle count showed the balance; the difference from the
baseline showed the document cell at `2/1` there and `1/1` here. The
interpreter now holds the wrapper (`m_document_object`), C++ storage the
collector counts as a root, and the listener tables survive.

**The detached-window stamp wrote into the accessor's getter slot.** With
`closed` an own accessor of the window, `note_iframe_connected`'s
`properties["closed"] = boolean(true)` stopped being a shadowing data
property and became a write into `PropertyMap::operator[]`'s value slot —
which for an accessor entry is the *getter*. The detached iframe's window
then answered `undefined` for `closed` and its own descriptor showed neither
value nor getter. `operator[]` is `entry(name).second`, a fact worth knowing
before stamping any name that an interface may have made an accessor. The
stamp is `define_property("closed", boolean(true), 0)` now.

**An accessor-only replacement check let a no-op stub shadow the test
harness.** The var hoist may replace a moved member (§8.1.1.6.1: a `var`
replaces a configurable own property whatever kind it is), and the first
check replaced only *accessor* entries. `print` is a moved *data* method —
the interface's no-op dialog stub — so `var print` kept the stub, the
test262 harness's prelude (`typeof print === 'undefined'` → skip) never
installed its console shim, and every async test in the suite failed with
"the async test did not complete" while every other floor stayed green:
**13,087/15,686** against the tree's usual **15,390**. The bits that matter
are the entry's, not its kind's: the check is `FromGlobalInterface` alone
now.

**The cross-origin table answers before the same-origin map does.** With
`document` an own property of every window, `hasOwnProperty` on a
*cross-origin* window said `true` — the raw property map answered before the
cross-origin question was asked, and `WindowExotic::has` (which implements
§7.2.3.5's exposed set exactly) ran after the wrong answer had already been
found. `has_own_property` now asks the exotic first and refuses the map
whenever `cross_origin_own_keys` says the object is cross-origin, so the
own-property answer is the exposed table and nothing else. The
`cross_origin_windows` suite caught it — locally green on every run because
the check order was read, not run; CI ran it.

## 3. What the shape is

The window owns its interface's members; `Window.prototype` answers
`["constructor"]`. Four members are [LegacyUnforgeable] — §7.2.2's `window`,
`document`, `location`, `top` — own accessors with the Configurable bit
cleared, so a delete refuses and an assignment detaches nothing. The rest
are own and configurable, deletable with `true`. `globalThis` is an own data
property `{writable, non-enumerable, configurable}`. The record holds none
of these names; a script `var` or function takes a configurable moved
member's name over, Node-shaped, which is what suites 404/431/436 encode and
what the harness prelude quietly relies on.

One divergence is deliberate: §8.1.1.6.1 would leave a non-configurable own
property alone in the face of a `var`, so `var top` in a browser keeps
`window.top`; jsdom replaces it, and the engine follows jsdom, its DOM
oracle. The finding records the choice rather than claiming the spec.

## 4. How it was seen

The listener loss looked like a GC bug and was dressed like one: the first
suspect was the environment walk's new mark, then the property-map's
iterator-erasure loop, then the payload counts. The `+535` cells that the
iterator-helpers suite's leak assertion tripped over in one early build were
the same island seen from a suite that counts. What moved the search was a
dump of `handle_count` against `gc_seen` for every DOM-backed cell — every
number balanced, which meant the collector was *right* and the reachability
was the question. The rest is the lesson Phase 436's finding already wrote
down: a fix that moves nothing is evidence about the other half of the rule.
