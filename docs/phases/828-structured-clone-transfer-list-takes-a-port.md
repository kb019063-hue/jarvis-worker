# Phase 828 — structuredClone's transfer list takes a port

Row 28's remainder, and the gap Phase 824 recorded for this sink: Node
v22.22.3 accepts a `MessagePort` in `structuredClone`'s transfer list — the
endpoint moves to the returned clone — where this engine still answered
`Found invalid value in transferList.` The same probes
(`/tmp/sc1`–`sc8.js`, Node v22.22.3) pinned the rest of the surface: the
option-conversion TypeErrors in Node's exact sentences, the list's
refusals in the message path's own words (Phase 824 probed them there),
a listed port the value never mentions neutered anyway with no clone to
take it, and a failed clone leaving every source attached (Phase 670's
rule, now for the port too). The row's other two named items — the
detach-on-failure and the refusal wording — were already closed by Phase
670; the task file now says so.

## The fix

1. **The list reserves ports (`src/js/BuiltinsObject.cpp`)** —
   `CloneState` gained a port slot beside the reserved buffers: the
   original object, the `MessagePortState`, and the clone the walk will
   build. `reserve_transfer_buffers` answers each entry kind first
   (a `MessagePort` or an `ArrayBuffer`, else `Found invalid value in
   transferList.`), then liveness (`MessagePort in transfer list is
   already detached` — closed, or the object already moved), then the
   duplicate (`Transfer list contains duplicate MessagePort`), per item in
   list order — the message path's sentences, which Node gives at this
   sink too. There is no source check: cloning the port itself is what
   this sink is for.

2. **The walk moves the endpoint (`src/js/BuiltinsObject.cpp`)** — a
   `MessagePort` in the value graph builds its destination over the *same*
   state (`realm.make("MessagePort", state)`), registered in the `seen`
   map so a second reference is the same clone. A port the list never
   named is refused in the message vocabulary —
   `Object that needs transfer was found in message but not listed in
   transferList`, no trailing period, exactly Node's sentence here as in
   `postMessage`.

3. **The detach step commits the move (`src/js/BuiltinsObject.cpp`)** —
   after the walk succeeds and the buffers are filled, each slot moves the
   state onto its clone under the state's mutex: `object`, `realm_id`,
   `agent_loop`, `post_to_agent` — the same re-homing Phase 824's reader
   performs, minus the agent hop (this sink is synchronous, same thread).
   The far end never notices: its `peer` weak pointer holds that same
   state, so it follows the endpoint to the clone and both directions
   carry (pinned). The stale original object stops answering through the
   identity check Phase 824 gave the port methods. A listed port the value
   never mentions has no clone: the state's object is simply emptied and
   the channel through the far end loses it — Node's answer, pinned both
   ways.

4. **The option sentences (`src/js/BuiltinsObject.cpp`)** — the
   conversion failures take Node's exact words: a non-dictionary options
   bag → `Failed to execute 'structuredClone': Options cannot be
   converted to a dictionary`; a `transfer` that is not iterable →
   `Failed to execute 'structuredClone': transfer in Options can not be
   converted to sequence.`; an entry that is not an object → the bare
   `Value is not an object`. `transfer: undefined` stays no list, and
   `null` options stay an empty dictionary.

5. **The pins** — `tests/suites/828-structured-clone-transfer-list-takes-a-port.cpp`
   runs every sentence and every movement black-box: the three TypeErrors,
   the fresh endpoint with the far end following it both ways, the stale
   original's silence, the unlisted/duplicate/detached refusals, the mixed
   port-and-buffer list, the failed clone's attached sources, and the
   listed-but-unused neuter — with a fresh channel as the control that
   silence means the transfer and not the loop.
