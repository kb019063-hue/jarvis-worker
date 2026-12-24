// Phase 852, finding 852: `Object.freeze` of a typed array that has elements
// throws `TypeError: Cannot freeze array buffer views with elements`, as Node
// v22.22.3 does. A zero-length, detached or out-of-bounds typed array has no
// element to refuse and freezes; `Object.seal` and `Object.preventExtensions`
// never refused one. A refused freeze changes nothing.
//
// Phase 1415 supersedes two readings this suite took from Node v22.22.3,
// both settled by pinned test262 and Chromium 158: a typed array on a
// resizable buffer refuses [[PreventExtensions]] at any length (so freeze,
// seal and preventExtensions throw "Cannot freeze" / "Cannot seal" /
// "Cannot prevent extensions" and extensibility is unchanged), and seal of
// a typed array with elements throws at the indices, as freeze does.
TEST(object_freeze_refuses_typed_array_elements) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    const std::string failures = js.eval(R"JS(
        (function () {
            var failures = [];
            var MSG = 'TypeError: Cannot freeze array buffer views with elements';
            var RMSG = 'TypeError: Cannot freeze';
            function check(name, fn) {
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + (e && e.name || e)); }
            }
            function messageOf(fn) {
                try { fn(); return 'no throw'; }
                catch (e) { return e.name + ': ' + e.message; }
            }
            function rab(n) { return new ArrayBuffer(n, { maxByteLength: 8 }); }

            // 1. Elements: refused, with Node's words.
            check('a Uint8Array with four elements is refused', function () {
                return messageOf(function () { Object.freeze(new Uint8Array(4)); }) === MSG;
            });
            check('a Float64Array with one element is refused', function () {
                return messageOf(function () { Object.freeze(new Float64Array(1)); }) === MSG;
            });
            check('a subclass with elements is refused', function () {
                class M extends Uint8Array {}
                return messageOf(function () { Object.freeze(new M(2)); }) === MSG;
            });
            check('a fixed view of four elements on a resizable buffer is refused', function () {
                return messageOf(function () { Object.freeze(new Uint8Array(rab(4), 0, 4)); }) === RMSG;
            });
            check('a length-tracking view of four elements is refused', function () {
                return messageOf(function () { Object.freeze(new Uint8Array(rab(4), 0)); }) === RMSG;
            });
            check('a length-tracking view resized to two is refused', function () {
                var b = rab(4), u = new Uint8Array(b, 0);
                b.resize(2);
                return messageOf(function () { Object.freeze(u); }) === RMSG;
            });

            // 2. No element to refuse: freezes.
            check('an empty Uint8Array freezes', function () {
                return messageOf(function () { Object.freeze(new Uint8Array(0)); }) === 'no throw';
            });
            check('a length-tracking view resized to zero is refused', function () {
                var b = rab(4), u = new Uint8Array(b, 0);
                b.resize(0);
                return messageOf(function () { Object.freeze(u); }) === RMSG && Object.isExtensible(u) === true;
            });
            check('a fixed view that is out of bounds after a shrink is refused', function () {
                var b = rab(4), u = new Uint8Array(b, 0, 4);
                b.resize(0);
                return messageOf(function () { Object.freeze(u); }) === RMSG && Object.isExtensible(u) === true;
            });
            check('a detached view freezes', function () {
                var u = new Uint8Array(2);
                structuredClone(u.buffer, { transfer: [u.buffer] });
                return messageOf(function () { Object.freeze(u); }) === 'no throw';
            });

            // 3. A refused freeze prevents extensions, as SetIntegrityLevel does
            //    before it reaches the indices, and freezes nothing.
            check('a refused freeze leaves the array non-extensible and not frozen', function () {
                var u = new Uint8Array(4);
                try { Object.freeze(u); } catch (e) {}
                return Object.isExtensible(u) === false && Object.isFrozen(u) === false;
            });

            // 4. Seal of a view with elements throws at the indices (Phase
            //    1415); preventExtensions of one does not, and a DataView —
            //    resizable-backed or not — is never refused.
            check('seal of a Uint8Array with elements is refused', function () {
                return messageOf(function () { Object.seal(new Uint8Array(4)); }) ===
                    'TypeError: Cannot seal array buffer views with elements';
            });
            check('freeze of a DataView on a resizable buffer does not throw', function () {
                return messageOf(function () { Object.freeze(new DataView(rab(4), 0, 0)); }) === 'no throw';
            });
            check('preventExtensions of a Uint8Array with elements does not throw', function () {
                return messageOf(function () { Object.preventExtensions(new Uint8Array(4)); }) === 'no throw';
            });
            check('freeze of a DataView does not throw', function () {
                return messageOf(function () { Object.freeze(new DataView(new ArrayBuffer(4))); }) === 'no throw';
            });

            return failures.join('\n');
        })();
    )JS").to_string();

    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());
}
