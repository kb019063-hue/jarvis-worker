# Finding 925 — what a dispatch agrees on

Status: **closed — nothing to fix**, and the third lane in a row to say so. The
lane is Phase 925's (`docs/phases/925-a-dispatch-its-phases-and-its-listeners.md`):
200 pages, **4,448 answers graded, 0 excluded, 0 disagreements, 0 unanswered, 0
refusals**, over 28 question shapes about `dispatchEvent`.

jsdom 31.0.0 and Chromium 158.0.0 agree on every graded answer, and this engine
agrees with both. What agrees is the order a browser is judged on, which is the one
place in a DOM where an implementation's answer *is* a sequence:

- **The three phases**: a target's listeners run at `eventPhase` 2, its ancestors'
  bubble listeners at 3 in inside-out order, and the capture ones at 1 in
  outside-in order — `oc1, mc1, b2, m3, o3` on a three-deep chain.
- **Listeners at one target** run in the order they were registered, a listener
  registered twice runs once, and a **capture listener runs before a bubble one at
  the target** however they were registered.
- **`stopPropagation`** ends the walk but not the target's own listener list;
  **`stopImmediatePropagation`** ends both.
- **`preventDefault`** on a cancelable event makes `dispatchEvent` return `false`
  and `defaultPrevented` true; on a non-cancelable one it is inert and the return
  value is untouched; `returnValue` is the same fact the other way round.
- **A listener's lifetime**: `{ once: true }` unregisters after one dispatch, a
  `{ capture: true }` object option orders like the boolean, `removeEventListener`
  during the dispatch takes effect for the *next* one, a listener added during the
  dispatch by the listener that is running does **not** run for it, and an
  `AbortController` that is aborted removes the listener (an already-aborted signal
  never adds it).
- **The event**: `composedPath()` from the target to the window, `currentTarget`
  against `target` at an ancestor, the constructor's defaults
  (`false,false,false,false,0,null,false,false` — bubbles, cancelable, composed,
  defaultPrevented, eventPhase, target, isTrusted, …), `CustomEvent.detail`, an
  event dispatched from inside its own dispatch throwing `InvalidStateError`, and
  `dispatchEvent({})` and `addEventListener(t, 5)` throwing `TypeError` while an
  empty type is accepted.

## The lane's own lesson

**A listener that throws is an uncaught page error and does not propagate out of
`dispatchEvent`.** A question whose listener throws answers `''`, and `''` agrees
with itself in all three implementations: vacuous agreement with a cause Phase 860
did not have. The probe caught it (eight of twenty-five questions answered nothing
in *both* references), and the lane closes it twice over — every listener body is
wrapped so a throw becomes an entry, and every journal opens with `start` so an
empty log cannot pass for an answer. Any future lane that dispatches an event should
do both.

## Three clean lanes, 13,247 answers

Phase 881 found nothing in the walkers, 913 nothing in the objects a tree hands out,
and this nothing in dispatch. The DOM surfaces a page's script leans on are the
same in this engine as in two independent implementations, answer for answer.

The defects the project has found live elsewhere, and ten lanes now say where: the
**cascade and the serialiser** (806, 814, 847, 853, 894), the **strictness of a
refusal** (853's `insertRule` rows, 859's `Attr` boundary), and **missing methods**
(894's `extend`). And the next oracle worth building is not another object model:
it is a question where these two references **disagree**, which is where a third
opinion matters and no expectation exists yet.

## Rows

None. Nothing here is fixed or opened.
