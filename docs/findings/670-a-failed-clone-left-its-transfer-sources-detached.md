# Finding 670 — a failed clone left its transfer sources detached

Phase 670. The twin of finding 640, on the other sink.

## 1. An operation that failed had already half happened

Finding 640 fixed the message path: validate the list, write the packet, detach
only when it is whole. The `structuredClone` twin kept the old shape. Its list
was checked for kind and duplicates, but liveness — detached, not
transferable — was answered only when the sources were detached, and the
detaches ran one at a time after the value had been read. So
`structuredClone({}, { transfer: [alive, dead] })` refused, threw, and left
`alive` detached: the caller's buffer gone and the error saying nothing about
it. Node v22.22.3 keeps every source attached on every failure
(`alive.byteLength` still 4), and validates the whole list — kind, then
liveness, then duplicate, per entry — before any getter in the graph runs.

## 2. The refusals name the list in the engine's words

The three list refusals answered `a transferable that is not an ArrayBuffer`,
`a transferable that is listed twice`, `a detached or non-transferable
ArrayBuffer`, each with the clone's " could not be cloned." suffix glued on.
Node answers `Found invalid value in transferList.`, `Transfer list contains
duplicate ArrayBuffer`, `Cannot transfer object of unsupported type.` — plain,
without the suffix, because they name the list and not the value. A dead entry
listed twice answers the liveness refusal, not the duplicate's: the duplicate
question is asked of an entry that has already been refused.

The clone's own description of a function — `a function` where Node's is V8's
`function(){}` — is a deeper divergence (the engine's `Function.prototype.toString`
formats as `function () {}` and synthesises without the body), and is rowed
separately; the Symbol already matches.

## 3. A getter that detaches its own source is a no-op, not a refusal

Measured on Node: a graph getter that transfers its own source away mid-clone
lets the outer clone succeed, the source simply no longer there to move. The
engine's sequential detach threw on it. Liveness is a question asked of the
list before the read and of each source at the detach; between the two, a
source that died is skipped, because the packet never owed it anything
(640 §3's rule, read the other way).

## 4. What was left alone

The message path's `Failed to execute 'postMessage' on '…': ` wrap stays — it
is right for the DOM-level refusals — though the three reasons inside it are
now Node's words, as structuredClone's are. The wrap itself is its own row.