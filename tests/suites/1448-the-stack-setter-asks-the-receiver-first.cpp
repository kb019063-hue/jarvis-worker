// Phase 1448, finding 1448: the `Error.prototype.stack` setter is
// Annex B's SetterThatIgnoresPrototypeProperties. Its SameValue check is
// against the %Error.prototype% the accessor was installed on, in that
// realm, and the errors it throws are that realm's TypeError. A proxy
// receiver is asked properly: [[GetOwnProperty]] first, then
// CreateDataPropertyOrThrow or [[Set]], traps and all.
//
// It used to compare against the current realm's prototype -- so realm A's
// setter on realm B's Error.prototype found realm B's accessor and called
// realm B's setter on itself until the call stack ran out -- and it wrote a
// proxy receiver's own cell map directly, which no trap ever sees. Five
// test262 tests in built-ins/Error failed on those two shapes; the
// directory is now 93/93.
TEST(error_stack_setter_asks_the_receiver_through_its_own_operations) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var setStack = Object.getOwnPropertyDescriptor(Error.prototype, 'stack').set;
        function Sentinel() {}
        function throwsWith(fn, ctor) {
            try { fn(); } catch (e) { return e && e.constructor === ctor; }
            return false;
        }
    )JS");

    // No own `stack` on the proxy target: [[GetOwnProperty]] (the
    // getOwnPropertyDescriptor trap), then [[DefineOwnProperty]] with the
    // data descriptor CreateDataPropertyOrThrow builds.
    assert(js.eval(R"JS(
        (function () {
            var log = [], target = {};
            var p = new Proxy(target, {
                getOwnPropertyDescriptor: function (t, k) {
                    log.push('gOPD:' + k);
                    return Object.getOwnPropertyDescriptor(t, k);
                },
                defineProperty: function (t, k, d) {
                    log.push('define');
                    log.push(d);
                    return Reflect.defineProperty(t, k, d);
                }
            });
            setStack.call(p, 'sentinel');
            return log[0] === 'gOPD:stack' && log[1] === 'define' &&
                   log[2].value === 'sentinel' && log[2].writable === true &&
                   log[2].enumerable === true && log[2].configurable === true &&
                   target.stack === 'sentinel' &&
                   Object.prototype.hasOwnProperty.call(target, 'stack');
        })()
    )JS").is_truthy());

    // The defineProperty trap refusing is a TypeError (CreateDataPropertyOrThrow).
    assert(js.eval(R"JS(
        throwsWith(function () {
            setStack.call(new Proxy({}, {
                defineProperty: function () { return false; }
            }), 'v');
        }, TypeError)
    )JS").is_truthy());

    // A throwing getOwnPropertyDescriptor trap propagates its own error.
    assert(js.eval(R"JS(
        throwsWith(function () {
            setStack.call(new Proxy({}, {
                getOwnPropertyDescriptor: function () { throw new Sentinel(); }
            }), 'v');
        }, Sentinel)
    )JS").is_truthy());

    // Own `stack` present: the [[Set]] path, whose refusal is a TypeError and
    // whose throw propagates.
    assert(js.eval(R"JS(
        throwsWith(function () {
            setStack.call(new Proxy({ stack: 'old' }, {
                set: function () { return false; }
            }), 'v');
        }, TypeError)
    )JS").is_truthy());
    assert(js.eval(R"JS(
        throwsWith(function () {
            setStack.call(new Proxy({ stack: 'old' }, {
                set: function () { throw new Sentinel(); }
            }), 'v');
        }, Sentinel)
    )JS").is_truthy());

    // A proxy wrapping Error.prototype itself is not the home object
    // (SameValue is identity): the getOwnPropertyDescriptor trap answers
    // with the accessor descriptor, the set trap takes the write, and
    // Error.prototype keeps its accessor.
    assert(js.eval(R"JS(
        (function () {
            var log = [];
            var p = new Proxy(Error.prototype, {
                getOwnPropertyDescriptor: function (t, k) {
                    log.push('gOPD');
                    return Object.getOwnPropertyDescriptor(t, k);
                },
                set: function (t, k, v) { log.push('set:' + k + ':' + v); return true; }
            });
            setStack.call(p, 'sentinel');
            var d = Object.getOwnPropertyDescriptor(Error.prototype, 'stack');
            return log[0] === 'gOPD' && log[1] === 'set:stack:sentinel' &&
                   typeof d.set === 'function' && !('value' in d);
        })()
    )JS").is_truthy());

    // The home object itself is still refused, in this realm.
    assert(js.eval(R"JS(
        throwsWith(function () { setStack.call(Error.prototype, 'x'); }, TypeError)
    )JS").is_truthy());

    // Ordinary assignment still lands an own data property on the instance.
    assert(js.eval(R"JS(
        (function () {
            var e = new Error('m');
            e.stack = 'own';
            return e.stack === 'own' &&
                   Object.prototype.hasOwnProperty.call(e, 'stack');
        })()
    )JS").is_truthy());

    // A non-string value is refused (the accessor's own shape check).
    assert(js.eval(R"JS(
        throwsWith(function () { setStack.call({}, 42); }, TypeError)
    )JS").is_truthy());

    // Cross-realm: realm A's setter accepts realm B's Error instance and
    // installs an own `stack`; on realm B's Error.prototype it passes A's
    // SameValue check, reaches realm B's accessor by [[Set]], and realm B's
    // setter throws realm B's TypeError. (Before: a RangeError from calling
    // realm B's setter on itself forever.)
    assert(js.eval(R"JS(
        (function () {
            var frame = document.createElement('iframe');
            document.body.appendChild(frame);
            var w = frame.contentWindow;
            if (!w || !w.Error || w.Error === Error) return false;
            var errB = new w.Error('msg');
            if (Object.prototype.hasOwnProperty.call(errB, 'stack')) return false;
            setStack.call(errB, 'sentinel');
            var installed = Object.prototype.hasOwnProperty.call(errB, 'stack') &&
                            errB.stack === 'sentinel';
            var threw = null;
            try { setStack.call(w.Error.prototype, 'x'); } catch (e) { threw = e; }
            return installed && threw !== null && threw.constructor === w.TypeError;
        })()
    )JS").is_truthy());
}
