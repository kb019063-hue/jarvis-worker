// Phase 1512, finding 1512: a public class field over a proxy receiver.
//
// §7.3.14 DefineField step 9.b is CreateDataPropertyOrThrow — a
// [[DefineOwnProperty]] with the full data descriptor — not a write into
// the receiver's own table. `initialize_fields` used
// `JsValue::create_data_property`, which answers correctly for an ordinary
// receiver (Phase 651: a closed or frozen one refuses) but writes a proxy
// receiver's own cell directly: no defineProperty trap fires, a throwing
// or falsish trap is never asked, and the field lands where a [[Get]]
// through the proxy cannot see it. Chromium 158 answers every case below
// as the standard writes them (descriptor keys
// value,writable,enumerable,configurable; a falsy trap is the proxy
// TypeError; no [[Set]] is consulted), as do the two pinned test262 cases
// `class-field-is-observable-by-proxy` and
// `public-class-field-initialization-is-visible-to-proxy`.
//
// The private half of the neighbourhood is pinned here as Phase 651 left
// it, measured on Chromium 158: a private name still installs on a closed
// object there (and in Node v22.22.3), even though pinned test262's
// `nonextensible-applies-to-private` cases expect a refusal. That pin is
// ahead of the reference browser; this phase does not reopen Phase 651.
TEST(public_class_fields_are_defined_not_set) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name + ': ' + e.message || e)); }
    }
    function typeError(fn) { try { fn(); } catch (e) { return e instanceof TypeError && e.message; } return false; }

    // The defineProperty trap is asked, in field order, with the full data
    // descriptor, and the fields are then readable through the proxy.
    check('fields are defined through the proxy trap in order', function () {
        var seen = [], expectedTarget = null;
        function ProxyBase() {
            expectedTarget = this;
            return new Proxy(this, { defineProperty: function (target, key, d) {
                seen.push(key + ':' + d.value + ':' + d.writable + ',' + d.enumerable + ',' +
                          d.configurable + ':' + (target === expectedTarget));
                return Reflect.defineProperty(target, key, d);
            } });
        }
        class Test extends ProxyBase { f = 3; g = 'Test262'; }
        var inst = new Test();
        return seen.join('|') === 'f:3:true,true,true:true|g:Test262:true,true,true:true' &&
            inst.f === 3 && inst.g === 'Test262';
    });

    // The trap receives the descriptor object in FromPropertyDescriptor
    // order, value first.
    check('the trap descriptor keys are value,writable,enumerable,configurable', function () {
        var keys = '';
        function ProxyBase() {
            return new Proxy(this, { defineProperty: function (target, key, d) {
                keys = Object.keys(d).join(',');
                return Reflect.defineProperty(target, key, d);
            } });
        }
        class Test extends ProxyBase { f = 1; }
        new Test();
        return keys === 'value,writable,enumerable,configurable';
    });

    // A throwing trap propagates its own error out of the construction.
    check('a throwing defineProperty trap propagates', function () {
        function ProxyBase() {
            return new Proxy(this, { defineProperty: function () { throw new RangeError('trap-boom'); } });
        }
        class Test extends ProxyBase { f = 1; }
        try { new Test(); } catch (e) { return e instanceof RangeError && e.message === 'trap-boom'; }
        return false;
    });

    // A falsish trap is the proxy TypeError, worded as Object.defineProperty
    // words it.
    check('a falsish defineProperty trap is a TypeError', function () {
        function ProxyBase() {
            return new Proxy(this, { defineProperty: function () { return false; } });
        }
        class Test extends ProxyBase { f = 1; }
        var msg = typeError(function () { new Test(); });
        return msg === "'defineProperty' on proxy: trap returned falsish for property 'f'";
    });

    // Defining is not setting: no set trap is consulted for a field.
    check('no set trap is consulted for a field', function () {
        var sets = [];
        function ProxyBase() {
            return new Proxy(this, { set: function (target, key, v) {
                sets.push(key);
                return Reflect.set(target, key, v);
            } });
        }
        class Test extends ProxyBase { f = 5; }
        var inst = new Test();
        return sets.length === 0 && inst.f === 5;
    });

    // A symbol-keyed field reaches the trap under its symbol.
    check('a symbol-keyed field is defined through the trap', function () {
        var sym = Symbol('s'), seenKey = null;
        function ProxyBase() {
            return new Proxy(this, { defineProperty: function (target, key, d) {
                seenKey = key;
                return Reflect.defineProperty(target, key, d);
            } });
        }
        class Test extends ProxyBase { [sym] = 2; }
        var inst = new Test();
        return seenKey === sym && inst[sym] === 2;
    });

    // A trap that answers true without defining is believed: construction
    // succeeds and the field is simply absent (the invariants against the
    // target are the only check, as for Object.defineProperty).
    check('a trap answering true without defining is believed', function () {
        function ProxyBase() {
            return new Proxy(this, { defineProperty: function () { return true; } });
        }
        class Test extends ProxyBase { f = 1; }
        var inst = new Test();
        return !('f' in inst);
    });

    // The ordinary receiver is unchanged (Phase 651): default attributes,
    // and a refusal where the receiver is closed or frozen.
    check('an ordinary receiver keeps the default attributes and refusals', function () {
        class T { f = 1; }
        var inst = new T();
        var d = Object.getOwnPropertyDescriptor(inst, 'f');
        class F { f = Object.freeze(this); g = 1; }
        class B { constructor() { Object.preventExtensions(this); } }
        class D extends B { g = 1; }
        return d.value === 1 && d.writable === true && d.enumerable === true && d.configurable === true &&
            !!typeError(function () { new F(); }) && !!typeError(function () { new D(); });
    });

    // Private names on a closed object refuse since #1679: the check
    // Phase 651 measured Chromium lacking is now the pinned suite's ask
    // (PrivateFieldAdd step 2), so the subclass field is a TypeError.
    // Suite 1679 covers the method, accessor, and initializer shapes.
    check('a private field on a closed object is refused', function () {
        class B { constructor() { Object.preventExtensions(this); } }
        class D extends B { #p = 42; get() { return this.#p; } }
        return !!typeError(function () { new D(); });
    });

    return failures.join('\n') + (checks ? '' : 'no checks ran');
})();
)JS");
    const std::string failures = result.to_string();
    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());
}
