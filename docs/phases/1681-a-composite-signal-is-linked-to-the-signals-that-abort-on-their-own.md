# A composite signal is linked to the signals that abort on their own

**Phase 1681.** `AbortSignal.any()` made a signal that listened to what it was
handed. DOM makes a **composite** one instead: the signals it depends on are
first flattened to those that can abort by themselves, and the composite is
added to each of their *dependent signals*. So `any(any([s]))` depends on `s`,
never on the first composite, and when `s` aborts it is `s` that fires first,
then every composite made from it in the order they were made: `01234` in WPT's
five-listener case, where this engine answered `41230`.

Row: [`ROADMAP.md`](../../ROADMAP.md) row 37 ("WPT everywhere"), whose vendored
`dom/abort` family found it, and the composite half of
[task `1616`](../tasks/1616-what-the-dom-abort-family-reveals.md). Finding:
[1681](../findings/1681-the-composite-was-linked-to-the-composite.md).

## What was wrong

Two rules, in `src/js/DomEventBindings.cpp`, and finding 1616 measured that
**either one alone still leaves the subtest failing**:

1. `AbortSignal.any()` pushed an abort *algorithm* onto each signal of its
   argument. An algorithm runs inside the aborted signal's own abort, and this
   engine ran a signal's algorithms **before** firing its `abort` event, so a
   composite's event came before the origin's (`41230`), and a composite of a
   composite sat behind its intermediate.
2. `signal_abort` never marked a signal's dependents: there were none. A
   listener on the origin could not see the composites already aborted, which
   is what `Dependent signals are marked aborted before abort events fire`
   asks.

## What changed

- `AbortSignalState` carries DOM's three facts: `linked` (is this a composite,
   even one made from an empty list), `sources` (the signals it depends on,
   already flattened) and `dependents` (the composites that abort with it, in
   the order they were made). Both lists are marked in `trace`.
- `signal_abort` runs in two passes. First the whole dependent closure is
  **marked** — the signal, then its dependents depth-first — so a listener on
  the origin finds every composite it made already aborted. Then each signal in
  that order runs its abort algorithms and fires its `abort` event: the origin
  first, then its dependents. A plain signal is a closure of one and behaves as
  it did.
- `AbortSignal.any()` builds `sources` by flattening (`linked` members
  contribute their own `sources`), refuses an already aborted member with that
  member's own reason object before linking, and appends the result to each
  source's `dependents`. Its argument goes through `convert_abort_signals`,
  which writes WebIDL's sentences as Chromium does: *The provided value cannot
  be converted to a sequence* for `undefined`, `null`, a number, a string, a
  symbol or `true`; *The object must have a callable @@iterator property* for
  `{}`; and *Failed to convert value to 'AbortSignal'* for a member that is not
  a signal, refused as it is read.

## Verification

- `python3 tools/conformance/run_wpt.py --filter dom/abort`: **36 of 37**, from
  35. `abort-any-not-flattened` came off `tests/wpt/expected-failures.txt` and
  the word off `tests/wpt/README.md`'s table; the one left is the detached
  frame's `AbortSignal.timeout()`.
- `tests/suites/1681-a-composite-signal-is-linked-to-the-signals-that-abort-on-their-own.cpp`:
  24 lines, **identical through `tools/watch/chrome.sh` and through
  `build/litebird`** before the suite was written — the five-signal order
  (`01234`), a chain (`abc`), the reason a composite gives back (the origin's
  own object, and `throwIfAborted` throwing it), a string reason, an already
  aborted member, `any([])`, the marks a listener sees
  (`s1=true s2=true late=true`), a second abort (`1`), two composites in one
  list, and `sequence<AbortSignal>`'s sentences.
- `make diff-events`, `diff-refusals`, `diff-collections`: 0 disagreements,
  ledgers exact. `make dom-conformance`: 678/678. `make js-conformance`:
  1,202/1,203, as on `main`.
- `make test`: 1,423 of the 1,426 suites pass; in one process the run stops at
  a worker suite that waits five seconds for eight concurrent workers
  (`worker_event_target_error_and_message_dispatch`, `directMsg === 'direct-ok'`,
  and on another run `worker_concurrent_startup_nested_and_clean_shutdown`,
  `done === 8`). Both pass alone — the three-suite stretch they live in passes
  as its own shard, as do the 149 suites after it — and Phase 1622 measured the
  unchanged base tree stopping at the same assertion on this two-core sandbox.

**Bite proof.** Reverting `any()` to algorithms alone brings `41230` back and
fails the suite's first line; reverting the two passes in `signal_abort` leaves
`01234` right and fails `marked before events fire` and the WPT subtest.

## Still open

The family's other listed subtest — a removed `<iframe>`'s
`AbortSignal.timeout(5)` still aborts, because the timer guards on
`realm->alive` and a detached document is not a dead realm — stays in
[task 1616](../tasks/1616-what-the-dom-abort-family-reveals.md).
`AbortSignal.any()`'s "suspended" flag (a signal whose document is not fully
active) is not implemented either; nothing in the vendored family asks it.
