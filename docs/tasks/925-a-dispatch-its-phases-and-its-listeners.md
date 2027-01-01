# A dispatch, its three phases and its listeners, by three implementations

**A dispatch, its three phases and its listeners** since Phase 925 ([phase](docs/phases/925-a-dispatch-its-phases-and-its-listeners.md), [finding](docs/findings/925-what-a-dispatch-agrees-on.md)): the tenth differential here, and the first that asks about **order** — `dispatchEvent`. Capture outside-in and bubble inside-out; a target's listeners in registration order, a listener registered twice running once, and a capture listener before a bubble one at the target; `stopPropagation` ending the walk but not the target's list, `stopImmediatePropagation` ending both; `preventDefault`, the return value and `defaultPrevented` on cancelable and non-cancelable events; `{ once: true }` and the `AbortSignal` option; a listener added or removed while the event is dispatching; `composedPath`, `currentTarget` against `target`; an event dispatched from inside its own dispatch (`InvalidStateError`); `CustomEvent` and the constructor's defaults; and the three throws.

200 pages of ten three-deep hosts, ten to fourteen questions each from 28, **every question owning an element and an event type** so no question can see another's listeners. The run is **4,448 answers graded, 0 excluded, 0 disagreements**: the third lane in a row with nothing to fix, and the ledger is empty on purpose — a floor under dispatch order.

The lane's own lesson is recorded in the finding and enforced by the corpus: **a listener that throws is an uncaught page error and does not propagate out of `dispatchEvent`**, so a question with a broken listener answers `''` and agrees with itself in all three implementations. Every listener body is wrapped so a throw becomes an entry, and every journal opens with `start`, so an empty log cannot pass for an answer.

**Still open:** shadow-DOM retargeting and `composedPath` across a boundary (the two references disagree), `passive` scrolling behaviour, and user-acted events (`isTrusted`), none of which this lane can grade.

## Files

`tools/computed/events_corpus.py`, `tools/computed/diff_events.py`, `tests/computed/events-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

DOM §2.9 (`Event`), §2.1 (`addEventListener` and the listener list), §2.8 (`dispatchEvent` and its phases), UI Events §3.1 (`CustomEvent`), §3.3 (the `AbortSignal` option), `docs/phases/925-a-dispatch-its-phases-and-its-listeners.md`

## Note

`make diff-events` is the lane against its (empty) ledger; `python3 tools/computed/diff_events.py --verbose` prints every graded answer with the question that produced it. The corpus is 200 cases at seed 1, every question owns an element and a type, and `grading.vacuous()` fails the run on a question that is the same exception in all three implementations.
