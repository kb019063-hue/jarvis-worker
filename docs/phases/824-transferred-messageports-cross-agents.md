# Phase 824 — Transferred MessagePorts cross agents, and messageerror

Row 23's remainder, and the only part of it that needs the engine: a
`MessagePort` listed in a message's transfer list is carried now (HTML
§2.7.5's list takes ports alongside buffers), the sender's own endpoint goes
inert the moment the packet is whole, and a packet that will not materialize
on the receiver fires `messageerror` instead of a message. Node v22.22.3 was
probed for every wording the writer can answer (`/tmp/ports/p1`–`p7.js`):
the whole list is still validated before the value is read, per item in
kind → source → detached → duplicate order, and no script can build a
failing *receive* — every refusal is synchronous on the sender — so the
read side is implemented per spec and pinned white-box by suite 824.
`structuredClone`'s own transfer machinery (`BuiltinsObject.cpp`) is a
separate path and stays out of this phase; Node accepts a port there, and
finding 824 records the gap.

## The fix

1. **The writer takes ports (`src/js/JsOps.cpp`)** —
   `StructuredCloneWriter` gained a listed-ports map beside the packet.
   A port in the transfer list writes a `Kind::MessagePort` node whose
   `ref` indexes `JsStructuredClone::transferred_ports` (the state rides
   the packet, as the refactor commit arranged); a port in the message but
   *not* in the list is refused in the message's vocabulary —
   `Object that needs transfer was found in message but not listed in
   transferList` — which is Node's sentence, not the old
   `A MessagePort could not be cloned.` The transfer-list overload scans
   each item in order: kind (a non-port non-buffer stays
   `Found invalid value in transferList.`), then the source port
   (`Transfer list contains source port`), then detachment
   (`MessagePort in transfer list is already detached` — closed, or the
   object already moved), then the duplicate
   (`Transfer list contains duplicate MessagePort`). When the packet is
   whole, every listed endpoint is neutered: its `object` is emptied under
   the state's mutex, which is what makes the stale sender's `postMessage`,
   `start`, `close` and `onmessage` assignment silent no-ops (Node keeps
   the channel alive through the far end — probe p1).

2. **The reader re-homes (`src/js/JsOps.cpp`)** —
   `js_read_structured_clone` now answers `false` instead of throwing past
   a bad packet. The `Kind::MessagePort` case spends its slot first (a
   second read of the same packet finds the slot empty and fails — that is
   one way a real packet reaches `messageerror`), then materializes a fresh
   `MessagePort` in the *receiving* realm and re-homes the state under the
   mutex: new `object`, `realm_id`, `agent_loop`, `post_to_agent`.

3. **Cross-agent delivery is two hops (`src/js/DomWindowBindings.cpp`,
   `src/js/Worker.cpp`, `include/litebird/js/JsOps.hpp`,
   `include/litebird/js/Worker.hpp`)** — `MessagePortState` carries the
   agent that owns it (`agent_loop`) and a poster to that agent
   (`post_to_agent`, the new `post_to_current_agent()` in `Worker.cpp`,
   which wakes a worker's `m_cv` through the shared owner-loop state).
   `queue_message_port_delivery` compares the endpoint's loop with
   `EventLoop::default_loop()`: same agent → the rooted message task as
   before; another agent → a neutral pump task (a `shared_ptr`, no
   `JsValue`) posted through the poster, which re-enters the queue *on the
   owning thread* and only then posts the rooted task. `JsRootSet` roots
   on `Heap::default_heap()`, so a JsValue root must never cross agents —
   the two-hop design is what keeps that true while a port's queue crosses
   threads the moment the port does.

4. **messageerror at every read site (`src/js/DomWindowBindings.cpp`,
   `src/js/Worker.cpp`)** — a `false` from the reader dispatches
   `messageerror` (an `Event`, not a `MessageEvent`) instead of a message:
   at the receiving port (property handler *and* listeners), at the
   window, at the page's `Worker` object (`onmessageerror`), and at the
   worker global (`onmessageerror`). The four sites share one rule: a
   packet that will not materialize is never a message.

5. **The pins** — suite 640's port-refusal check and suite 691's
   non-transferable-port check flip with the contract (640 now pins the
   ride, the inert sender and the surviving channel; 691 pins the
   unlisted-port refusal in Node's "needs transfer" sentence). Suite 824
   pins the writer's port vocabulary — unlisted, duplicate, source,
   closed — and the read side white-box: a hand-built clone with a port
   slot that does not exist goes through the real queue and must answer
   with `messageerror` (property and listener), never a message, and must
   leave the port carrying the next packet.
