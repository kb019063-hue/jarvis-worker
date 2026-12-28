// Phase 587, finding 587: ArraySetLength converts its original value twice.
TEST(array_length_performs_uint32_then_number_conversion_on_both_paths) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            var operations = [
                { name: 'defineProperty', define: true, write: function (a, v) { return Object.defineProperty(a, 'length', { value: v }) === a; } },
                { name: 'defineProperties', define: true, write: function (a, v) { return Object.defineProperties(a, { length: { value: v } }) === a; } },
                { name: 'Reflect.defineProperty', define: true, write: function (a, v) { return Reflect.defineProperty(a, 'length', { value: v }); } },
                { name: 'sloppy assignment', write: function (a, v) { a.length = v; return true; } },
                { name: 'strict assignment', strict: true, write: function (a, v) { 'use strict'; a.length = v; return true; } },
                { name: 'Reflect.set', reflectSet: true, write: function (a, v) { return Reflect.set(a, 'length', v); } }
            ];
            operations.forEach(function (op) {
                function test(label, fn) { check(op.name + ' ' + label, fn); }
                [[2, 2, 2], [2, 3, 'RangeError'], [2, NaN, 'RangeError'],
                 [3.9, 3, 3], [4294967298, 2, 2], [-4294967294, 2, 2],
                 [NaN, 0, 0], [Infinity, 0, 0], [-Infinity, 0, 0], [-0, 0, 0], [0, -0, 0]].forEach(function (entry, index) {
                    test('two conversion results ' + index, function () {
                        var a = [10, 11, 12, 13], calls = 0, hints = [], error, returned;
                        var value = {};
                        value[Symbol.toPrimitive] = function (hint) { hints.push(hint); return entry[calls++]; };
                        try { returned = op.write(a, value); } catch (e) { error = e; }
                        if (calls !== 2 || hints.join(',') !== 'number,number') return false;
                        if (entry[2] === 'RangeError') return error instanceof RangeError && a.length === 4 && a[3] === 13;
                        return !error && returned === true && a.length === entry[2] && !Object.is(a.length, -0) &&
                            (a.length === 0 || a[0] === 10);
                    });
                });
                [-1, 1.5, 4294967296, NaN, Infinity, -Infinity].forEach(function (number, index) {
                    test('unchanged invalid numeric length ' + index, function () {
                        var a = [1, 2, 3], error;
                        try { op.write(a, number); } catch (e) { error = e; }
                        return error instanceof RangeError && a.length === 3 && a[2] === 3;
                    });
                });
                [1, 2].forEach(function (at) {
                    test('conversion ' + at + ' throws with its effects intact', function () {
                        var a = [0, 1, 2], calls = 0, marker = {}, error;
                        var value = { valueOf: function () { calls++; a.push(99); if (calls === at) throw marker; return 2; } };
                        try { op.write(a, value); } catch (e) { error = e; }
                        return error === marker && calls === at && a.length === 3 + at && a[a.length - 1] === 99;
                    });
                    test('Symbol in conversion ' + at, function () {
                        var a = [0, 1, 2], calls = 0, error;
                        var value = { valueOf: function () { calls++; return calls === at ? Symbol('length') : 2; } };
                        try { op.write(a, value); } catch (e) { error = e; }
                        return error instanceof TypeError && calls === at && a.length === 3;
                    });
                });
                test('looks up valueOf twice rather than caching it', function () {
                    var a = [0, 1, 2], log = [], value = {};
                    Object.defineProperty(value, 'valueOf', { get: function () {
                        log.push('get'); return function () { log.push(this === value ? 'call' : 'wrong this'); return 2; };
                    }});
                    Object.defineProperty(value, 'toString', { get: function () { throw 'must not fall back'; } });
                    return op.write(a, value) && a.length === 2 && log.join(',') === 'get,call,get,call';
                });
                test('ordinary primitive fallback runs twice', function () {
                    var a = [0, 1, 2], log = [];
                    var value = {
                        valueOf: function () { log.push('valueOf'); return {}; },
                        toString: function () { log.push('toString'); return '2'; }
                    };
                    return op.write(a, value) && a.length === 2 && log.join(',') === 'valueOf,toString,valueOf,toString';
                });
                test('looks up the exotic conversion method twice', function () {
                    var a = [0, 1, 2], gets = 0, calls = 0, value = {};
                    Object.defineProperty(value, Symbol.toPrimitive, { get: function () {
                        gets++; return function (hint) { if (this !== value || hint !== 'number' || arguments.length !== 1) throw 'bad call'; calls++; return 2; };
                    }});
                    return op.write(a, value) && a.length === 2 && gets === 2 && calls === 2;
                });
                test('second conversion effects precede the length write', function () {
                    var a = [0, 1, 2, 3], calls = 0;
                    var value = { valueOf: function () { calls++; a.length = calls === 1 ? 1 : 5; return 2; } };
                    return op.write(a, value) && calls === 2 && a.length === 2 && a[0] === 0 && !(1 in a);
                });
                test('mismatch retains effects but does not write the requested length', function () {
                    var a = [0, 1, 2, 3], calls = 0, error;
                    var value = { valueOf: function () { a.marker = ++calls; return calls === 1 ? 2 : 3; } };
                    try { op.write(a, value); } catch (e) { error = e; }
                    return error instanceof RangeError && calls === 2 && a.marker === 2 && a.length === 4;
                });
                test('readonly assignment skips coercion but a definition still converts', function () {
                    var a = [0, 1, 2], calls = 0, error, returned;
                    Object.defineProperty(a, 'length', { writable: false });
                    var value = { valueOf: function () { calls++; return 3; } };
                    try { returned = op.write(a, value); } catch (e) { error = e; }
                    return a.length === 3 && calls === (op.define ? 2 : 0) &&
                        (op.strict ? error instanceof TypeError : !error) && (!op.reflectSet || returned === false);
                });
                [1, 2].forEach(function (at) {
                    test('reads writability after conversion ' + at, function () {
                        var a = [0, 1, 2], calls = 0, error, returned;
                        var value = { valueOf: function () {
                            if (++calls === at) Object.defineProperty(a, 'length', { writable: false });
                            return 0;
                        }};
                        try { returned = op.write(a, value); } catch (e) { error = e; }
                        var throws = op.strict || op.define && op.name !== 'Reflect.defineProperty';
                        return calls === 2 && a.length === 3 && !Object.getOwnPropertyDescriptor(a, 'length').writable &&
                            (throws ? error instanceof TypeError : !error) &&
                            (!(op.reflectSet || op.name === 'Reflect.defineProperty') || returned === false);
                    });
                });
                test('same-value write preserves a readonly bit set during conversion', function () {
                    var a = [0, 1, 2], calls = 0;
                    var value = { valueOf: function () {
                        calls++; Object.defineProperty(a, 'length', { writable: false }); return 3;
                    }};
                    return op.write(a, value) && calls === 2 && a.length === 3 &&
                        !Object.getOwnPropertyDescriptor(a, 'length').writable;
                });
                test('same-value write after a conversion freezes the array', function () {
                    var a = [0, 1, 2], calls = 0;
                    var value = { valueOf: function () { calls++; Object.freeze(a); return 3; } };
                    return op.write(a, value) && calls === 2 && a.length === 3 && Object.isFrozen(a) &&
                        !Object.getOwnPropertyDescriptor(a, 'length').writable;
                });
                test('ordinary length properties do not coerce their value', function () {
                    var a = { length: 0 }, calls = 0;
                    var value = { valueOf: function () { calls++; throw 'not an array'; } };
                    return op.write(a, value) && a.length === value && calls === 0;
                });
                test('collection during second conversion', function () {
                    var a = [0, 1, 2], calls = 0;
                    var value = { valueOf: function () { if (++calls === 2 && typeof gc === 'function') gc(); return 2; } };
                    return op.write(a, value) && calls === 2 && a.length === 2 && a[1] === 1;
                });
            });
            check('array constructors do not use ArraySetLength coercion for object arguments', function () {
                var calls = 0, value = { valueOf: function () { calls++; throw 'constructor element'; } };
                var a = Array(value), b = new Array(value);
                return calls === 0 && a.length === 1 && b.length === 1 && a[0] === value && b[0] === value;
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 199") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 199");
}
