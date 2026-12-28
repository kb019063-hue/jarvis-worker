// Phase 639, finding 639: same-agent array clones keep length and own properties.
TEST(structured_clone_arrays_keep_length_properties_and_graph_identity) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var checks = 0, failures = [];
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function own(a, k) { return Object.prototype.hasOwnProperty.call(a, k); }
            function data(a, k, v) {
                var d = Object.getOwnPropertyDescriptor(a, k);
                return !!d && Object.is(d.value, v) && d.writable && d.enumerable && d.configurable && !('get' in d);
            }
            [0, 1, 4, 1000000, 4294967295].forEach(function (length) {
                check('all-hole logical length ' + length, function () {
                    var a = new Array(length), b = structuredClone(a), d = Object.getOwnPropertyDescriptor(b, 'length');
                    return Array.isArray(b) && Object.getPrototypeOf(b) === Array.prototype && b !== a && b.length === length &&
                        Object.keys(b).length === 0 && !own(b, '0') && d.value === length && d.writable && !d.enumerable && !d.configurable;
                });
            });
            check('holes differ from own undefined and trailing length', function () {
                var a = new Array(4); a[1] = undefined; a[2] = 7; a.self = a;
                var b = structuredClone(a);
                return b.length === 4 && !own(b, '0') && data(b, '1', undefined) && data(b, '2', 7) && !own(b, '3') &&
                    b.self === b && Object.keys(b).join(',') === '1,2,self';
            });
            [100000, 4294967294].forEach(function (index) {
                [false, true].forEach(function (accessor) {
                    check('sparse own ' + (accessor ? 'accessor ' : 'data ') + index, function () {
                        var a = [], gets = 0;
                        var d = { configurable: true, enumerable: true };
                        if (accessor) d.get = function () { gets++; return 99; };
                        else { d.value = 99; d.writable = false; }
                        Object.defineProperty(a, String(index), d);
                        var b = structuredClone(a);
                        return b.length === index + 1 && data(b, String(index), 99) && b[index] === 99 && gets === (accessor ? 1 : 0) &&
                            Object.keys(b).join(',') === String(index) && !own(b, '0');
                    });
                });
            });
            ['hidden data', 'hidden getter', 'enumerable getter', 'setter only'].forEach(function (kind) {
                check('indexed descriptor ' + kind, function () {
                    var a = [7, 8], gets = 0, sets = 0, d = { configurable: true, enumerable: kind.indexOf('hidden') !== 0 };
                    if (kind === 'hidden data') { d.value = 11; d.writable = false; }
                    else if (kind === 'setter only') d.set = function () { sets++; };
                    else d.get = function () { gets++; return 11; };
                    Object.defineProperty(a, '0', d);
                    var b = structuredClone(a), visible = d.enumerable;
                    return b.length === 2 && data(b, '1', 8) && gets === (kind === 'enumerable getter' ? 1 : 0) && sets === 0 &&
                        (visible ? data(b, '0', kind === 'setter only' ? undefined : 11) : !own(b, '0'));
                });
            });
            ['seal', 'freeze', 'preventExtensions'].forEach(function (method) {
                check('source integrity does not narrow clone ' + method, function () {
                    var a = [7]; a.label = 9; Object[method](a);
                    var b = structuredClone(a);
                    return data(b, '0', 7) && data(b, 'label', 9) && Object.isExtensible(b) && !Object.isSealed(b) && !Object.isFrozen(b);
                });
            });
            ['tag', '__proto__', '__private__', '%author', '#/route', '@@author', '4294967295', '01'].forEach(function (key) {
                check('enumerable named string ' + key, function () {
                    var a = [];
                    Object.defineProperty(a, key, { value: 7, enumerable: true });
                    var b = structuredClone(a);
                    return b.length === 0 && data(b, key, 7) && Object.getPrototypeOf(b) === Array.prototype;
                });
            });
            check('named accessor and numeric key order', function () {
                var a = [], log = '';
                ['z', '2', 'a', '0'].forEach(function (key) {
                    Object.defineProperty(a, key, { enumerable: true, get: function () { log += key; return key; } });
                });
                var b = structuredClone(a);
                return log === '02za' && b.length === 3 && Object.keys(b).join(',') === '0,2,z,a' &&
                    data(b, '0', '0') && data(b, '2', '2') && data(b, 'z', 'z') && data(b, 'a', 'a');
            });
            check('deleted key is skipped without reading inherited fallback', function () {
                var a = [1, 2], gets = 0, proto = Object.create(Array.prototype);
                Object.defineProperty(proto, '1', { get: function () { gets++; throw 'inherited read'; } });
                Object.setPrototypeOf(a, proto);
                Object.defineProperty(a, '0', { enumerable: true, get: function () { delete a[1]; return 11; } });
                var b = structuredClone(a);
                return b.length === 2 && data(b, '0', 11) && !own(b, '1') && gets === 0;
            });
            check('enumerability is snapshotted before values', function () {
                var a = [1, 2];
                Object.defineProperty(a, '0', { enumerable: true, get: function () {
                    Object.defineProperty(a, '1', { enumerable: false }); return 11;
                } });
                var b = structuredClone(a);
                return data(b, '0', 11) && data(b, '1', 2) && b.length === 2;
            });
            check('new keys and newly enumerable keys are not added to snapshot', function () {
                var a = [1];
                Object.defineProperty(a, 'hidden', { configurable: true, value: 7 });
                Object.defineProperty(a, '0', { enumerable: true, get: function () {
                    a[3] = 9; a.later = 10; Object.defineProperty(a, 'hidden', { enumerable: true }); return 11;
                } });
                var b = structuredClone(a);
                return b.length === 1 && data(b, '0', 11) && !own(b, '3') && !own(b, 'later') && !own(b, 'hidden');
            });
            check('later existing value is read at its turn', function () {
                var a = [1, 2];
                Object.defineProperty(a, '0', { enumerable: true, get: function () { a[1] = 99; return 11; } });
                var b = structuredClone(a);
                return data(b, '0', 11) && data(b, '1', 99);
            });
            check('delete and recreate a captured key still reads new own value', function () {
                var a = [1, 2];
                Object.defineProperty(a, '0', { enumerable: true, get: function () {
                    delete a[1]; Object.defineProperty(a, '1', { value: 99, enumerable: false }); return 11;
                } });
                var b = structuredClone(a);
                return b.length === 2 && data(b, '0', 11) && data(b, '1', 99);
            });
            check('getter shrinking source does not shrink captured clone length', function () {
                var a = [1, 2, 3];
                Object.defineProperty(a, '0', { enumerable: true, get: function () { a.length = 0; return 11; } });
                var b = structuredClone(a);
                return b.length === 3 && data(b, '0', 11) && !own(b, '1') && !own(b, '2');
            });
            check('inherited indices and names are excluded', function () {
                var proto = Object.create(Array.prototype), a = new Array(3), gets = 0;
                Object.defineProperty(proto, '1', { enumerable: true, get: function () { gets++; return 7; } });
                proto.label = 9; Object.setPrototypeOf(a, proto);
                var b = structuredClone(a);
                return b.length === 3 && !own(b, '1') && !own(b, 'label') && gets === 0 && Object.getPrototypeOf(b) === Array.prototype;
            });
            check('symbol keys are not read', function () {
                var a = [], gets = 0;
                Object.defineProperty(a, Symbol('ignored'), { enumerable: true, get: function () { gets++; throw 'symbol getter'; } });
                a.label = 7;
                var b = structuredClone(a);
                return gets === 0 && Object.getOwnPropertySymbols(b).length === 0 && data(b, 'label', 7);
            });
            check('hidden uncloneable values are ignored', function () {
                var a = [7]; Object.defineProperty(a, 'hidden', { value: function () {}, enumerable: false });
                return data(structuredClone(a), '0', 7);
            });
            ['index', 'named'].forEach(function (kind) {
                check('getter abrupt completion propagates ' + kind, function () {
                    var a = [], sentinel = {}, later = 0, caught;
                    Object.defineProperty(a, kind === 'index' ? '0' : 'first', { enumerable: true, get: function () { throw sentinel; } });
                    Object.defineProperty(a, 'later', { enumerable: true, get: function () { later++; return 7; } });
                    try { structuredClone(a); } catch (e) { caught = e; }
                    return caught === sentinel && later === 0;
                });
                [function () {}, Symbol('bad')].forEach(function (bad, i) {
                    check('uncloneable enumerable value ' + kind + i, function () {
                        var a = [], error;
                        a[kind === 'index' ? '0' : 'label'] = bad;
                        try { structuredClone(a); } catch (e) { error = e; }
                        return error && error.name === 'DataCloneError' && error.code === 25;
                    });
                });
            });
            ['index', 'named'].forEach(function (kind) {
                check('destination inherited setter is bypassed ' + kind, function () {
                    var key = kind === 'index' ? '0' : 'label', a = kind === 'index' ? [7] : [], sets = 0, b;
                    if (kind === 'named') a.label = 7;
                    try {
                        Object.defineProperty(Array.prototype, key, { configurable: true, set: function () { sets++; throw 'destination setter'; } });
                        b = structuredClone(a);
                    } finally { delete Array.prototype[key]; }
                    return sets === 0 && data(b, key, 7);
                });
            });
            check('cycles and shared references include named edges', function () {
                var a = new Array(3), inner = [], shared = { value: 7 };
                a[1] = inner; a[2] = shared; a.shared = shared; a.self = a; inner[0] = a; inner.shared = shared;
                var b = structuredClone(a);
                return b.length === 3 && !own(b, '0') && b.self === b && b[1][0] === b &&
                    b[2] === b.shared && b[1].shared === b.shared && b.shared !== shared;
            });
            check('getter returns source itself and GC retains graph', function () {
                var a = new Array(3);
                Object.defineProperty(a, '1', { enumerable: true, get: function () { if (typeof gc === 'function') gc(); return a; } });
                a.self = a;
                var b = structuredClone(a);
                if (typeof gc === 'function') gc();
                return b.length === 3 && b[1] === b && b.self === b && !own(b, '0') && !own(b, '2');
            });
            check('reentrant clone has independent graph memory', function () {
                var a = [], inner;
                Object.defineProperty(a, '0', { enumerable: true, get: function () { inner = structuredClone([7]); return inner; } });
                var b = structuredClone(a);
                return b[0] !== inner && data(b[0], '0', 7);
            });
            check('array subclass and species hooks are not used', function () {
                var calls = 0;
                class Sub extends Array { static get [Symbol.species]() { calls++; throw 'species'; } }
                var a = new Sub(3); a[1] = 7; a.label = 9;
                Object.defineProperty(a, 'constructor', { value: function () { throw 'constructor'; } });
                var b = structuredClone(a);
                return calls === 0 && Object.getPrototypeOf(b) === Array.prototype && b.length === 3 && data(b, '1', 7) && data(b, 'label', 9);
            });
            check('arguments are not Array exotic objects', function () {
                var a = (function () { return arguments; })(7), error;
                try { structuredClone(a); } catch (e) { error = e; }
                return error && error.name === 'DataCloneError';
            });
            check('array-owned byte views preserve buffer aliases without transfer', function () {
                var a = [], buffer = new ArrayBuffer(4), view = new Uint8Array(buffer);
                view[0] = 7; a.buffer = buffer; a.view = view; a.again = view; a[0] = buffer;
                var b = structuredClone(a);
                return buffer.byteLength === 4 && b.buffer !== buffer && b.buffer === b[0] && b.view.buffer === b.buffer && b.view === b.again && b.view[0] === 7;
            });
            check('successful buffer transfer still preserves named array edges', function () {
                var a = new Array(3), buffer = new ArrayBuffer(4), view = new Uint8Array(buffer);
                view[0] = 7; a[1] = buffer; a.buffer = buffer;
                var b = structuredClone(a, { transfer: [buffer] });
                return buffer.byteLength === 0 && b.length === 3 && b[1] === b.buffer && new Uint8Array(b.buffer)[0] === 7;
            });
            return failures.length ? failures.length + '/' + checks + ': ' + failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 50") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 50");
}
