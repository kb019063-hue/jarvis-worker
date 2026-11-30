// Phase 617, finding 617: reviver write-back is CreateDataProperty, not Set.
TEST(json_reviver_defines_own_data_properties_without_running_setters) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function dataProperty(holder, key, value) {
                var d = Object.getOwnPropertyDescriptor(holder, key);
                return d && d.value === value && d.writable && d.enumerable && d.configurable &&
                    !('get' in d) && !('set' in d);
            }
            function parse(array, prepare, visit) {
                var holder, key = array ? '1' : 'target';
                var result = JSON.parse(array ? '[0,2.00]' : '{"start":0,"target":2.00}', function (k, value) {
                    if (!holder && k === (array ? '0' : 'start')) { holder = this; prepare(holder, key); }
                    if (this === holder && k === key) return visit(holder, key, value);
                    return value;
                });
                return { holder: holder, key: key, result: result };
            }
            [false, true].forEach(function (array) {
                var prefix = array ? 'array ' : 'object ';
                [false, true].forEach(function (late) {
                    ['accessor both', 'getter only', 'setter only', 'readonly hidden', 'writable hidden', 'readonly visible'].forEach(function (kind) {
                        check(prefix + kind + (late ? ' during callback' : ' before visit'), function () {
                            var gets = 0, sets = 0, visits = 0;
                            function install(holder, key) {
                                var d = { configurable: true, enumerable: kind === 'readonly visible' };
                                if (kind === 'accessor both' || kind === 'getter only') d.get = function () { gets++; return 7; };
                                if (kind === 'accessor both' || kind === 'setter only') d.set = function () { sets++; throw 'setter called'; };
                                if (kind === 'readonly hidden' || kind === 'writable hidden' || kind === 'readonly visible') {
                                    d.value = 7; d.writable = kind === 'writable hidden';
                                }
                                Object.defineProperty(holder, key, d);
                            }
                            var state = parse(array, function (holder, key) { if (!late) install(holder, key); }, function (holder, key) {
                                visits++;
                                if (late) install(holder, key);
                                if (typeof gc === 'function') gc();
                                return 99;
                            });
                            var expectedGets = !late && (kind === 'accessor both' || kind === 'getter only') ? 1 : 0;
                            return state.result === state.holder && visits === 1 && sets === 0 && gets === expectedGets &&
                                dataProperty(state.holder, state.key, 99);
                        });
                    });
                });
                ['setter', 'getter', 'readonly data'].forEach(function (kind) {
                    check(prefix + 'ignores inherited ' + kind, function () {
                        var gets = 0, sets = 0;
                        var state = parse(array, function (holder, key) {
                            var proto = Object.create(Object.getPrototypeOf(holder));
                            var d = { configurable: true };
                            if (kind === 'readonly data') { d.value = 7; d.writable = false; }
                            else {
                                d.get = function () { gets++; return 7; };
                                if (kind === 'setter') d.set = function () { sets++; throw 'inherited setter called'; };
                            }
                            Object.defineProperty(proto, key, d);
                            Object.setPrototypeOf(holder, proto); delete holder[key];
                        }, function () { return 99; });
                        return sets === 0 && gets === (kind === 'readonly data' ? 0 : 1) && dataProperty(state.holder, state.key, 99);
                    });
                });
                ['writable', 'readonly', 'accessor'].forEach(function (kind) {
                    check(prefix + 'ignores false definition result for non-configurable ' + kind, function () {
                        var before, sets = 0;
                        var state = parse(array, function (holder, key) {
                            var d = { configurable: false, enumerable: true };
                            if (kind === 'accessor') { d.get = function () { return 7; }; d.set = function () { sets++; throw 'nonconfig setter'; }; }
                            else { d.value = 7; d.writable = kind === 'writable'; }
                            Object.defineProperty(holder, key, d); before = Object.getOwnPropertyDescriptor(holder, key);
                        }, function () { return 99; });
                        var after = Object.getOwnPropertyDescriptor(state.holder, state.key);
                        return sets === 0 && after.value === before.value && after.writable === before.writable &&
                            after.get === before.get && after.set === before.set && !after.configurable && after.enumerable;
                    });
                });
                ['seal', 'freeze', 'preventExtensions'].forEach(function (method) {
                    check(prefix + method + ' honors own-definition rules', function () {
                        var state = parse(array, function (holder) { Object[method](holder); }, function () { return 99; });
                        return state.holder[state.key] === (method === 'preventExtensions' ? 99 : 2) &&
                            (method !== 'preventExtensions' || dataProperty(state.holder, state.key, 99));
                    });
                });
                check(prefix + 'cannot recreate a deleted property on a non-extensible holder', function () {
                    var state = parse(array, function (holder, key) { delete holder[key]; Object.preventExtensions(holder); }, function () { return 99; });
                    return !Object.prototype.hasOwnProperty.call(state.holder, state.key);
                });
            });
            check('deleted __proto__ becomes own data without changing the prototype', function () {
                var proto, replacement = { payload: true };
                var result = JSON.parse('{"__proto__":2}', function (key, value) {
                    if (key === '__proto__') { proto = Object.getPrototypeOf(this); delete this[key]; return replacement; }
                    return value;
                });
                return Object.getPrototypeOf(result) === proto && dataProperty(result, '__proto__', replacement);
            });
            check('write-back does not call replaced reflection methods', function () {
                var define = Object.defineProperty, reflect = Reflect.defineProperty, result;
                try {
                    result = JSON.parse('{"start":0,"target":2}', function (key, value) {
                        if (key === 'start') {
                            Object.defineProperty = Reflect.defineProperty = function () { throw 'author reflection'; };
                        }
                        return key === 'target' ? 99 : value;
                    });
                } finally { Object.defineProperty = define; Reflect.defineProperty = reflect; }
                return dataProperty(result, 'target', 99);
            });
            check('native descriptor record does not read Object.prototype descriptor fields', function () {
                var result;
                try {
                    result = JSON.parse('{"start":0,"target":2}', function (key, value) {
                        if (key === 'start') Object.defineProperty(Object.prototype, 'get', {
                            configurable: true, get: function () { throw 'descriptor prototype read'; }
                        });
                        return key === 'target' ? 99 : value;
                    });
                } finally { delete Object.prototype.get; }
                return dataProperty(result, 'target', 99);
            });
            check('readonly length refuses a revived index without throwing', function () {
                var state = parse(true, function () {}, function (holder) {
                    holder.length = 0;
                    Object.defineProperty(holder, 'length', { writable: false });
                    return 99;
                });
                return state.holder.length === 0 && !Object.prototype.hasOwnProperty.call(state.holder, state.key);
            });
            check('Array species definition still throws on a refused result property', function () {
                var a = [1], target = [], error;
                Object.defineProperty(target, 'length', { writable: false });
                a.constructor = {};
                a.constructor[Symbol.species] = function () { return target; };
                try { a.map(function (value) { return value; }); } catch (e) { error = e; }
                return error instanceof TypeError && target.length === 0;
            });
            check('Object definition beyond readonly length still throws', function () {
                var a = [], error;
                Object.defineProperty(a, 'length', { writable: false });
                try { Object.defineProperty(a, '0', { value: 99 }); } catch (e) { error = e; }
                return error instanceof TypeError && a.length === 0;
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 50") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 50");
}
