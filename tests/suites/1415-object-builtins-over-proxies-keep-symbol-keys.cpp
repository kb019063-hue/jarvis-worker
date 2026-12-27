// Phase 1415, finding 1415: the Object-builtin family over proxies and
// descriptor sources. Own-key walks keep their symbol keys (in a proxy's
// ownKeys-trap order where it gives one), freeze/seal consult each key's
// descriptor and send the shape it calls for, a resizable-backed typed
// array refuses the integrity calls before anything changes, and
// Object.prototype.toString asks IsArray before the tag. Every answer is
// Chromium 158's on the pinned test262 (2e58f87d8350) shapes, measured
// against build/reference.
TEST(object_builtins_over_proxies_keep_symbol_keys) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    const std::string failures = js.eval(R"JS(
        (function () {
            var failures = [];
            function check(name, fn) {
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + (e && e.name + ': ' + e.message || e)); }
            }
            function throwsType(fn) {
                try { fn(); return false; } catch (e) { return e.name === 'TypeError'; }
            }
            function keyName(k) { return typeof k === 'symbol' ? 'SYM' : String(k); }
            function keyNames(ks) { return ks.map(keyName).join(','); }
            var sym = Symbol('s');
            var target = {};
            target[sym] = 1; target.foo = 2; target[0] = 3; target.bar = 4; target[1] = 5;

            // defineProperties / create over a plain source keep symbol keys.
            check('defineProperties defines a symbol-keyed descriptor', function () {
                var descs = {}; descs[sym] = { value: 9, enumerable: true }; descs.foo = { value: 8, enumerable: true };
                var o = {}; Object.defineProperties(o, descs);
                return o[sym] === 9 && o.foo === 8 && keyNames(Reflect.ownKeys(o)) === 'foo,SYM';
            });
            check('create defines a symbol-keyed accessor', function () {
                var props = {}; props[sym] = { get: function () { return 7; }, enumerable: true, configurable: true };
                var o = Object.create(null, props);
                return o[sym] === 7;
            });
            check('a non-enumerable symbol entry is not defined', function () {
                var descs = {};
                Object.defineProperty(descs, sym, { value: 9, enumerable: false });
                var o = {}; Object.defineProperties(o, descs);
                return Object.getOwnPropertySymbols(o).length === 0;
            });

            // getOwnPropertyDescriptors over a proxy: symbol keys present,
            // in [[OwnPropertyKeys]] order; an undefined descriptor is left out.
            check('getOwnPropertyDescriptors lists proxy symbol keys', function () {
                var d = Object.getOwnPropertyDescriptors(new Proxy(target, {}));
                return keyNames(Reflect.ownKeys(d)) === '0,1,foo,bar,SYM';
            });
            check('getOwnPropertyDescriptors omits an undefined descriptor', function () {
                var p = new Proxy({}, {
                    ownKeys: function () { return ['a']; },
                    getOwnPropertyDescriptor: function () {}
                });
                var d = Object.getOwnPropertyDescriptors(p);
                return !('a' in d) && Reflect.ownKeys(d).length === 0;
            });
            check('defineProperties over a proxy consults descriptors in key order', function () {
                var seen = [];
                var p = new Proxy(target, { getOwnPropertyDescriptor: function (t, k) { seen.push(keyName(k)); } });
                var o = {}; Object.defineProperties(o, p);
                return seen.join(',') === '0,1,foo,bar,SYM' && Reflect.ownKeys(o).length === 0;
            });
            check('defineProperties over a proxy keeps the ownKeys trap order', function () {
                var seen = [];
                var p = new Proxy(target, {
                    ownKeys: function () { return [sym, 'foo', '0']; },
                    getOwnPropertyDescriptor: function (t, k) { seen.push(keyName(k)); return { value: 3, enumerable: true, configurable: true }; }
                });
                var threw = throwsType(function () { Object.defineProperties({}, p); });
                return threw && seen.join(',') === 'SYM,foo,0';
            });

            // Object.assign over a proxy: one descriptor consult per key, in
            // the trap's order, symbols included.
            check('assign walks a proxy source in ownKeys order, once per key', function () {
                var seen = [];
                var p = new Proxy({}, {
                    ownKeys: function () { return [sym, 'foo', '0']; },
                    getOwnPropertyDescriptor: function (t, k) { seen.push(k); }
                });
                var o = Object.assign({}, p);
                return seen.length === 3 && seen[0] === sym && seen[1] === 'foo' && seen[2] === '0' &&
                    Reflect.ownKeys(o).length === 0;
            });
            check('assign copies enumerable symbol keys from a proxy', function () {
                var o = Object.assign({}, new Proxy(target, {}));
                return o[sym] === 1 && o.foo === 2 && o[0] === 3 && o.bar === 4 && o[1] === 5;
            });

            // Freeze/seal over a proxy: full key list, descriptor consulted
            // per key for freeze, partial descriptor shapes per kind.
            check('freeze over a proxy consults descriptors in key order', function () {
                var seen = [];
                var t2 = {}; t2[sym] = 1; t2.foo = 2; t2[0] = 3;
                var p = new Proxy(t2, { getOwnPropertyDescriptor: function (t, k) { seen.push(k); return Reflect.getOwnPropertyDescriptor(t, k); } });
                Object.freeze(p);
                return seen.length === 3 && seen[0] === '0' && seen[1] === 'foo' && seen[2] === sym &&
                    Object.isFrozen(t2) === true;
            });
            check('freeze sends accessor and data shapes to the defineProperty trap', function () {
                var data = {}, acc = {};
                var p = new Proxy({ [sym]: 1, get foo() {}, set foo(v) {} }, {
                    defineProperty: function (t, k, d) {
                        if (k === sym) data = d; else acc = d;
                        return Reflect.defineProperty(t, k, d);
                    }
                });
                Object.freeze(p);
                return data.value === undefined && data.writable === false && data.enumerable === undefined &&
                    data.configurable === false && !('value' in data) &&
                    acc.get === undefined && acc.set === undefined && acc.enumerable === undefined &&
                    acc.configurable === false && !('writable' in acc) && !('value' in acc);
            });
            check('seal sends only configurable to the defineProperty trap, symbols included', function () {
                var data = {}, acc = {}, order = [];
                var t3 = { [sym]: 1, get foo() {}, set foo(v) {} };
                var p = new Proxy(t3, {
                    defineProperty: function (t, k, d) {
                        order.push(k);
                        if (k === sym) data = d; else acc = d;
                        return Reflect.defineProperty(t, k, d);
                    }
                });
                Object.seal(p);
                return order.length === 2 && order[0] === 'foo' && order[1] === sym &&
                    data.value === undefined && data.writable === undefined && data.enumerable === undefined &&
                    data.configurable === false && acc.get === undefined && acc.configurable === false &&
                    Object.isSealed(t3) === true;
            });
            check('isFrozen/isSealed over a proxy consult every key, symbols included', function () {
                var t4 = {}; t4[sym] = 1; t4.foo = 2; t4[0] = 3;
                Object.freeze(t4);
                var seenF = [], seenS = [];
                var pf = new Proxy(t4, { getOwnPropertyDescriptor: function (t, k) { seenF.push(k); return Reflect.getOwnPropertyDescriptor(t, k); } });
                var ps = new Proxy(t4, { getOwnPropertyDescriptor: function (t, k) { seenS.push(k); return Reflect.getOwnPropertyDescriptor(t, k); } });
                return Object.isFrozen(pf) === true && Object.isSealed(ps) === true &&
                    seenF.length === 3 && seenF[2] === sym && seenS.length === 3 && seenS[2] === sym;
            });

            // defineProperties to a proxy destination: the trap receives the
            // descriptor whole, accessor functions included.
            check('defineProperties to a proxy defines accessors and symbols', function () {
                var t5 = {};
                var p = new Proxy(t5, {});
                var props = { foo: { get: function () { return 42; }, enumerable: true, configurable: true } };
                props[sym] = { value: 9, enumerable: true, configurable: true, writable: true };
                Object.defineProperties(p, props);
                return t5.foo === 42 && t5[sym] === 9;
            });

            // Resizable-backed typed arrays refuse the integrity calls
            // before extensibility changes; Reflect reports false.
            check('freeze/seal/preventExtensions refuse a resizable view at any length', function () {
                function rab() { return new ArrayBuffer(16, { maxByteLength: 32 }); }
                var views = [
                    new Uint8Array(rab(), 0, 0),
                    new Uint8Array(rab(), 0, 4),
                    new Uint8Array(rab(), 0),
                    new Uint8Array(rab(), 16)
                ];
                var shrunk = rab(); var sv = new Uint8Array(shrunk, 0, 4); shrunk.resize(0); views.push(sv);
                var detachedB = rab(); var dv = new Uint8Array(detachedB, 0, 0); detachedB.transfer(); views.push(dv);
                for (var i = 0; i < views.length; ++i) {
                    var v = views[i];
                    if (!throwsType(function () { Object.freeze(v); })) return false;
                    if (!throwsType(function () { Object.seal(v); })) return false;
                    if (!throwsType(function () { Object.preventExtensions(v); })) return false;
                    if (Reflect.preventExtensions(v) !== false) return false;
                    if (Object.isExtensible(v) !== true) return false;
                }
                return true;
            });
            check('a fixed-length view still freezes at zero and refuses with elements', function () {
                var empty = new Uint8Array(0);
                Object.freeze(empty);
                var full = new Uint8Array(4);
                var msg = '';
                try { Object.freeze(full); } catch (e) { msg = e.name + ': ' + e.message; }
                var sealMsg = '';
                var full2 = new Uint8Array(4);
                try { Object.seal(full2); } catch (e) { sealMsg = e.name + ': ' + e.message; }
                return Object.isFrozen(empty) === true &&
                    msg === 'TypeError: Cannot freeze array buffer views with elements' &&
                    Object.isExtensible(full) === false && Object.isFrozen(full) === false &&
                    sealMsg === 'TypeError: Cannot seal array buffer views with elements' &&
                    Object.isExtensible(full2) === false && Object.isSealed(full2) === false;
            });
            check('a DataView on a resizable buffer is not refused', function () {
                var v = new DataView(new ArrayBuffer(16, { maxByteLength: 32 }), 0, 0);
                Object.freeze(v);
                return Object.isFrozen(v) === true;
            });

            // Object.prototype.toString: IsArray first (a proxy revoked
            // during the tag get is still an array), revoked proxies throw,
            // and a BigInt's brand is only its prototype tag.
            check('toString brands proxies of arrays as Array', function () {
                return Object.prototype.toString.call(new Proxy([], {})) === '[object Array]' &&
                    Object.prototype.toString.call(new Proxy(new Proxy([], {}), {})) === '[object Array]' &&
                    Object.prototype.toString.call(new Proxy({}, {})) === '[object Object]';
            });
            check('toString survives revocation during the tag get', function () {
                var h1 = Proxy.revocable([], { get: function () { h1.revoke(); } });
                var a = Object.prototype.toString.call(h1.proxy);
                var h2 = Proxy.revocable({}, { get: function () { h2.revoke(); } });
                var b = Object.prototype.toString.call(new Proxy(h2.proxy, {}));
                return a === '[object Array]' && b === '[object Object]';
            });
            check('toString and Array.isArray refuse revoked proxies', function () {
                var h = Proxy.revocable([], {}); h.revoke();
                var h2 = Proxy.revocable([], {}); var p = new Proxy(h2.proxy, {}); h2.revoke();
                return throwsType(function () { Object.prototype.toString.call(h.proxy); }) &&
                    throwsType(function () { Object.prototype.toString.call(p); }) &&
                    throwsType(function () { Array.isArray(h.proxy); }) &&
                    throwsType(function () { Array.isArray(p); });
            });
            check('a non-string BigInt tag falls through to Object', function () {
                var orig = Object.getOwnPropertyDescriptor(BigInt.prototype, Symbol.toStringTag);
                try {
                    var out = [];
                    [86, null, undefined, new String('x'), {}, function () { return 's'; }].forEach(function (tag) {
                        Object.defineProperty(BigInt.prototype, Symbol.toStringTag, { value: tag, configurable: true });
                        out.push(Object.prototype.toString.call(BigInt(0)), Object.prototype.toString.call(Object(BigInt(0))));
                    });
                    delete BigInt.prototype[Symbol.toStringTag];
                    out.push(Object.prototype.toString.call(BigInt(0)));
                    return out.every(function (s) { return s === '[object Object]'; });
                } finally {
                    Object.defineProperty(BigInt.prototype, Symbol.toStringTag, { value: orig.value, configurable: true });
                }
            });
            check('an intact BigInt tag still brands BigInt', function () {
                return Object.prototype.toString.call(BigInt(0)) === '[object BigInt]' &&
                    Object.prototype.toString.call(Object(BigInt(0))) === '[object BigInt]';
            });

            return failures.join('\n');
        })();
    )JS").to_string();

    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());
}
