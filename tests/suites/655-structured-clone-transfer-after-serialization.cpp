// Phase 655, finding 655: transfer data is captured only after the clone graph succeeds.
TEST(structured_clone_transfers_after_successful_serialization) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const std::string result = js.eval(R"JS(
        (function () {
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': wrong result');
                } catch (e) {
                    failures.push(label + ': unexpected ' + e.name + ': ' + e.message);
                }
            }
            function errorName(fn) {
                try { fn(); return ''; }
                catch (e) { return e.name; }
            }

            // Serialization failure must not detach a valid transfer entry.
            var functionBuffer = new ArrayBuffer(4);
            new Uint8Array(functionBuffer)[0] = 31;
            var functionError = errorName(function () {
                structuredClone({ bad: function () {} }, { transfer: [functionBuffer] });
            });
            check('uncloneable value throws DataCloneError', function () {
                return functionError === 'DataCloneError';
            });
            check('function failure leaves source live and unchanged', function () {
                return functionBuffer.byteLength === 4 && new Uint8Array(functionBuffer)[0] === 31;
            });

            var getterBuffer = new ArrayBuffer(3);
            new Uint8Array(getterBuffer)[0] = 22;
            var sentinel = new Error('getter sentinel');
            var getterSource = {};
            Object.defineProperty(getterSource, 'first', {
                enumerable: true,
                get: function () { return 1; }
            });
            Object.defineProperty(getterSource, 'second', {
                enumerable: true,
                get: function () { throw sentinel; }
            });
            var getterError;
            try { structuredClone(getterSource, { transfer: [getterBuffer] }); }
            catch (e) { getterError = e; }
            check('getter exception propagates unchanged', function () { return getterError === sentinel; });
            check('getter failure leaves source live and unchanged', function () {
                return getterBuffer.byteLength === 3 && new Uint8Array(getterBuffer)[0] === 22;
            });

            // A getter runs while the transfer source is still attached. Bytes
            // it writes are part of the transfer data captured after the walk.
            var buffer = new ArrayBuffer(4);
            var view = new Uint8Array(buffer);
            view[0] = 7;
            var saw_live_source = false;
            var graph = { buffer: buffer, view: view };
            graph.self = graph;
            Object.defineProperty(graph, 'mutate', {
                enumerable: true,
                get: function () {
                    saw_live_source = buffer.byteLength === 4;
                    view[0] = 9;
                    return true;
                }
            });
            var clone;
            var viewError = '';
            try { clone = structuredClone(graph, { transfer: [buffer] }); }
            catch (e) { viewError = e.name; }
            check('transferred buffer and view serialize together', function () {
                return viewError === '' && clone.buffer instanceof ArrayBuffer &&
                    clone.view instanceof Uint8Array && clone.view.buffer === clone.buffer;
            });
            check('transfer preserves aliases and cycles', function () {
                return clone.self === clone && clone.buffer === clone.view.buffer;
            });
            check('getter observes source before detachment', function () { return saw_live_source; });
            check('transfer captures getter-mutated bytes then detaches', function () {
                return clone.buffer.byteLength === 4 && clone.view[0] === 9 && buffer.byteLength === 0;
            });

            // A buffer may be transferred even when it is not in the value
            // graph; the source still detaches after successful serialization.
            var unused = new ArrayBuffer(2);
            var ordinary = structuredClone({ ok: true }, { transfer: [unused] });
            check('unreferenced transfer entry detaches after success', function () {
                return ordinary.ok === true && unused.byteLength === 0;
            });

            // Transfer-list validation must finish before the graph is read or
            // any earlier valid entry is detached.
            var listGetterRan = false;
            var duplicate = new ArrayBuffer(2);
            var duplicateError = errorName(function () {
                structuredClone({ get value() { listGetterRan = true; return 1; } },
                    { transfer: [duplicate, duplicate] });
            });
            check('duplicate transfer entry is rejected before graph read', function () {
                return duplicateError === 'DataCloneError' && !listGetterRan && duplicate.byteLength === 2;
            });

            var validBeforeInvalid = new ArrayBuffer(2);
            listGetterRan = false;
            var invalidError = errorName(function () {
                structuredClone({ get value() { listGetterRan = true; return 1; } },
                    { transfer: [validBeforeInvalid, {}] });
            });
            check('later invalid entry does not detach an earlier buffer', function () {
                return invalidError === 'DataCloneError' && !listGetterRan && validBeforeInvalid.byteLength === 2;
            });

            // A resizable transferred buffer retains its resizability and
            // maximum. Length-tracking and fixed views keep their geometry and
            // continue to use the one transferred destination buffer.
            var resizable = new ArrayBuffer(4, { maxByteLength: 8 });
            var tracking = new Uint8Array(resizable);
            var fixed = new Uint16Array(resizable, 2, 1);
            var trackingDataView = new DataView(resizable, 1);
            var fixedDataView = new DataView(resizable, 0, 2);
            tracking[0] = 5;
            fixed[0] = 513;
            var resize_getter_saw_live_source = false;
            var resizableGraph = { buffer: resizable, tracking: tracking, fixed: fixed,
                trackingDataView: trackingDataView, fixedDataView: fixedDataView };
            Object.defineProperty(resizableGraph, 'grow', {
                enumerable: true,
                get: function () {
                    resize_getter_saw_live_source = resizable.byteLength === 4;
                    resizable.resize(6);
                    tracking[5] = 77;
                    return true;
                }
            });
            var resizedClone, resizableError = '';
            try { resizedClone = structuredClone(resizableGraph, { transfer: [resizable] }); }
            catch (e) { resizableError = e.name; }
            check('resizable source stays live through graph serialization', function () {
                return resize_getter_saw_live_source;
            });
            check('resizable transfer captures final geometry and aliases', function () {
                return resizableError === '' && resizable.byteLength === 0 && resizedClone.buffer.resizable === true &&
                    resizedClone.buffer.maxByteLength === 8 && resizedClone.buffer.byteLength === 6 &&
                    resizedClone.tracking.buffer === resizedClone.buffer && resizedClone.fixed.buffer === resizedClone.buffer &&
                    resizedClone.trackingDataView.buffer === resizedClone.buffer && resizedClone.fixedDataView.buffer === resizedClone.buffer &&
                    resizedClone.tracking.length === 6 && resizedClone.tracking[0] === 5 && resizedClone.tracking[5] === 77 &&
                    resizedClone.fixed.byteOffset === 2 && resizedClone.fixed.length === 1 && resizedClone.fixed[0] === 513 &&
                    resizedClone.trackingDataView.byteLength === 5 && resizedClone.fixedDataView.byteLength === 2;
            });
            var resizeError = '';
            try { resizedClone.buffer.resize(8); }
            catch (e) { resizeError = e.name; }
            check('resizable transfer keeps length-tracking views live', function () {
                return resizeError === '' && resizedClone.tracking.length === 8 && resizedClone.fixed.length === 1 &&
                    resizedClone.trackingDataView.byteLength === 7 && resizedClone.fixedDataView.byteLength === 2 &&
                    resizedClone.tracking[0] === 5 && resizedClone.tracking[5] === 77;
            });

            var direct = new ArrayBuffer(3);
            new Uint8Array(direct)[2] = 44;
            var moved = structuredClone(direct, { transfer: [direct] });
            check('root transfer returns the moved buffer', function () {
                return moved !== direct && moved.byteLength === 3 && new Uint8Array(moved)[2] === 44 &&
                    direct.byteLength === 0;
            });

            return failures.length ? failures.join('\\n') : 'ok';
        })()
    )JS").to_string();
    if (result != "ok") std::cerr << result << "\n";
    assert(result == "ok");
}
