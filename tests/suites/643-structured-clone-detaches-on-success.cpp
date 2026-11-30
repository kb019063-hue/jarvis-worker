// Phase 643, finding 643: a failed `structuredClone` leaves its transfer
// sources attached. The engine detached as it validated — the list walk
// transferred each entry before the value was read — so
// `structuredClone(Symbol(), { transfer: [ab] })` threw a DataCloneError and
// still took `ab` away: an operation that failed, with a side effect. Node
// v22.22.3 keeps the source attached (`ab.byteLength` still 4, contents
// intact). The fix is Phase 640's ordering rule on the message path's twin:
// the whole list is validated first (kind via `value_is_array_buffer`,
// duplicates, liveness via `array_buffer_is_transferable` — the split the
// message path needed because `buffer_view_info` says nothing about a
// detached buffer, which is also why a duplicate entry used to misreport its
// already-detached twin as "not an ArrayBuffer"), the value serializes, and
// the sources detach only once the clone is whole.
//
// Every expected value is Node v22.22.3's, probed on the same expressions;
// the refusal wording is the engine's (the message-wording clause stays its
// own open item).
TEST(structured_clone_detaches_its_transfer_sources_only_on_success) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    run(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': wrong result');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }
        function cloneError(value, transfer) {
            try { structuredClone(value, transfer); return ''; }
            catch (e) { return e.name + ': ' + e.message; }
        }
        function dataListed(ab) { try { return new Uint8Array(ab)[0] === 7 && ab.byteLength === 4; } catch (e) { return false; } }

        // 1. The recorded defect: the value refuses, the source stays whole.
        var ab = new ArrayBuffer(4);
        new Uint8Array(ab)[0] = 7;
        check('failed value: DataCloneError', function () {
            return cloneError(Symbol('x'), { transfer: [ab] }).indexOf('DataCloneError') === 0;
        });
        check('failed value: the source attached with its contents', function () {
            return ab.byteLength === 4 && dataListed(ab);
        });

        // 2. A getter that throws mid-serialization: the source still whole.
        check('failing getter: the source attached', function () {
            var ab2 = new ArrayBuffer(4);
            new Uint8Array(ab2)[0] = 7;
            var holder = { get x() { throw new RangeError('boom'); } };
            cloneError(holder, { transfer: [ab2] });
            return ab2.byteLength === 4 && new Uint8Array(ab2)[0] === 7;
        });

        // 3. Success detaches: the clone is live with its contents, the
        //    source detached, a view of it refusing.
        check('success: clone live, source detached', function () {
            var ab3 = new ArrayBuffer(4);
            new Uint8Array(ab3)[0] = 7;
            var copy = structuredClone(ab3, { transfer: [ab3] });
            return copy instanceof ArrayBuffer && copy.byteLength === 4 &&
                new Uint8Array(copy)[0] === 7 && ab3.byteLength === 0;
        });
        check('success: a view of the source refuses', function () {
            var ab4 = new ArrayBuffer(2);
            structuredClone(ab4, { transfer: [ab4] });
            try { new Uint8Array(ab4); return false; } catch (e) { return e instanceof TypeError; }
        });

        // 4. A duplicate entry: refused whole, source attached — it used to
        //    detach the first copy and misreport the twin as "not an
        //    ArrayBuffer", because the detached buffer fails the kind test.
        check('duplicate: listed twice, source attached', function () {
            var d = new ArrayBuffer(2);
            var answer = cloneError(d, { transfer: [d, d] });
            return answer.indexOf('listed twice') !== -1 && d.byteLength === 2;
        });

        // 5. The kind question first, liveness second.
        check('a detached buffer says so', function () {
            var x = new ArrayBuffer(2);
            x.transfer();
            return cloneError({}, { transfer: [x] }).indexOf('a detached ArrayBuffer') !== -1;
        });
        check('a typed array is not an ArrayBuffer', function () {
            return cloneError({}, { transfer: [new Uint8Array(2)] }).indexOf('not an ArrayBuffer') !== -1;
        });
        check('a MessagePort is not an ArrayBuffer', function () {
            return cloneError({}, { transfer: [new MessageChannel().port1] }).indexOf('not an ArrayBuffer') !== -1;
        });
        check('a non-iterable list is a TypeError', function () {
            return cloneError({}, { transfer: 5 }).indexOf('TypeError') === 0;
        });

        // 6. §2.7.5's order: the list error precedes the value error.
        check('the transfer error precedes the value error', function () {
            return cloneError(Symbol('x'), { transfer: [{}] }).indexOf('not an ArrayBuffer') !== -1;
        });

        // 7. A view over a transferred buffer rides the one cloned buffer.
        check('view rides the clone', function () {
            var ab5 = new ArrayBuffer(8);
            new Uint8Array(ab5)[3] = 42;
            var r = structuredClone({ b: ab5, v: new Uint8Array(ab5) }, { transfer: [ab5] });
            return r.v.buffer === r.b && r.v[3] === 42 && r.b.byteLength === 8;
        });
        // The listed buffer reachable twice in the graph clones once.
        check('one buffer, one clone', function () {
            var ab6 = new ArrayBuffer(3);
            var r = structuredClone({ a: ab6, b: ab6 }, { transfer: [ab6] });
            return r.a === r.b;
        });

        // 8. A getter may detach a listed buffer mid-clone: both engines
        //    answer ok (the writer read the bytes), and the detach is the
        //    getter's own doing.
        check('a getter that transfers its own listed buffer', function () {
            var ab7 = new ArrayBuffer(4);
            var holder = { get x() { ab7.transfer(); return 1; } };
            try { structuredClone(holder, { transfer: [ab7] }); return true; } catch (e) { return false; }
        });
    )JS");

    const std::string failures = run("failures.join('\\n')");
    if (!failures.empty()) std::cerr << "643 suite: " << failures << "\n";
    assert(run("failures.length") == "0");

    // The clone without a transfer list is untouched, and an empty list is
    // the no-op it was.
    assert(run("(function(){ var ab = new ArrayBuffer(4); var c = structuredClone(ab); return ab.byteLength === 4 && c.byteLength === 4; })()") == "true");
    assert(run("(function(){ var ab = new ArrayBuffer(4); structuredClone(ab, { transfer: [] }); return ab.byteLength === 4; })()") == "true");
    // A structuredClone with no options at all keeps answering.
    assert(run("structuredClone({ a: [1, 2] }).a.join(',')") == "1,2");
}
