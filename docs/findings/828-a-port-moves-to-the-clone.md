# A port moves to the clone; an option that will not convert says so in Node's words.

# The mechanism

1. **One sink's list, the other sink's sentences.** `structuredClone`'s
   transfer list is a different reader from `postMessage`'s
   (`reserve_transfer_buffers` in `src/js/BuiltinsObject.cpp` reads the
   Web IDL sequence itself), but Node v22.22.3 gives it the same refusals
   for the same entries — probed side by side: a duplicate port →
   `Transfer list contains duplicate MessagePort`, a closed or already
   moved port → `MessagePort in transfer list is already detached`, a
   non-transferable entry → `Found invalid value in transferList.`, a
   detached buffer → `Cannot transfer object of unsupported type.`. Only
   the *source*-port refusal has no twin here, because this sink has no
   sender: cloning the port the list names is the operation. The
   conversion around the list is not shared either: a sequence that will
   not convert is `Failed to execute 'structuredClone': transfer in
   Options can not be converted to sequence.`, a non-object entry inside a
   converted sequence is the bare `Value is not an object`, and a
   non-dictionary options bag is `Failed to execute 'structuredClone':
   Options cannot be converted to a dictionary` — each probed, each
   engine sentence replaced.

2. **The endpoint moves; it is not copied.** The walk builds the
   destination `MessagePort` over the *same* `MessagePortState`
   (`realm.make("MessagePort", state)`), so the state carries one peer
   across the move: the far end's `peer` weak pointer never changes, and
   it follows the endpoint to the clone — both directions pinned
   (`to-clone`, `to-peer`). The stale original object is defeated by the
   identity check Phase 824 gave the port methods: `postMessage`, `start`
   and `close` on it answer nothing and touch nothing, so the channel
   survives the sink that took its end. Nothing about the move is
   committed until the clone is whole: the slots are reserved first (like
   the buffers'), the walk runs, and only the detach step — after every
   failure point — moves the states, under each state's mutex. A failed
   clone therefore leaves the port carrying and the buffer holding its
   bytes (Phase 670's rule, extended).

3. **Listed but unmentioned still transfers.** A port in the list that
   the value never names has no clone to move to: the detach step empties
   the state's object alone. Both directions fall silent — the stale
   original's post never reaches the far end, and the far end's post
   reaches nobody — which is Node's answer (pinned with a fresh channel
   as the control that the loop itself still carries). The endpoint is
   spent with no successor; nothing rolls back, because the transfer was
   granted when the list validated.

4. **What is left.** The engine's message path and this sink now accept
   the same ports with the same sentences; `postMessage`'s cross-agent
   delivery was Phase 824's. A `MessagePort` still cannot come back from
   a *worker's* structured clone into the page through any path this row
   does not already cover — the state re-homing is the same code the
   message reader uses, on the same thread here, so no new failure mode
   was found. The row's stale clauses (detach-on-failure, refusal
   wording) were Phase 670's and are recorded as closed in the task file.
