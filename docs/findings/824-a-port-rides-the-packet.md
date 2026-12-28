# A port rides the packet; a packet that will not build is messageerror.

# The mechanism

1. **The list takes ports, in Node's order.** The transfer-list overload
   of `js_write_structured_clone` (`src/js/JsOps.cpp`) walks each item
   before the value is read — kind, source, detached, duplicate — and a
   port that passes writes a `Kind::MessagePort` node into the packet with
   its `MessagePortState` in `transferred_ports`. The refusals are Node
   v22.22.3's sentences (probes p6/p7): an unlisted port in the message →
   `Object that needs transfer was found in message but not listed in
   transferList`; the sending port itself → `Transfer list contains source
   port`; a closed or already-moved port → `MessagePort in transfer list
   is already detached`; the same port twice → `Transfer list contains
   duplicate MessagePort`. Only a whole packet neuters: the listed
   endpoints' `object` is emptied under the state's mutex, so the stale
   sender's methods are silent no-ops and the channel through the far end
   survives (probe p1). Detached-by-move is identity-based: the check
   compares the state's current object with the one the list named, so a
   re-homed endpoint is transferable again and a stale one never is.

2. **The receiver re-homes; a spent slot is a failed read.**
   `js_read_structured_clone` answers `bool` now. Its port case spends
   `transferred_ports[ref]` *before* materializing, then rebuilds a
   `MessagePort` in the receiving realm and takes the state's identity
   (object, realm, agent loop, poster) under the mutex. Spending first is
   what makes a second read of one packet fail — the spec's `messageerror`
   case that no script can otherwise reach: every refusal above throws on
   the sender, synchronously, before any packet exists (probes p1–p7
   never produced one).

3. **The queue crosses threads without a JsValue crossing threads.**
   `MessagePortState` carries `agent_loop` and `post_to_agent`
   (`post_to_current_agent()` in `src/js/Worker.cpp`, waking a worker's
   `m_cv` through the shared `WorkerOwnerLoopState`). A delivery for the
   *other* agent posts a neutral pump — a `shared_ptr`, no JsValue, no
   root — through that poster; the pump runs on the owning thread and
   posts the rooted message task there, where `js_roots` on
   `Heap::default_heap()` is the right heap. Same-agent deliveries are
   the rooted post directly. In-transit states never queue (their object
   was emptied at neuter), and the re-homed receiver queues at once if it
   has already started.

4. **One rule at four read sites.** `false` from the reader is
   `messageerror`, never a message: the port's delivery task
   (`queue_message_port_delivery`), the window's `MessageEvent` path, the
   page's `WorkerObject::dispatch_page_message` (`onmessageerror` +
   listeners), and the worker global's receive loop. Each fires the
   property handler and the `messageerror` listeners; the message handlers
   are not called, and one failed packet does not wedge the queue — the
   next packet still carries (suite 824).

5. **What is left.** `structuredClone(port, { transfer: [port] })` still
   refuses: `BuiltinsObject.cpp` has its own `CloneState` with
   `reserve_transfer_buffers`, and Node accepts a port there — a separate
   row's work, recorded here so the gap is not lost. No scriptable
   `messageerror` trigger exists to black-box the receive path; suite 824
   builds the failing packet by hand and pushes it through the real queue.
