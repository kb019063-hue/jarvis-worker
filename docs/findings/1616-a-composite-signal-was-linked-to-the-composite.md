# Finding 1616: two rules the `dom/abort` family asks for

Both found by vendoring `dom/abort` (Phase 1616), not by reading. Each is one
subtest of 37; the other 35 pass, which is why neither shows up anywhere else
in the tree's scoreboards.

## 1. `AbortSignal.any()` adds its algorithm to the signal it was handed

DOM's `AbortSignal.any(signals)` first builds a list of **native** signals: a
source that is itself a dependent signal is replaced by the signals it depends
on, and the abort algorithm goes on the origin. The engine adds it to whatever
it was handed (`setup_abort_signal`, `I.static_method("any", …)` —
`state_of<AbortSignalState>(source)->algorithms.push_back(...)`), so a
composite of a composite hangs off the composite.

## 2. `signal_abort` runs the algorithms before it fires the event

`signal_abort` (`src/js/DomEventBindings.cpp`, ≈L1858) moves and runs the
signal's abort algorithms, then calls `fire(realm, signal, "abort")`. DOM's
"signal abort" steps are the other way round: step 5 is *fire an event named
abort at signal*, step 7 is *for each algorithm, run it*. The event at the
signal a page is listening on is therefore the last thing to happen, not the
first.

## Why the failure reads `41230`

The test links five listeners, `signals[0]` being the controller's own:

```js
signals.push(controller.signal);                    // 0
signals.push(AbortSignal.any([controller.signal])); // 1
signals.push(AbortSignal.any([controller.signal])); // 2
signals.push(AbortSignal.any([signals[0]]));        // 3
signals.push(AbortSignal.any([signals[1]]));        // 4  ← a composite of a composite
```

With rule 1 missing, signal 4's algorithm sits on signal 1. Walking the code
above from `controller.abort()` reproduces the engine's answer exactly:

| step | what runs | listener output |
| :--- | :--- | :--- |
| `signal_abort(0)` | moves `[a1, a2, a3]`, event still to come | |
| `a1` → `signal_abort(1)` | moves `[a4]` | |
| `a4` → `signal_abort(4)` | no algorithms, fires | `4` |
| back in `a1` | fires at 1 | `1` |
| `a2`, `a3` | fire at 2, 3 | `2`, `3` |
| back in `signal_abort(0)` | fires at 0 | `0` |

`41230`, the string the harness reported. The standard's `01234` needs **both**
rules, and each one alone does not get there:

- rule 2 only (event first, no flattening): `0`, then 1's event before its own
  algorithm 4 → `01423`;
- rule 1 only (flattening, algorithms first): 4 moves onto signal 0's list, all
  four run before any event → `12340`.

So the row is one defect with two halves, not one of them; a fix that changes
`signal_abort`'s order and stops there leaves the test failing, which is worth
saying because the order is the half that is tempting to fix alone.

## 3. A detached frame's timeout signal still aborts

`AbortSignal.timeout(delay)` schedules on `EventLoop::default_loop()` capturing
a `Realm*` and guarding on `realm->alive`. Removing the `<iframe>` that made the
signal does not stop that timer, so the signal aborts after its frame is gone —
`event.any.js`'s neighbours pass while `abort-signal-timeout.html`'s single
subtest reaches its `unreached_func`. `realm->alive` is the wrong question: the
timeout belongs to a document that is no longer in any window's tree, and the
HTML processing model stops running a detached document's tasks rather than
waiting for the realm to die.

This is the same boundary as the two rows about a removed frame's canvas and its
accessors, and as the settle rule of #1049; it is filed as a row of its own
rather than fixed beside them because none of that code is here.

## Files, for whoever takes them

`src/js/DomEventBindings.cpp` — `signal_abort`, `setup_abort_signal`'s `any` and
`timeout` — which #1515 (Redstart) names for the fully-active rule. That is a
different function of the same file: whoever lands second merges `main`.
