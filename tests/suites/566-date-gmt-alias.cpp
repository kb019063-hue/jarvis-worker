// Phase 566, finding 566: the legacy GMT name is a function alias, not a wrapper.
TEST(date_gmt_string_is_the_utc_function_with_independent_property_slots) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var proto = Date.prototype, utc = proto.toUTCString, gmt = proto.toGMTString;
            var failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function typeError(fn) {
                try { fn(); } catch (e) { return e instanceof TypeError; }
                return false;
            }
            check('initial alias identity', function () { return gmt === utc; });
            check('descriptor values are identical', function () {
                return Object.getOwnPropertyDescriptor(proto, 'toGMTString').value ===
                    Object.getOwnPropertyDescriptor(proto, 'toUTCString').value;
            });
            check('inherited aliases have the same identity', function () {
                var date = new Date(0);
                return date.toGMTString === date.toUTCString && date.toGMTString === gmt;
            });
            ['toUTCString', 'toGMTString'].forEach(function (key) {
                var fn = proto[key];
                check(key + ' prototype data descriptor', function () {
                    var d = Object.getOwnPropertyDescriptor(proto, key);
                    return d.value === fn && d.writable && !d.enumerable && d.configurable &&
                        !Object.prototype.hasOwnProperty.call(d, 'get');
                });
                check(key + ' original function name', function () { return fn.name === 'toUTCString'; });
                check(key + ' length', function () { return fn.length === 0; });
                ['name', 'length'].forEach(function (property) {
                    check(key + ' metadata descriptor ' + property, function () {
                        var d = Object.getOwnPropertyDescriptor(fn, property);
                        return !d.writable && !d.enumerable && d.configurable;
                    });
                });
                check(key + ' has no prototype', function () {
                    return !Object.prototype.hasOwnProperty.call(fn, 'prototype');
                });
                check(key + ' is not constructible', function () {
                    return typeError(function () { new fn(); });
                });
                [undefined, null, false, 1, 'date', {}, Object.create(proto), proto].forEach(function (receiver, index) {
                    check(key + ' brands receiver ' + index, function () {
                        return typeError(function () { fn.call(receiver); });
                    });
                });
                check(key + ' invalid Date', function () { return fn.call(new Date(NaN)) === 'Invalid Date'; });
                check(key + ' ignores supplied arguments', function () {
                    var bad = { valueOf: function () { throw 'must not convert'; },
                                toString: function () { throw 'must not convert'; } };
                    return fn.call(new Date(0), bad, bad) === 'Thu, 01 Jan 1970 00:00:00 GMT';
                });
            });
            [
                [0, 'Thu, 01 Jan 1970 00:00:00 GMT'],
                [-1, 'Wed, 31 Dec 1969 23:59:59 GMT'],
                [-62198755200000, 'Fri, 01 Jan -0001 00:00:00 GMT'],
                [-62167219200000, 'Sat, 01 Jan 0000 00:00:00 GMT'],
                [253402300800000, 'Sat, 01 Jan 10000 00:00:00 GMT'],
                [-8640000000000000, 'Tue, 20 Apr -271821 00:00:00 GMT'],
                [8640000000000000, 'Sat, 13 Sep 275760 00:00:00 GMT']
            ].forEach(function (entry, index) {
                check('UTC exact output ' + index, function () { return utc.call(new Date(entry[0])) === entry[1]; });
                check('GMT exact output ' + index, function () { return gmt.call(new Date(entry[0])) === entry[1]; });
            });
            check('shared function expando is observed through both names', function () {
                utc.aliasMarker = 566;
                try { return gmt.aliasMarker === 566 && proto.toGMTString.aliasMarker === 566; }
                finally { delete utc.aliasMarker; }
            });
            check('function metadata mutation reaches the alias', function () {
                var original = Object.getOwnPropertyDescriptor(utc, 'name');
                try {
                    Object.defineProperty(utc, 'name', { value: 'shared UTC function' });
                    return gmt.name === 'shared UTC function';
                } finally { Object.defineProperty(utc, 'name', original); }
            });
            check('replacing UTC slot does not retarget GMT', function () {
                try {
                    proto.toUTCString = function () { throw 'must not forward'; };
                    return proto.toGMTString === gmt && gmt.call(new Date(0)) === 'Thu, 01 Jan 1970 00:00:00 GMT';
                } finally { proto.toUTCString = utc; }
            });
            check('replacing GMT slot does not replace UTC', function () {
                try {
                    proto.toGMTString = function () { return 'replacement'; };
                    return proto.toUTCString === utc && proto.toGMTString() === 'replacement' &&
                        utc.call(new Date(0)) === 'Thu, 01 Jan 1970 00:00:00 GMT';
                } finally { proto.toGMTString = gmt; }
            });
            check('GMT property is independently configurable', function () {
                var original = Object.getOwnPropertyDescriptor(proto, 'toGMTString');
                try { return delete proto.toGMTString && !Object.prototype.hasOwnProperty.call(proto, 'toGMTString') && proto.toUTCString === utc; }
                finally { Object.defineProperty(proto, 'toGMTString', original); }
            });
            check('UTC property is independently configurable', function () {
                var original = Object.getOwnPropertyDescriptor(proto, 'toUTCString');
                try { return delete proto.toUTCString && !Object.prototype.hasOwnProperty.call(proto, 'toUTCString') && proto.toGMTString === gmt; }
                finally { Object.defineProperty(proto, 'toUTCString', original); }
            });
            check('GMT reads DateValue rather than overridden getters', function () {
                var date = new Date(0);
                ['getTime', 'valueOf', 'getUTCFullYear', 'toUTCString'].forEach(function (key) {
                    Object.defineProperty(date, key, { get: function () { throw 'must not read'; } });
                });
                return gmt.call(date) === 'Thu, 01 Jan 1970 00:00:00 GMT';
            });
            check('alias remains callable after collection', function () {
                var date = new Date(0);
                if (typeof gc === 'function') gc();
                return gmt === utc && gmt.call(date) === 'Thu, 01 Jan 1970 00:00:00 GMT';
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 59") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 59");
}
