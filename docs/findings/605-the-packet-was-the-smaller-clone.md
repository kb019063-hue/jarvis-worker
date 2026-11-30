# Finding 605 — the packet was the smaller clone

Phase 605. Status: **fixed.**

## 1. Two readers of one algorithm

Phase 252 taught `structuredClone` the whole clone set, and the row's note
said the message path's packet clone was "a separate job" — which it was, in
the plain sense that a worker's message crosses a thread and cannot carry a
`JsValue`. But the packet's writer had become a *second, smaller reading* of
HTML §2.7.4: a `Map` crossed in `structuredClone` and refused in
`postMessage`, so an engine had two answers to "can this value cross?" and
the smaller one was the one every worker hit. The fix is not a third path:
the packet's writer and reader now carry the same set, and the suite sends
one packet of every kind through all three senders.

## 2. What the spec reads that a property walk does not

The error was the kind of value whose shape the spec reads *by asking*, not
by copying:

- **The kind is the name `Get` reads** (§2.7.4 step 18.1-18.2), not the
  prototype the cell carries: an own `name` of "RangeError" on a plain
  `Error` clones as a `RangeError`, and an `AggregateError` — whose name is
  none of the seven — clones as an `Error`. Node v22.22.3 answers both the
  same way. A clone derived from `cell->prototype` (the first draft did
  exactly that, mapping it against the realm's eight error prototypes) gets
  the common cases right and the step's fold wrong.
- **The record carries what step 18 reads**: the own `message` — a *data*
  descriptor only, `ToString` of its value — and the accompanying data an
  implementation chooses to attach, which for Node is `cause` alone. An own
  `name`, a script's `extra`, an `AggregateError`'s `errors` list: all stay
  behind. A reflected own-keys walk (Phase 252's same-agent clone) carries
  more than the step reads, which is why the two paths legitimately differ
  and why the suite asserts `Object.keys(clone).length === 0` on an error
  with two extra properties.

## 3. The ordering trap that a probe caught

The first reader built views in the same pass that assigned object
properties — and the writer registers a view's node *before* its buffer's,
so the buffer may sit at any index after it. An object whose property was a
typed array read the view's slot while it was still the placeholder:
`e.data.v` was `undefined` while `e.data.buf` beside it was whole. The probe
that caught it printed eight lines and stopped at the seventh; the fix is a
pass of its own for views, whose only inputs are the buffer nodes the first
pass materialized. Nothing else needs a second pass, because nothing else
holds a node that can follow it.

## 4. The residue the suite was asked not to leave

The suite's worker section broke `automatic_gc_reclaims_churn_without_calling_gc`
— deterministically, and by a margin of 1,135 cells over a test that had
passed with 58,335 standing. The dump (every surviving cell bucketed by
class, payload and agent) showed what the baseline *was*: ~55 agents holding
600-700 cells each, one realm's worth per page or worker any suite ever
made, none of it collectible and all of it counted. The churn loop's first
collection sizes the agent's next threshold at the alive it sees, so whether
the second collection fits inside the loop is a knife-edge against that
total — and one more realm tipped it. The loop runs twice the iterations
now, which is the test tolerating the baseline it actually has; the worker
teardown itself was clean, which the never-run-worker bisect (zero residue)
and the drain of the owner loop's release task (no change) both confirmed.
