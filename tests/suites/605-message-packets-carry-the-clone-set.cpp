// Phase 605, finding 605: the neutral packet js_write_structured_clone builds
// carried the small Phase 66 clone set — primitives, ordinary objects, arrays
// — so `postMessage` refused with a DataCloneError what `structuredClone`
// (Phase 252) clones: a Map, a Set, a RegExp, a Date, an Error, a DOMException,
// an ArrayBuffer, a typed array, a DataView. The writer and the reader in
// JsOps.cpp carry the same set now, over the same semantics: a view arrives
// over the one cloned buffer, a cycle inside a collection survives, an error
// clones as its kind with a non-enumerable own `message`, and the kind is the
// name `Get` reads folded to one of the seven (HTML §2.7.4 step 18), so an
// own "RangeError" on a plain Error clones as a RangeError and an
// AggregateError clones as an Error with its `errors` list left behind.
//
// Every expected value is Node v22.22.3's, by evaluating the same expression
// there; where Node deviates from the standard (AggregateError's `errors` are
// not carried, because V8's serializer attaches no accompanying data beyond
// `cause`) the engine follows the standard's shape and Node's answer both,
// because the "should" hook is empty in Node and the engine takes Node's.
TEST(a_message_packet_carries_the_whole_clone_set) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    auto wait_for = [](JsInterpreter& interpreter, const std::string& expr) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (interpreter.eval(expr).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return interpreter.eval(expr).is_truthy();
    };

    // ------------------------------------------------------------------
    // 1. One packet, every type in it
    // ------------------------------------------------------------------
    js.eval(R"JS(
        var reply = null, replyError = '';
        var ch = new MessageChannel();
        ch.port1.onmessage = function (e) { reply = e.data; };
        ch.port1.onmessageerror = function (e) { replyError = 'messageerror'; };
        var buffer = new ArrayBuffer(4);
        new Uint8Array(buffer)[0] = 9;
        ch.port2.postMessage({
            map: new Map([[1, 'a'], ['b', 2]]),
            set: new Set([2, 3]),
            regexp: /ab/gi,
            date: new Date(1000),
            error: new RangeError('r'),
            buffer: buffer,
            view: new Uint8Array(buffer, 1, 2),
            dataview: new DataView(buffer, 0, 4),
        });
    )JS");
    const bool replied = wait_for(js, "reply !== null || replyError !== ''");
    if (!replied) std::cerr << "packet reply error: " << js.eval("replyError").to_string() << "\n";
    assert(replied);
    assert(js.eval("replyError").to_string().empty());

    // The types the old packet refused with a DataCloneError, answering with
    // the values Node answers.
    assert(js.eval("reply.map instanceof Map && reply.map.get(1) === 'a' && reply.map.get('b') === 2").is_truthy());
    assert(js.eval("reply.set instanceof Set && reply.set.has(2) && reply.set.has(3)").is_truthy());
    // §2.7.7 step 12 makes a new RegExp from source and flags: lastIndex 0.
    assert(js.eval("reply.regexp instanceof RegExp && reply.regexp.source === 'ab' && reply.regexp.flags === 'gi' && reply.regexp.lastIndex === 0").is_truthy());
    assert(js.eval("reply.date instanceof Date && reply.date.getTime() === 1000").is_truthy());
    assert(js.eval("reply.error instanceof RangeError && reply.error.message === 'r'").is_truthy());
    // The constructor's own `message` arrives non-enumerable, and nothing
    // else came along: Node v22.22.3 answers [] for Object.keys.
    assert(js.eval("Object.keys(reply.error).length === 0 && "
                   "Object.getOwnPropertyDescriptor(reply.error, 'message').enumerable === false").is_truthy());
    assert(js.eval("reply.buffer instanceof ArrayBuffer && new Uint8Array(reply.buffer)[0] === 9").is_truthy());
    // A view arrives over the clone of its buffer: the same object the
    // buffer cloned to, at the same window.
    assert(js.eval("reply.view instanceof Uint8Array && reply.view.length === 2 && reply.view.buffer === reply.buffer").is_truthy());
    assert(js.eval("reply.dataview instanceof DataView && reply.dataview.byteLength === 4").is_truthy());
    // An invalid Date crosses as one.
    js.eval("ch.port2.postMessage({d: new Date(NaN)});");
    assert(wait_for(js, "reply.d !== undefined && reply.d !== null"));
    assert(js.eval("reply.d instanceof Date && isNaN(reply.d.getTime())").is_truthy());

    // ------------------------------------------------------------------
    // 2. The error kind is the name Get reads, folded to the seven
    // ------------------------------------------------------------------
    js.eval(R"JS(
        var folded = null;
        var ch2 = new MessageChannel();
        ch2.port1.onmessage = function (e) { folded = e.data; };
        var plain = new Error('x');
        plain.name = 'RangeError';
        var sub = new (class extends Error {})('s');
        var aggregate = new AggregateError(['e'], 'm');
        var caused = new TypeError('t');
        caused.cause = {deep: 1};
        caused.extra = 42;
        ch2.port2.postMessage({plain: plain, sub: sub, aggregate: aggregate, caused: caused});
    )JS");
    assert(wait_for(js, "folded !== null"));
    // §2.7.4 step 18.2: the name is not one of the standard names' own
    // prototypes but of Get's answer — an own "RangeError" on a plain Error
    // clones as a RangeError (Node v22.22.3 does the same).
    assert(js.eval("folded.plain instanceof RangeError && folded.plain.message === 'x'").is_truthy());
    // A subclass instance's name reads "Error" through its prototype chain,
    // so the clone is a plain Error of the receiving realm.
    assert(js.eval("folded.sub instanceof Error && !(folded.sub instanceof RangeError) && folded.sub.message === 's'").is_truthy());
    // An AggregateError's name is none of the seven, so the clone is an
    // Error — with the message carried and the `errors` list left behind,
    // which is what Node v22.22.3 answers (the standard only asks a user
    // agent to attach accompanying data).
    assert(js.eval("folded.aggregate instanceof Error && !(folded.aggregate instanceof AggregateError) && "
                   "folded.aggregate.name === 'Error' && folded.aggregate.message === 'm' && "
                   "folded.aggregate.errors === undefined").is_truthy());
    // `cause` is the accompanying data Node attaches: it arrives, own and
    // non-enumerable, with the graph behind it cloned; the script's `extra`
    // does not arrive (Node answers [] for Object.keys).
    assert(js.eval("folded.caused instanceof TypeError && folded.caused.cause.deep === 1 && "
                   "Object.getOwnPropertyDescriptor(folded.caused, 'cause').enumerable === false && "
                   "folded.caused.extra === undefined && Object.keys(folded.caused).length === 0").is_truthy());

    // ------------------------------------------------------------------
    // 3. The graph's shape survives: cycles and shared buffers
    // ------------------------------------------------------------------
    js.eval(R"JS(
        var shaped = null;
        var ch3 = new MessageChannel();
        ch3.port1.onmessage = function (e) { shaped = e.data; };
        var cyclic = new Map();
        cyclic.set(cyclic, cyclic);
        var filled = new Set();
        filled.add(filled);
        var shared = new ArrayBuffer(2);
        var left = new Uint8Array(shared, 0, 1);
        var right = new Uint8Array(shared, 1, 1);
        var objectCycle = {name: 'o'};
        objectCycle.self = objectCycle;
        ch3.port2.postMessage({cyclic: cyclic, filled: filled, left: left, right: right, objectCycle: objectCycle});
    )JS");
    assert(wait_for(js, "shaped !== null"));
    // A collection that holds itself clones like anything else: the entries
    // go into the very object the graph already points at.
    assert(js.eval("shaped.cyclic.has(shaped.cyclic) && shaped.cyclic.get(shaped.cyclic) === shaped.cyclic").is_truthy());
    assert(js.eval("shaped.filled.has(shaped.filled)").is_truthy());
    // Two views over one buffer arrive over the one cloned buffer.
    assert(js.eval("shaped.left.buffer === shaped.right.buffer && shaped.left.buffer !== shared").is_truthy());
    assert(js.eval("shaped.objectCycle.self === shaped.objectCycle && shaped.objectCycle.name === 'o'").is_truthy());

    // ------------------------------------------------------------------
    // 4. What the packet still refuses, it refuses as before
    // ------------------------------------------------------------------
    // DOM wrappers and the byte-carrying oddities keep their DataCloneError;
    // a transferred-away buffer is refused the way the standard refuses it.
    assert(js.eval("(function(){"
                   "var ch = new MessageChannel(); ch.port1.onmessage = function () {}; "
                   "try { ch.port2.postMessage(document.createElement('div')); return 'no throw'; } "
                   "catch (e) { return e.name + '|' + (e instanceof DOMException); }"
                   "})()").to_string() == "DataCloneError|true");
    assert(js.eval("(function(){"
                   "var ch = new MessageChannel(); ch.port1.onmessage = function () {}; "
                   "try { ch.port2.postMessage({deep: [new WeakSet()]}); return 'no throw'; } "
                   "catch (e) { return e.name; }"
                   "})()").to_string() == "DataCloneError");
    assert(js.eval("(function(){"
                   "var ch = new MessageChannel(); ch.port1.onmessage = function () {}; "
                   "var original = new ArrayBuffer(4); var moved = original.transfer(); "
                   "var a = new WeakMap(); "
                   "try { ch.port2.postMessage(original); return 'detached ok'; } "
                   "catch (e) { return 'detached refused'; }"
                   "})()").to_string() == "detached refused");
    // The buffer transfer() answers is a live buffer and crosses (Node
    // answers the same).
    assert(js.eval("(function(){"
                   "var ch = new MessageChannel(); ch.port1.onmessage = function () {}; "
                   "var moved = new ArrayBuffer(4).transfer(); "
                   "try { ch.port2.postMessage(moved); return 'moved ok'; } "
                   "catch (e) { return 'moved refused'; }"
                   "})()").to_string() == "moved ok");
    // The transfer list was the separate job and Phase 640 took it: a
    // non-empty one hands its buffer over, and the source detaches (the
    // list, its wording and its order are 640's to assert).
    assert(js.eval("(function(){"
                   "var ch = new MessageChannel(); ch.port1.onmessage = function () {}; "
                   "var moved = new ArrayBuffer(4); new Uint8Array(moved)[3] = 5; "
                   "try { ch.port2.postMessage({x: 1, m: moved}, [moved]); return moved.byteLength === 0 ? 'handed over' : 'still whole'; } "
                   "catch (e) { return e.name + '|' + e.message; }"
                   "})()").to_string() == "handed over");
    // The writer's refusals name the kind, as the message path has said
    // since Phase 66, and go through bare: the "Failed to execute
    // 'postMessage' on 'MessagePort'" wrap is the DOM's and belonged to
    // refusals this one never was (Phase 691, finding 691 — Node v22.22.3
    // hands the serializer's own sentence through unwrapped).
    assert(js.eval("(function(){"
                   "var ch = new MessageChannel(); ch.port1.onmessage = function () {}; "
                   "try { ch.port2.postMessage(new Map([['k', function () {}]])); return 'no throw'; } "
                   "catch (e) { return e.name + '|' + e.message; }"
                   "})()").to_string() == "DataCloneError|A function could not be cloned.");

    // ------------------------------------------------------------------
    // 5. The window's own path: window.postMessage shares the writer
    // ------------------------------------------------------------------
    js.eval(R"JS(
        var windowReply = null;
        window.onmessage = function (e) { windowReply = e.data; };
        window.postMessage({map: new Map([['k', 'v']]), regexp: /x/g, view: new Uint8Array([1, 2, 3])}, '*');
    )JS");
    assert(wait_for(js, "windowReply !== null"));
    assert(js.eval("windowReply.map instanceof Map && windowReply.map.get('k') === 'v' && "
                   "windowReply.regexp instanceof RegExp && windowReply.regexp.flags === 'g' && "
                   "windowReply.view instanceof Uint8Array && windowReply.view[2] === 3").is_truthy());

    // ------------------------------------------------------------------
    // 6. The worker's path: the same packet crosses the thread boundary
    // ------------------------------------------------------------------
    js.eval("var workerReply = null, workerError = '';");
    js.eval("var workerSource = \"var m = new Map([[1, 'w']]); var b = new ArrayBuffer(3); "
            "new Uint8Array(b)[0] = 7; postMessage({m: m, b: b, v: new Uint8Array(b, 1, 1), "
            "d: new Date(42), te: new TypeError('tw'), s: new Set(['x'])});\";");
    js.eval("var worker = new Worker('data:text/javascript,' + encodeURIComponent(workerSource));"
            "worker.onmessage = function (e) { workerReply = e.data; };"
            "worker.onerror = function (e) { workerError = e.message; };");
    const bool worker_replied = wait_for(js, "workerReply !== null || workerError !== ''");
    if (!worker_replied) std::cerr << "worker reply error: " << js.eval("workerError").to_string() << "\n";
    assert(worker_replied);
    assert(js.eval("workerError").to_string().empty());
    assert(js.eval("workerReply.m instanceof Map && workerReply.m.get(1) === 'w' && "
                   "workerReply.b instanceof ArrayBuffer && new Uint8Array(workerReply.b)[0] === 7 && "
                   "workerReply.v instanceof Uint8Array && workerReply.v.length === 1 && "
                   "workerReply.v.buffer === workerReply.b && "
                   "workerReply.d instanceof Date && workerReply.d.getTime() === 42 && "
                   "workerReply.te instanceof TypeError && workerReply.te.message === 'tw' && "
                   "workerReply.s instanceof Set && workerReply.s.has('x')").is_truthy());
    js.eval("worker.terminate();");
    WorkerObject::shutdown_all_workers();
    // The worker's own teardown posted its last owner-side task — the one
    // that releases the wrapper's JS references — after the reply this suite
    // waited for: the wait_for above left it queued. Draining the loop lets
    // it run, so nothing this worker held stays pinned for the suites that
    // measure what is still alive after this one.
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
}
