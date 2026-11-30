// Phase 580, finding 580: a zero timezone offset is positive zero.
TEST(date_timezone_offset_uses_subtraction_and_preserves_positive_zero) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var method = Date.prototype.getTimezoneOffset, failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function typeError(fn) {
                try { fn(); } catch (e) { return e instanceof TypeError; }
                return false;
            }
            // Reconstruct the local wall clock without consulting the offset
            // getter under test. All sampled years are above Date.UTC's 0..99 rule.
            function wallClock(date) {
                return Date.UTC(date.getFullYear(), date.getMonth(), date.getDate(),
                    date.getHours(), date.getMinutes(), date.getSeconds(), date.getMilliseconds());
            }
            check('name and length', function () { return method.name === 'getTimezoneOffset' && method.length === 0; });
            check('prototype data descriptor', function () {
                var d = Object.getOwnPropertyDescriptor(Date.prototype, 'getTimezoneOffset');
                return d.value === method && d.writable && !d.enumerable && d.configurable;
            });
            ['name', 'length'].forEach(function (key) {
                check('metadata descriptor ' + key, function () {
                    var d = Object.getOwnPropertyDescriptor(method, key);
                    return !d.writable && !d.enumerable && d.configurable;
                });
            });
            check('has no prototype', function () { return !Object.prototype.hasOwnProperty.call(method, 'prototype'); });
            check('not constructible', function () { return typeError(function () { new method(); }); });
            [undefined, null, false, 1, 'date', {}, Object.create(Date.prototype), Date.prototype].forEach(function (receiver, index) {
                check('rejects non-Date receiver ' + index, function () {
                    return typeError(function () { method.call(receiver); });
                });
            });
            [0, -0, -1, 1, -86400000, 86400000,
             Date.UTC(1969, 6, 1, 12, 34, 56, 789),
             Date.UTC(2000, 0, 15, 12, 34, 56, 789), Date.UTC(2000, 6, 15, 12, 34, 56, 789),
             Date.UTC(2024, 0, 15, 12, 34, 56, 789), Date.UTC(2024, 6, 15, 12, 34, 56, 789),
             Date.UTC(2024, 2, 10, 6, 59, 59, 999), Date.UTC(2024, 2, 10, 7),
             Date.UTC(2024, 2, 31, 0, 59, 59, 999), Date.UTC(2024, 2, 31, 1),
             Date.UTC(2024, 9, 27, 0, 59, 59, 999), Date.UTC(2024, 9, 27, 1),
             Date.UTC(2024, 10, 3, 5, 59, 59, 999), Date.UTC(2024, 10, 3, 6)].forEach(function (time, index) {
                var date = new Date(time), local = wallClock(date), want = (date.getTime() - local) / 60000;
                check('offset arithmetic and sign ' + index, function () { return Object.is(method.call(date), want); });
                check('zero offset has positive reciprocal ' + index, function () {
                    return want !== 0 || 1 / method.call(date) === Infinity;
                });
                check('offset reconstructs local wall clock ' + index, function () {
                    return date.getTime() - method.call(date) * 60000 === local;
                });
            });
            [NaN, Infinity, -Infinity].forEach(function (time, index) {
                check('invalid Date remains NaN ' + index, function () { return isNaN(method.call(new Date(time))); });
            });
            check('ignores extra arguments', function () {
                var date = new Date(0), want = (date.getTime() - wallClock(date)) / 60000;
                var bad = { valueOf: function () { throw 'must not convert'; }, toString: function () { throw 'must not convert'; } };
                return Object.is(method.call(date, bad, bad), want);
            });
            check('uses DateValue rather than overridden getters', function () {
                var date = new Date(0), want = (date.getTime() - wallClock(date)) / 60000;
                ['getTime', 'valueOf', 'getFullYear', 'getUTCFullYear', 'getMonth', 'getDate'].forEach(function (key) {
                    Object.defineProperty(date, key, { get: function () { throw 'must not read'; } });
                });
                return Object.is(method.call(date), want);
            });
            check('offset and its sign survive collection', function () {
                var date = new Date(0), want = (date.getTime() - wallClock(date)) / 60000;
                if (typeof gc === 'function') gc();
                return Object.is(method.call(date), want);
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 77") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 77");
}
