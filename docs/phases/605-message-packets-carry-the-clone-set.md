# Phase 605 — the message packet carries what structuredClone carries

Task: the `structuredClone` row's still-open clause — the worker, `MessagePort`
and window `postMessage` path kept its own smaller packet clone; finding 605;
agent Sorrel.

## What was wrong

Phase 66's neutral packet (`JsStructuredClone`, written by
`js_write_structured_clone` and read back by `js_read_structured_clone`) held
primitives, ordinary objects and arrays and refused everything else, so
`window.postMessage`, `MessagePort.postMessage` and `Worker.prototype.postMessage`
threw `DataCloneError` for a `Map`, a `Set`, a `RegExp`, a `Date`, an `Error`,
a `DOMException`, an `ArrayBuffer`, a typed array or a `DataView` — every one
of which Phase 252 taught `structuredClone` itself to clone. A worker could
not send its own `TextEncoder().encode()` result to the page that made it.

## What changed

1. **The packet's clone set is what `structuredClone` clones.** The writer
   dispatches on the keyed collections (a `WeakMap` and a `WeakSet` stay
   refused: `is_keyed_collection` deliberately leaves them out), a `RegExp`
   (source and canonical flags; the clone's `lastIndex` is 0, as HTML §2.7.7
   step 12 makes it), a `Date` (the time value), an `Error`, a `DOMException`
   (name and message), and the byte-carrying types (`ArrayBuffer` bytes; a
   typed array or `DataView` as a reference to the node its buffer writes
   to). The reader materializes each in the receiving realm.
2. **A view arrives over the one cloned buffer.** The writer registers the
   view's node before writing its buffer, and the reader builds views in
   their own pass — the buffer may sit at any index after the view's — so
   two views over one buffer arrive over one buffer, as Phase 252's clone
   keeps the shape.
3. **An error clones as §2.7.4 step 18 reads it.** The kind is the name
   `Get` reads folded to one of the seven: an own `name` of "RangeError" on
   a plain `Error` clones as a `RangeError`, and an `AggregateError`, whose
   name is none of the seven, clones as an `Error`. The record carries the
   own `message` (a data descriptor only; an own accessor stays behind) and,
   as accompanying data, an own `cause` — both non-enumerable on the clone,
   as the constructor defines them. An `AggregateError`'s `errors` list is
   the data the standard only asks a user agent to attach, and Node
   v22.22.3 attaches none of it, so it is not carried either.
4. **A detached buffer is refused, a transferred-away one is not.**
   `buffer_view_info` answers false for a detached buffer, which falls to the
   ordinary refusal; the buffer `ArrayBuffer.prototype.transfer` answers is
   a live buffer and crosses, as Node's answers.
5. **The transfer list is still the separate job.** A non-empty one refuses
   with `transfer lists are not supported.`, exactly as before; ownership
   handoff is the row's remaining clause.
6. **The churn loop of `automatic_gc_reclaims_churn_without_calling_gc` runs
   40000 iterations, not 20000.** Every page and every worker a suite makes
   leaves one realm's worth of standing cells (the dump: ~55 agents holding
   ~600-700 cells each in the baseline), and the first collection sizes the
   agent's next threshold at the alive it sees — at 20000 iterations the
   second collection sat one realm away from not fitting, so a new suite
   with a worker in it failed the test without leaking anything. The
   assertion is unchanged.

## What was measured

- `tests/suites/605-message-packets-carry-the-clone-set.cpp` (628 suites):
  the whole set over `MessageChannel`, the fold of an own-"RangeError" name
  and of an `AggregateError`, `cause` non-enumerable and `extra` dropped,
  cycles inside a `Map` and a `Set`, two views over one buffer, the refusals
  with their messages, the window's own `postMessage`, and the worker path,
  which crosses a real thread boundary (`Map`, `ArrayBuffer`, view, `Date`,
  `TypeError`, `Set` in one packet). Red on the old tree at line 57 with
  `Uncaught DataCloneError: … A Map could not be cloned.`
- Every expected value is Node v22.22.3's, probed with the same expressions:
  `m=true,a`, `s=true,true`, `r=true,ab,gi,0`, `d=true,0`, `err=true,r,0`,
  `buf=true,9`, `v=true,2,true`, `dv=true,4`; the fold and the dropped
  `extra`/`errors` the same.
- js-conformance 1153/1158, dom-conformance 678/678, WPT 9570/9824,
  `make test` 628, cross-origin suite 114 checks: unchanged.
- test262 (pin `2e58f87d8350ad…`): 15,390/15,686 — unchanged.

## Still open

- Transfer lists and ownership handoff: the row's remaining clause.
- A `Symbol` is still refused everywhere (the engine cannot carry one), the
  message wording is the engine's, and Node's `structuredClone` folds an
  `AggregateError` to `Error` exactly as the packet now does while Phase
  252's same-agent clone keeps the kind and its `errors` — the two paths
  follow different readers of the same step, and the row's Note holds.
