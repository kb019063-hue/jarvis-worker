// Phase 576, finding 576: legacy setYear has its own mapping and snapshot order.
TEST(date_set_year_maps_legacy_years_and_preserves_conversion_order) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var method = Date.prototype.setYear, failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function same(a, b) { return a === b || a !== a && b !== b; }
            function typeError(fn) {
                try { fn(); } catch (e) { return e instanceof TypeError; }
                return false;
            }
            // setFullYear supplies calendar/timezone arithmetic, but not setYear's
            // 0..99 mapping, branding, coercion, snapshot or invalid-Date handling.
            function expected(start, number) {
                var year = Math.trunc(number);
                if (year >= 0 && year <= 99) year += 1900;
                var date = new Date(start);
                if (date.getTime() !== date.getTime()) {
                    date = new Date(2000, 0, 1, 0, 0, 0, 0);
                }
                return date.setFullYear(year);
            }
            check('method exists', function () { return typeof method === 'function'; });
            check('method name and length', function () { return method.name === 'setYear' && method.length === 1; });
            check('prototype data descriptor', function () {
                var d = Object.getOwnPropertyDescriptor(Date.prototype, 'setYear');
                return d.value === method && d.writable && !d.enumerable && d.configurable;
            });
            ['name', 'length'].forEach(function (key) {
                check('function metadata descriptor ' + key, function () {
                    var d = Object.getOwnPropertyDescriptor(method, key);
                    return !d.writable && !d.enumerable && d.configurable;
                });
            });
            check('not constructible', function () { return typeError(function () { new method(2000); }); });
            check('no prototype property', function () { return !Object.prototype.hasOwnProperty.call(method, 'prototype'); });
            [undefined, null, false, 1, 'date', {}, Object.create(Date.prototype), Date.prototype].forEach(function (receiver, index) {
                check('brands receiver before converting year ' + index, function () {
                    var calls = 0;
                    var year = { valueOf: function () { calls++; throw 'must not convert'; } };
                    return typeError(function () { method.call(receiver, year); }) && calls === 0;
                });
            });
            var ordinary = new Date(2000, 6, 15, 12, 34, 56, 789).getTime();
            var leap = new Date(2000, 1, 29, 12, 34, 56, 789).getTime();
            [ordinary, leap, 0, -1, NaN].forEach(function (start, index) {
                [-271822, -10000, -1.9, -1, -0.9, -0, 0, 0.9, 1, 9, 49, 50,
                 99, 99.9, 100, 100.9, 1899, 1900, 2000, 2024, 10000, 275761,
                 1e100, NaN, Infinity, -Infinity].forEach(function (year) {
                    check('calendar ' + index + ' year ' + String(year), function () {
                        var date = new Date(start), want = expected(start, year);
                        var result = method.call(date, year);
                        return same(result, want) && same(date.getTime(), want);
                    });
                });
            });
            [undefined, null, true, false, '', '99', '100', 'not a year'].forEach(function (year, index) {
                check('primitive conversion ' + index, function () {
                    var date = new Date(ordinary), want = expected(ordinary, Number(year));
                    return same(method.call(date, year), want) && same(date.getTime(), want);
                });
            });
            check('omitted argument writes NaN', function () {
                var date = new Date(ordinary);
                return isNaN(method.call(date)) && isNaN(date.getTime());
            });
            [ordinary, NaN].forEach(function (start, index) {
                check('number hint and one conversion ' + index, function () {
                    var date = new Date(start), hints = [];
                    var year = {};
                    year[Symbol.toPrimitive] = function (hint) { hints.push(hint); return 99; };
                    var want = expected(start, 99);
                    return method.call(date, year) === want && date.getTime() === want && hints.join(',') === 'number';
                });
                check('snapshot before mutation during conversion ' + index, function () {
                    var date = new Date(start), calls = 0, want = expected(start, 99);
                    var year = { valueOf: function () { calls++; date.setTime(86400000 * 500); return 99; } };
                    return method.call(date, year) === want && date.getTime() === want && calls === 1;
                });
                check('throw preserves conversion side effect ' + index, function () {
                    var date = new Date(start), marker = {}, caught;
                    var year = { valueOf: function () { date.setTime(123); throw marker; } };
                    try { method.call(date, year); } catch (e) { caught = e; }
                    return caught === marker && date.getTime() === 123;
                });
                check('NaN argument overwrites conversion side effect ' + index, function () {
                    var date = new Date(start);
                    var year = { valueOf: function () { date.setTime(123); return NaN; } };
                    return isNaN(method.call(date, year)) && isNaN(date.getTime());
                });
                check('ordinary conversion falls back to toString ' + index, function () {
                    var date = new Date(start), log = [];
                    var year = {
                        valueOf: function () { log.push('valueOf'); return {}; },
                        toString: function () { log.push('toString'); return '99'; }
                    };
                    return method.call(date, year) === expected(start, 99) && log.join(',') === 'valueOf,toString';
                });
                check('Symbol conversion throws without writing ' + index, function () {
                    var date = new Date(start);
                    return typeError(function () { method.call(date, Symbol('year')); }) && same(date.getTime(), start);
                });
            });
            check('valid snapshot survives conversion invalidation', function () {
                var date = new Date(ordinary), want = expected(ordinary, 99);
                return method.call(date, { valueOf: function () { date.setTime(NaN); return 99; } }) === want && date.getTime() === want;
            });
            check('invalid snapshot recovers at local January 1 midnight', function () {
                var date = new Date(NaN);
                var result = method.call(date, 2001);
                return result === new Date(2001, 0, 1, 0, 0, 0, 0).getTime() &&
                    date.getMonth() === 0 && date.getDate() === 1 && date.getHours() === 0;
            });
            check('extra arguments are ignored', function () {
                var date = new Date(ordinary), bad = { valueOf: function () { throw 'extra'; } };
                return method.call(date, 99, bad, bad) === expected(ordinary, 99);
            });
            check('uses internal slot rather than overridden methods', function () {
                var date = new Date(ordinary), want = expected(ordinary, 99);
                ['getTime', 'valueOf', 'getFullYear', 'getMonth', 'setFullYear'].forEach(function (key) {
                    Object.defineProperty(date, key, { get: function () { throw 'must not read'; } });
                });
                return method.call(date, 99) === want && Date.prototype.getTime.call(date) === want;
            });
            check('receiver remains rooted during conversion collection', function () {
                var date = new Date(ordinary), want = expected(ordinary, 99);
                var year = { valueOf: function () { if (typeof gc === 'function') gc(); return 99; } };
                return method.call(date, year) === want && date.getTime() === want;
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 171") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 171");
}
