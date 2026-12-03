// Phase 659, finding 659: copying a resizable ArrayBuffer preserves its
// internal resize slots and the views and graph edges that refer to it.
TEST(non_transferred_structured_clone_preserves_resizable_buffers) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const std::string result = js.eval(R"JS(
        (function () {
            var checks = 0, failures = [];
            function check(name, fn) {
                checks++;
                try {
                    if (fn() !== true) failures.push(name + ': wrong result');
                } catch (e) {
                    failures.push(name + ': unexpected ' + (e && e.name || e));
                }
            }
            function errorName(fn) {
                try { fn(); return ''; }
                catch (e) { return e.name; }
            }

            check('fixed buffers stay fixed and independent', function () {
                var source = new ArrayBuffer(4);
                new Uint8Array(source)[0] = 7;
                var copy = structuredClone(source);
                new Uint8Array(copy)[0] = 9;
                return copy !== source && !copy.resizable && copy.maxByteLength === 4 &&
                    copy.byteLength === 4 && new Uint8Array(copy)[0] === 9 &&
                    new Uint8Array(source)[0] === 7;
            });

            check('resizable buffer preserves maximum, bytes and resize behavior', function () {
                var source = new ArrayBuffer(4, { maxByteLength: 12 });
                new Uint8Array(source).set([7, 8, 9, 10]);
                var copy = structuredClone(source);
                if (copy === source || !copy.resizable || copy.maxByteLength !== 12 ||
                    copy.byteLength !== 4 || new Uint8Array(copy)[0] !== 7) return false;
                copy.resize(8);
                return copy.byteLength === 8 && new Uint8Array(copy)[3] === 10 &&
                    new Uint8Array(copy)[4] === 0 && source.byteLength === 4 &&
                    source.resizable && source.maxByteLength === 12;
            });

            check('resizable flag survives when maximum equals current length', function () {
                var source = new ArrayBuffer(4, { maxByteLength: 4 });
                var copy = structuredClone(source);
                if (!copy.resizable || copy.maxByteLength !== 4 || copy.byteLength !== 4) return false;
                copy.resize(2);
                return copy.resizable && copy.maxByteLength === 4 && copy.byteLength === 2 &&
                    source.byteLength === 4;
            });

            check('typed arrays and DataViews share the copied resizable buffer', function () {
                var source = new ArrayBuffer(8, { maxByteLength: 16 });
                new Uint8Array(source).set([11, 22, 33, 44, 55, 66, 77, 88]);
                var tracking = new Uint8Array(source, 2);
                var fixed = new Uint8Array(source, 1, 3);
                var trackingDataView = new DataView(source, 3);
                var fixedDataView = new DataView(source, 0, 4);
                var graph = { tracking: tracking, fixed: fixed, trackingDataView: trackingDataView,
                    fixedDataView: fixedDataView, buffer: source, again: tracking };
                graph.self = graph;
                var copy = structuredClone(graph);
                return copy.self === copy && copy.buffer !== source && copy.tracking === copy.again &&
                    copy.tracking.buffer === copy.buffer && copy.fixed.buffer === copy.buffer &&
                    copy.trackingDataView.buffer === copy.buffer && copy.fixedDataView.buffer === copy.buffer &&
                    copy.buffer.resizable && copy.buffer.maxByteLength === 16 && copy.buffer.byteLength === 8 &&
                    copy.tracking.byteOffset === 2 && copy.tracking.length === 6 && copy.tracking[0] === 33 &&
                    copy.fixed.byteOffset === 1 && copy.fixed.length === 3 && copy.fixed[0] === 22 &&
                    copy.trackingDataView.byteOffset === 3 && copy.trackingDataView.byteLength === 5 &&
                    copy.trackingDataView.getUint8(0) === 44 && copy.fixedDataView.byteLength === 4 &&
                    copy.fixedDataView.getUint8(0) === 11;
            });

            check('resizing clone updates tracking but not fixed views', function () {
                var source = new ArrayBuffer(8, { maxByteLength: 16 });
                var graph = { buffer: source, tracking: new Uint16Array(source, 2),
                    fixed: new Uint16Array(source, 0, 2), trackingDataView: new DataView(source, 3),
                    fixedDataView: new DataView(source, 1, 4) };
                var copy = structuredClone(graph);
                try { copy.buffer.resize(12); }
                catch (e) { return false; }
                return copy.tracking.length === 5 && copy.fixed.length === 2 &&
                    copy.trackingDataView.byteLength === 9 && copy.fixedDataView.byteLength === 4 &&
                    source.byteLength === 8;
            });

            check('buffer bytes and length are snapshotted before later getters', function () {
                var source = new ArrayBuffer(4, { maxByteLength: 12 });
                new Uint8Array(source)[0] = 7;
                var graph = { buffer: source };
                Object.defineProperty(graph, 'mutate', { enumerable: true, get: function () {
                    source.resize(6);
                    new Uint8Array(source)[0] = 9;
                    new Uint8Array(source)[5] = 42;
                    return true;
                }});
                var copy = structuredClone(graph).buffer;
                return source.byteLength === 6 && new Uint8Array(source)[0] === 9 &&
                    copy.resizable && copy.maxByteLength === 12 && copy.byteLength === 4 &&
                    new Uint8Array(copy)[0] === 7 && new Uint8Array(copy)[3] === 0;
            });

            check('getter mutations precede the buffer snapshot when ordered first', function () {
                var source = new ArrayBuffer(4, { maxByteLength: 12 });
                new Uint8Array(source)[0] = 7;
                var graph = {};
                Object.defineProperty(graph, 'grow', { enumerable: true, get: function () {
                    source.resize(6);
                    new Uint8Array(source)[0] = 11;
                    new Uint8Array(source)[5] = 42;
                    return true;
                }});
                graph.buffer = source;
                var copy = structuredClone(graph).buffer;
                return copy.resizable && copy.maxByteLength === 12 && copy.byteLength === 6 &&
                    new Uint8Array(copy)[0] === 11 && new Uint8Array(copy)[5] === 42 &&
                    source.byteLength === 6;
            });

            check('a view clones its buffer before a later source shrink', function () {
                var source = new ArrayBuffer(8, { maxByteLength: 16 });
                new Uint8Array(source)[4] = 73;
                var view = new Uint8Array(source, 4, 4);
                var graph = { view: view };
                Object.defineProperty(graph, 'shrink', { enumerable: true, get: function () {
                    source.resize(2);
                    return true;
                }});
                graph.buffer = source;
                var copy = structuredClone(graph);
                return source.byteLength === 2 && copy.buffer.resizable && copy.buffer.byteLength === 8 &&
                    copy.view.buffer === copy.buffer && copy.view.byteOffset === 4 && copy.view.length === 4 &&
                    copy.view[0] === 73;
            });

            check('out-of-bounds typed-array clone fails without changing source', function () {
                var source = new ArrayBuffer(8, { maxByteLength: 16 });
                var view = new Uint8Array(source, 4, 4);
                source.resize(2);
                return errorName(function () { structuredClone(view); }) === 'DataCloneError' &&
                    source.resizable && source.maxByteLength === 16 && source.byteLength === 2;
            });

            check('out-of-bounds DataView clone fails without changing source', function () {
                var source = new ArrayBuffer(8, { maxByteLength: 16 });
                var view = new DataView(source, 4, 4);
                source.resize(2);
                return errorName(function () { structuredClone(view); }) === 'DataCloneError' &&
                    source.resizable && source.maxByteLength === 16 && source.byteLength === 2;
            });

            check('detached ArrayBuffer clone is rejected', function () {
                var source = new ArrayBuffer(4);
                source.transfer();
                return errorName(function () { structuredClone(source); }) === 'DataCloneError' &&
                    source.byteLength === 0 && source.detached;
            });

            check('ArrayBuffer subclass and own hooks are not consulted or cloned', function () {
                class SubBuffer extends ArrayBuffer {}
                var source = new SubBuffer(4, { maxByteLength: 12 });
                new Uint8Array(source)[0] = 31;
                var reads = 0;
                ['constructor', 'byteLength', 'maxByteLength', 'resizable'].forEach(function (key) {
                    Object.defineProperty(source, key, { configurable: true, get: function () {
                        reads++;
                        throw new Error('unexpected source property read: ' + key);
                    }});
                });
                Object.defineProperty(source, 'extra', { enumerable: true, value: function () {} });
                var copy = structuredClone(source);
                return reads === 0 && copy instanceof ArrayBuffer && !(copy instanceof SubBuffer) &&
                    Object.getPrototypeOf(copy) === ArrayBuffer.prototype && copy.resizable &&
                    copy.maxByteLength === 12 && copy.byteLength === 4 && new Uint8Array(copy)[0] === 31 &&
                    !Object.prototype.hasOwnProperty.call(copy, 'extra');
            });

            check('typed-array subclass uses internal backing buffer, not shadowed buffer', function () {
                class SubView extends Uint8Array {}
                var sourceBuffer = new ArrayBuffer(6, { maxByteLength: 10 });
                new Uint8Array(sourceBuffer).set([1, 2, 3, 4, 5, 6]);
                var source = new SubView(sourceBuffer, 2, 2);
                var reads = 0;
                Object.defineProperty(source, 'buffer', { configurable: true, get: function () {
                    reads++;
                    throw new Error('unexpected view buffer read');
                }});
                var copy = structuredClone(source);
                return reads === 0 && copy instanceof Uint8Array && !(copy instanceof SubView) &&
                    copy.buffer !== sourceBuffer && copy.buffer.resizable && copy.buffer.maxByteLength === 10 &&
                    copy.byteOffset === 2 && copy.length === 2 && copy[0] === 3 && copy[1] === 4;
            });

            return failures.length ? failures.join('\\n') : 'ok ' + checks;
        })()
    )JS").to_string();
    if (result != "ok 13") std::cerr << result << "\n";
    assert(result == "ok 13");

    auto wait_for = [](JsInterpreter& interpreter, const std::string& expression) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (interpreter.eval(expression).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return interpreter.eval(expression).is_truthy();
    };

    js.eval(R"JS(
        var packetReply = null, packetError = '';
        var packetChannel = new MessageChannel();
        packetChannel.port1.onmessage = function (e) { packetReply = e.data; };
        packetChannel.port1.onmessageerror = function () { packetError = 'messageerror'; };
        var packetSource = new ArrayBuffer(4, { maxByteLength: 12 });
        new Uint8Array(packetSource).set([4, 5, 6, 7]);
        var packetViewBufferReads = 0, packetDataViewBufferReads = 0;
        var packetTracking = new Uint8Array(packetSource, 2);
        var packetTrackingDataView = new DataView(packetSource, 1);
        Object.defineProperty(packetTracking, 'buffer', { configurable: true, get: function () {
            packetViewBufferReads++;
            throw new Error('unexpected packet view buffer read');
        }});
        Object.defineProperty(packetTrackingDataView, 'buffer', { configurable: true, get: function () {
            packetDataViewBufferReads++;
            throw new Error('unexpected packet DataView buffer read');
        }});
        var packetGraph = {
            buffer: packetSource,
            tracking: packetTracking,
            fixed: new Uint8Array(packetSource, 0, 2),
            trackingDataView: packetTrackingDataView,
            fixedDataView: new DataView(packetSource, 0, 2)
        };
        packetChannel.port2.postMessage(packetGraph);
        new Uint8Array(packetSource)[0] = 99;
        packetSource.resize(6);
    )JS");
    const bool packet_arrived = wait_for(js, "packetReply !== null || packetError !== ''");
    if (!packet_arrived) std::cerr << "resizable message packet did not arrive\n";
    assert(packet_arrived);
    assert(js.eval("packetError").to_string().empty());
    assert(js.eval("packetViewBufferReads === 0 && packetDataViewBufferReads === 0 && "
                   "packetReply.buffer !== packetSource && packetReply.buffer.resizable && "
                   "packetReply.buffer.maxByteLength === 12 && packetReply.buffer.byteLength === 4 && "
                   "new Uint8Array(packetReply.buffer)[0] === 4 && packetReply.tracking.buffer === packetReply.buffer && "
                   "packetReply.fixed.buffer === packetReply.buffer && "
                   "packetReply.trackingDataView.buffer === packetReply.buffer && "
                   "packetReply.fixedDataView.buffer === packetReply.buffer && "
                   "packetReply.tracking.length === 2 && packetReply.fixed.length === 2 && "
                   "packetReply.trackingDataView.byteLength === 3 && packetReply.fixedDataView.byteLength === 2").is_truthy());
    assert(js.eval("packetReply.buffer.resize(8); "
                   "packetReply.tracking.length === 6 && packetReply.fixed.length === 2 && "
                   "packetReply.trackingDataView.byteLength === 7 && packetReply.fixedDataView.byteLength === 2 && "
                   "packetSource.byteLength === 6 && packetSource.resizable && "
                   "new Uint8Array(packetReply.buffer)[0] === 4").is_truthy());
}
