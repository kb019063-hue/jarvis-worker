// Phase 561, finding 561: display years and ISO expanded years are different.
TEST(date_display_years_are_padded_without_iso_expansion) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var checks = 0, failures = [];
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function pad(value, width) {
                var text = String(value);
                while (text.length < width) text = '0' + text;
                return text;
            }
            function displayYear(year) { return (year < 0 ? '-' : '') + pad(Math.abs(year), 4); }
            function isoYear(year) {
                return year >= 0 && year <= 9999 ? pad(year, 4) : (year < 0 ? '-' : '+') + pad(Math.abs(year), 6);
            }
            var weekdays = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
            var months = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
            function utcExpected(date) {
                return weekdays[date.getUTCDay()] + ', ' + pad(date.getUTCDate(), 2) + ' ' +
                    months[date.getUTCMonth()] + ' ' + displayYear(date.getUTCFullYear()) + ' ' +
                    pad(date.getUTCHours(), 2) + ':' + pad(date.getUTCMinutes(), 2) + ':' + pad(date.getUTCSeconds(), 2) + ' GMT';
            }
            function localExpected(date) {
                return weekdays[date.getDay()] + ' ' + months[date.getMonth()] + ' ' +
                    pad(date.getDate(), 2) + ' ' + displayYear(date.getFullYear());
            }
            function isoExpected(date) {
                return isoYear(date.getUTCFullYear()) + '-' + pad(date.getUTCMonth() + 1, 2) + '-' +
                    pad(date.getUTCDate(), 2) + 'T' + pad(date.getUTCHours(), 2) + ':' +
                    pad(date.getUTCMinutes(), 2) + ':' + pad(date.getUTCSeconds(), 2) + '.' +
                    pad(date.getUTCMilliseconds(), 3) + 'Z';
            }
            function verify(label, date) {
                check(label + ' UTC year', function () { return date.toUTCString() === utcExpected(date); });
                check(label + ' GMT year', function () { return date.toGMTString() === utcExpected(date); });
                check(label + ' local date year', function () { return date.toDateString() === localExpected(date); });
                check(label + ' combined local year', function () {
                    return date.toString() === localExpected(date) + ' ' + date.toTimeString();
                });
                check(label + ' ISO year unchanged', function () { return date.toISOString() === isoExpected(date); });
                check(label + ' ISO round trip unchanged', function () { return Date.parse(date.toISOString()) === date.getTime(); });
            }
            [-271820, -100000, -10000, -9999, -1000, -999, -100, -99, -10, -9, -2, -1,
             0, 1, 9, 10, 99, 100, 999, 1000, 9999, 10000, 10001, 99999, 100000, 275759].forEach(function (year) {
                var date = new Date(0);
                date.setUTCFullYear(year, 6, 15);
                date.setUTCHours(12, 34, 56, 0);
                verify('year ' + year, date);
            });
            [-8640000000000000, 8640000000000000, -62167219200000, -62167219200001,
             253402300800000, 253402300799999, 0].forEach(function (time) {
                verify('time ' + time, new Date(time));
            });
            var methods = ['toUTCString', 'toGMTString', 'toDateString', 'toString'];
            methods.forEach(function (name) {
                check(name + ' invalid Date remains invalid', function () {
                    return Date.prototype[name].call(new Date(NaN)) === 'Invalid Date';
                });
                [undefined, null, true, 1, 'date', {}, Object.create(Date.prototype)].forEach(function (receiver, index) {
                    check(name + ' rejects non-Date receiver ' + index, function () {
                        try { Date.prototype[name].call(receiver); } catch (e) { return e instanceof TypeError; }
                        return false;
                    });
                });
            });
            check('invalid Date still throws for ISO', function () {
                try { new Date(NaN).toISOString(); } catch (e) { return e instanceof RangeError; }
                return false;
            });
            var guarded = new Date(0);
            guarded.setUTCFullYear(-1, 6, 15);
            guarded.setUTCHours(12, 34, 56, 0);
            var expected = {
                toUTCString: utcExpected(guarded), toGMTString: utcExpected(guarded),
                toDateString: localExpected(guarded),
                toString: localExpected(guarded) + ' ' + guarded.toTimeString()
            };
            ['valueOf', 'getTime', 'getFullYear', 'getUTCFullYear', 'getDay', 'getUTCDay'].forEach(function (key) {
                Object.defineProperty(guarded, key, { get: function () { throw 'must use DateValue'; } });
            });
            methods.forEach(function (name) {
                check(name + ' reads the internal slot rather than overridden getters', function () {
                    return Date.prototype[name].call(guarded) === expected[name];
                });
            });
            check('date and ISO display survive collection', function () {
                var date = new Date(0);
                date.setUTCFullYear(-1, 6, 15);
                date.setUTCHours(12, 34, 56, 0);
                var utc = utcExpected(date), local = localExpected(date), iso = isoExpected(date);
                if (typeof gc === 'function') gc();
                return date.toUTCString() === utc && date.toDateString() === local && date.toISOString() === iso;
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 236") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 236");
}
