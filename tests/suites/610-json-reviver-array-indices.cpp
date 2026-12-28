// Phase 610, finding 610: arrays are walked by captured length, not own keys.
TEST(json_reviver_visits_array_indices_instead_of_enumerable_properties) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            var original = '0=1@1.00|1=2@2.00|2=3@3.00';
            var missing = '0=1@1.00|1=undefined@absent|2=3@3.00';
            var cases = [
                ['unchanged', function (a) { return a; }, original],
                ['hole before walk', function (a) { delete a[1]; return a; }, missing],
                ['all holes before walk', function (a) { delete a[0]; delete a[1]; delete a[2]; return a; },
                    '0=undefined@absent|1=undefined@absent|2=undefined@absent'],
                ['grow before walk', function (a) { a.length = 5; return a; }, original + '|3=undefined@absent|4=undefined@absent'],
                ['shrink before walk', function (a) { a.length = 1; return a; }, '0=1@1.00'],
                ['non-enumerable index', function (a) {
                    Object.defineProperty(a, '1', { enumerable: false, configurable: false, writable: false }); return a;
                }, original],
                ['non-enumerable getter', function (a) {
                    Object.defineProperty(a, '1', { configurable: true, enumerable: false, get: function () {
                        if (this !== a) throw 'wrong getter receiver'; return 20;
                    }}); return a;
                }, '0=1@1.00|1=20@absent|2=3@3.00', function (k, v) { return k === '1' ? undefined : v; }],
                ['named property ignored', function (a) { a.extra = 4; return a; }, original],
                ['leading-zero key ignored', function (a) { a['01'] = 4; return a; }, original],
                ['negative key ignored', function (a) { a['-1'] = 4; return a; }, original],
                ['maximum non-index ignored', function (a) { a['4294967295'] = 4; return a; }, original],
                ['symbol key ignored', function (a) { a[Symbol('extra')] = 4; return a; }, original],
                ['empty array ignores named property', function () { var a = []; a.extra = 4; return a; }, ''],
                ['fresh sparse array', function () { return [, 7, ,]; }, '0=undefined@absent|1=7@absent|2=undefined@absent'],
                ['fresh dense array', function () { return [4, 5]; }, '0=4@absent|1=5@absent'],
                ['inherited hole value', function (a) {
                    var p = Object.create(Array.prototype);
                    Object.defineProperty(p, '1', { value: 9, writable: true, configurable: true });
                    delete a[1]; Object.setPrototypeOf(a, p); return a;
                }, '0=1@1.00|1=9@absent|2=3@3.00'],
                ['future hole filled during walk', function (a) { delete a[1]; return a; },
                    '0=1@1.00|1=9@absent|2=3@3.00', function (k, v, a) { if (k === '0') a[1] = 9; return v; }],
                ['future original index deleted during walk', function (a) { return a; }, missing,
                    function (k, v, a) { if (k === '0') delete a[1]; return v; }],
                ['shrink during walk retains captured length', function (a) { return a; },
                    '0=1@1.00|1=undefined@absent|2=undefined@absent',
                    function (k, v, a) { if (k === '0') a.length = 1; return v; }],
                ['growth during walk is not visited', function (a) { return a; }, original,
                    function (k, v, a) { if (k === '0') { a[3] = 4; a[4] = 5; } return v; }],
                ['named property added during walk is ignored', function (a) { return a; }, original,
                    function (k, v, a) { if (k === '0') a.extra = 4; return v; }],
                ['future index becomes hidden during walk', function (a) { return a; }, original,
                    function (k, v, a) { if (k === '0') Object.defineProperty(a, '1', { enumerable: false }); return v; }]
            ];
            cases.forEach(function (entry) {
                check(entry[0], function () {
                    var array, seen = [], collected = false;
                    var result = JSON.parse('{"start":0,"items":[1.00,2.00,3.00]}', function (key, value, context) {
                        if (key === 'start') { array = entry[1](this.items); this.items = array; }
                        if (this === array) {
                            seen.push(key + '=' + String(value) + '@' +
                                (Object.prototype.hasOwnProperty.call(context, 'source') ? context.source : 'absent'));
                            if (!collected && typeof gc === 'function') { collected = true; gc(); }
                            return entry[3] ? entry[3](key, value, array) : value;
                        }
                        return value;
                    });
                    return result.items === array && seen.join('|') === entry[2];
                });
            });
            check('a missing index can be created by the reviver', function () {
                var a;
                JSON.parse('{"start":0,"items":[1,2,3]}', function (key, value) {
                    if (key === 'start') { a = this.items; delete a[1]; }
                    if (this === a && key === '1') return 99;
                    return value;
                });
                return a[1] === 99 && Object.prototype.hasOwnProperty.call(a, '1');
            });
            check('a missing index can throw', function () {
                var a, marker = {}, error;
                try {
                    JSON.parse('{"start":0,"items":[1,2]}', function (key, value) {
                        if (key === 'start') { a = this.items; delete a[1]; }
                        if (this === a && key === '1') throw marker;
                        return value;
                    });
                } catch (e) { error = e; }
                return error === marker;
            });
            check('getter for an ignored named property is never called', function () {
                var gets = 0;
                JSON.parse('{"start":0,"items":[1]}', function (key, value) {
                    if (key === 'start') Object.defineProperty(this.items, 'extra', {
                        enumerable: true, get: function () { gets++; throw 'not an index'; }
                    });
                    return value;
                });
                return gets === 0;
            });
            check('array-like objects still use enumerable keys', function () {
                var item, seen = [];
                JSON.parse('{"start":0,"items":[]}', function (key, value) {
                    if (key === 'start') { item = { 1: 7, length: 3, extra: 8 }; this.items = item; }
                    if (this === item) seen.push(key);
                    return value;
                });
                return seen.join(',') === '1,length,extra';
            });
            check('arguments are objects, not arrays', function () {
                var item, seen = [];
                JSON.parse('{"start":0,"items":[]}', function (key, value) {
                    if (key === 'start') {
                        item = (function () { return arguments; })(4, 5);
                        delete item[0]; item.extra = 8; this.items = item;
                    }
                    if (this === item) seen.push(key);
                    return value;
                });
                return seen.join(',') === '1,extra';
            });
            check('root array captures length before its first callback', function () {
                var seen = [];
                var result = JSON.parse('[1,2]', function (key, value) {
                    if (Array.isArray(this)) {
                        seen.push(key);
                        if (key === '0') { this.length = 4; this.extra = 9; }
                    }
                    return value;
                });
                return seen.join(',') === '0,1' && result.length === 4 && result.extra === 9;
            });
            check('maximum array length does not require a materialized key list', function () {
                var a, visits = 0, marker = {}, error;
                try {
                    JSON.parse('{"start":0,"items":[1]}', function (key, value) {
                        if (key === 'start') { a = this.items; a.length = 4294967295; }
                        if (this === a) { visits++; if (key !== '0') throw 'wrong index'; throw marker; }
                        return value;
                    });
                } catch (e) { error = e; }
                return visits === 1 && error === marker;
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 29") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 29");
}
