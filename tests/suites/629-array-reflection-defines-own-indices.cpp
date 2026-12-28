// Phase 629, finding 629: array reflection defines indices; it never assigns.
TEST(array_reflection_validates_descriptors_before_defining_own_indices) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var checks = 0, failures = [];
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function same(a, b) { return Object.is(a, b); }
            function data(a, key, v, w, e, c) {
                var d = Object.getOwnPropertyDescriptor(a, key);
                return !!d && same(d.value, v) && d.writable === w && d.enumerable === e && d.configurable === c && !('get' in d);
            }
            [false, true].forEach(function (reflect) {
                var prefix = reflect ? 'Reflect ' : 'Object ';
                function define(a, key, desc) {
                    if (reflect) return Reflect.defineProperty(a, key, desc);
                    try { return Object.defineProperty(a, key, desc) === a; }
                    catch (e) { if (e instanceof TypeError) return false; throw e; }
                }
                [0, 3, 100000, 4294967294].forEach(function (index) {
                    ['setter', 'getter', 'readonly data'].forEach(function (kind) {
                        check(prefix + 'ignores inherited ' + kind + ' at ' + index, function () {
                            var a = [], proto = Object.create(Array.prototype), gets = 0, sets = 0;
                            var d = { configurable: true };
                            if (kind === 'readonly data') { d.value = 7; d.writable = false; }
                            else {
                                d.get = function () { gets++; throw 'inherited getter'; };
                                if (kind === 'setter') d.set = function () { sets++; throw 'inherited setter'; };
                            }
                            Object.defineProperty(proto, String(index), d);
                            Object.setPrototypeOf(a, proto);
                            return define(a, String(index), { value: 99, writable: true, enumerable: true, configurable: true }) &&
                                gets === 0 && sets === 0 && a.length === index + 1 && data(a, String(index), 99, true, true, true);
                        });
                    });
                });
                ['dense', 'hole', 'mapped'].forEach(function (kind) {
                    [undefined, false, true].forEach(function (w) {
                        [undefined, false, true].forEach(function (e) {
                            [undefined, false, true].forEach(function (c) {
                                [false, true].forEach(function (hasValue) {
                                    check(prefix + kind + ' partial ' + w + e + c + hasValue, function () {
                                        var a = kind === 'hole' ? new Array(1) : [7], d = {};
                                        if (kind === 'mapped') Object.defineProperty(a, '0', { writable: false, enumerable: false });
                                        if (w !== undefined) d.writable = w;
                                        if (e !== undefined) d.enumerable = e;
                                        if (c !== undefined) d.configurable = c;
                                        if (hasValue) d.value = 99;
                                        var oldW = kind === 'dense', oldE = kind === 'dense', oldC = kind !== 'hole';
                                        var expected = hasValue ? 99 : kind === 'hole' ? undefined : 7;
                                        var finalW = w === undefined ? oldW : w, finalE = e === undefined ? oldE : e;
                                        var finalC = c === undefined ? oldC : c;
                                        if (!define(a, '0', d) || a.length !== 1 || !data(a, '0', expected, finalW, finalE, finalC)) return false;
                                        a[0] = 101;
                                        return same(a[0], finalW ? 101 : expected) && (delete a[0]) === finalC &&
                                            Object.prototype.hasOwnProperty.call(a, '0') === !finalC;
                                    });
                                });
                            });
                        });
                    });
                });
                ['seal', 'freeze', 'preventExtensions'].forEach(function (method) {
                    [
                        { desc: {}, accepted: true },
                        { desc: { value: 7 }, accepted: true },
                        { desc: { value: 99 }, accepted: method !== 'freeze' },
                        { desc: { writable: false }, accepted: true },
                        { desc: { configurable: false }, accepted: true },
                        { desc: { enumerable: true }, accepted: true },
                        { desc: { enumerable: false }, accepted: method === 'preventExtensions' },
                        { desc: { configurable: true }, accepted: method === 'preventExtensions' },
                        { desc: { writable: true }, accepted: method !== 'freeze' },
                        { desc: { get: function () { return 99; } }, accepted: method === 'preventExtensions' }
                    ].forEach(function (test, i) {
                        check(prefix + method + ' dense validation ' + i, function () {
                            var a = [7]; Object[method](a);
                            var ok = define(a, '0', test.desc);
                            if (ok !== test.accepted || a.length !== 1 || !Object.prototype.hasOwnProperty.call(a, '0')) return false;
                            if (!ok) return a[0] === 7;
                            if ('get' in test.desc) return a[0] === 99;
                            var d = Object.getOwnPropertyDescriptor(a, '0');
                            return same(d.value, 'value' in test.desc ? test.desc.value : 7) &&
                                d.writable === ('writable' in test.desc ? test.desc.writable : method !== 'freeze') &&
                                d.enumerable === ('enumerable' in test.desc ? test.desc.enumerable : true) &&
                                d.configurable === ('configurable' in test.desc ? test.desc.configurable : method === 'preventExtensions');
                        });
                    });
                    check(prefix + method + ' hole refuses without changing length', function () {
                        var a = new Array(2); Object[method](a);
                        return define(a, '1', { value: 99, writable: true, enumerable: true, configurable: true }) === false &&
                            a.length === 2 && !Object.prototype.hasOwnProperty.call(a, '1');
                    });
                });
                [NaN, -0, 0].forEach(function (v) {
                    check(prefix + 'frozen SameValue ' + String(v) + (1 / v), function () {
                        var a = Object.freeze([v]);
                        return define(a, '0', { value: v }) && same(a[0], v) &&
                            define(a, '0', { value: same(v, -0) ? 0 : -0 }) === false && same(a[0], v);
                    });
                });
                check(prefix + 'readonly SameValue NaN preserves the existing payload', function () {
                    function nan(low) {
                        var d = new DataView(new ArrayBuffer(8));
                        d.setUint32(0, low, true); d.setUint32(4, 0x7ff80000, true);
                        return d.getFloat64(0, true);
                    }
                    var a = Object.freeze([nan(1)]), d = new DataView(new ArrayBuffer(8));
                    if (!define(a, '0', { value: nan(2) })) return false;
                    d.setFloat64(0, a[0], true);
                    return d.getUint32(0, true) === 1;
                });
                [0, 3, 100000, 4294967294].forEach(function (index) {
                    check(prefix + 'readonly length refuses index ' + index, function () {
                        var a = []; Object.defineProperty(a, 'length', { writable: false });
                        return define(a, String(index), { value: 99, writable: true, enumerable: true, configurable: true }) === false &&
                            a.length === 0 && !Object.prototype.hasOwnProperty.call(a, String(index));
                    });
                    check(prefix + 'own plain index precedes a later inherited setter ' + index, function () {
                        var a = [], calls = 0, proto = Object.create(Array.prototype);
                        if (!define(a, String(index), { value: 7, writable: true, enumerable: true, configurable: true })) return false;
                        Object.defineProperty(proto, String(index), { configurable: true, set: function () { calls++; } });
                        Object.setPrototypeOf(a, proto);
                        a[index] = 99;
                        return calls === 0 && data(a, String(index), 99, true, true, true);
                    });
                    check(prefix + 'sparse or dense readonly assignment ' + index, function () {
                        var a = [];
                        if (!define(a, String(index), { value: 7, writable: false, configurable: true })) return false;
                        a[index] = 99;
                        return a[index] === 7 && data(a, String(index), 7, false, false, true);
                    });
                    check(prefix + 'sparse or dense own setter assignment ' + index, function () {
                        var a = [], calls = 0, receiver, get = function () { return 7; };
                        var set = function (v) { receiver = this; calls++; if (v !== 99) throw 'wrong value'; };
                        if (!define(a, String(index), { get: get, set: set, configurable: true })) return false;
                        a[index] = 99;
                        var d = Object.getOwnPropertyDescriptor(a, String(index));
                        return calls === 1 && receiver === a && a[index] === 7 && d.get === get && d.set === set;
                    });
                    check(prefix + 'accessor index growth ' + index, function () {
                        var a = [], gets = 0, get = function () { gets++; return 7; };
                        if (!define(a, String(index), { get: get, configurable: true })) return false;
                        if (typeof gc === 'function') gc();
                        var d = Object.getOwnPropertyDescriptor(a, String(index));
                        return a.length === index + 1 && gets === 0 && d.get === get && !d.enumerable && d.configurable &&
                            a[index] === 7 && gets === 1 && define(a, String(index), { value: 99 }) &&
                            data(a, String(index), 99, false, false, true) && a[index] === 99;
                    });
                });
                check(prefix + 'full flags without value creates undefined', function () {
                    var a = [];
                    return define(a, '2', { writable: true, enumerable: true, configurable: true }) &&
                        a.length === 3 && data(a, '2', undefined, true, true, true) && !(0 in a) && !(1 in a);
                });
                check(prefix + 'generic descriptor keeps accessor identity without reading it', function () {
                    var a = [], gets = 0, get = function () { gets++; return 7; }, set = function () {};
                    Object.defineProperty(a, '0', { get: get, set: set, configurable: true });
                    if (!define(a, '0', { enumerable: true })) return false;
                    var d = Object.getOwnPropertyDescriptor(a, '0');
                    return gets === 0 && d.get === get && d.set === set && d.enumerable && d.configurable;
                });
                check(prefix + 'sparse nonconfigurable descriptor survives failed redefinition', function () {
                    var a = []; Object.defineProperty(a, '100000', { value: 7 });
                    return define(a, '100000', { value: 99, configurable: true }) === false && a.length === 100001 &&
                        data(a, '100000', 7, false, false, false) && a[100000] === 7;
                });
                check(prefix + 'descriptor getter abrupt completion propagates unchanged', function () {
                    var a = [], sentinel = {}, d = {}, caught;
                    Object.defineProperty(d, 'value', { get: function () { throw sentinel; } });
                    try { define(a, '0', d); } catch (e) { caught = e; }
                    return caught === sentinel && a.length === 0 && !(0 in a);
                });
                check(prefix + 'non-index boundary does not grow length', function () {
                    var a = [];
                    return define(a, '4294967295', { value: 99 }) && a.length === 0 && data(a, '4294967295', 99, false, false, false);
                });
            });
            return failures.length ? failures.length + '/' + checks + ': ' + failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 472") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 472");
}
