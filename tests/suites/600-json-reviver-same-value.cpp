// Phase 600, finding 600: reviver context.source uses SameValue, not ===.
TEST(json_reviver_source_distinguishes_signed_zero_changes) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            var cases = [
                ['-0', 0, false], ['0', -0, false],
                ['-0.0', 0, false], ['0.0', -0, false],
                ['-0e9', 0, false], ['0e9', -0, false],
                ['-1e-9999', 0, false], ['1e-9999', -0, false],
                ['-0', -0, true], ['0', 0, true],
                ['-0.0', -0, true], ['0.0', 0, true],
                ['-1e-9999', -0, true], ['1e-9999', 0, true],
                ['1e9999', Infinity, true], ['-1e9999', -Infinity, true],
                ['1.00', 1, true], ['2', 3, false],
                ['null', null, true], ['true', true, true], ['false', false, true],
                ['"\\u0061"', 'a', true], ['"a"', 'b', false],
                ['0', NaN, false], ['null', undefined, false],
                ['0', new Number(0), false]
            ];
            [false, true].forEach(function (array) {
                cases.forEach(function (entry, index) {
                    check((array ? 'array ' : 'object ') + index, function () {
                        var text = array ? '[1,' + entry[0] + ']' : '{"first":1,"target":' + entry[0] + '}';
                        var target = array ? '1' : 'target', first = array ? '0' : 'first';
                        var visits = 0, seenValue, seenContext, seenThis, root;
                        root = JSON.parse(text, function (key, value, context) {
                            if (key === first) this[target] = entry[1];
                            if (key === target) {
                                visits++; seenValue = value; seenContext = context; seenThis = this;
                                if (typeof gc === 'function') gc();
                            }
                            return value;
                        });
                        if (visits !== 1 || seenThis !== root || !Object.is(seenValue, entry[1])) return false;
                        if (Object.getPrototypeOf(seenContext) !== Object.prototype) return false;
                        var descriptor = Object.getOwnPropertyDescriptor(seenContext, 'source');
                        if (!entry[2]) return descriptor === undefined && Object.keys(seenContext).length === 0;
                        return descriptor.value === entry[0] && descriptor.writable && descriptor.enumerable && descriptor.configurable &&
                            Object.keys(seenContext).join(',') === 'source';
                    });
                });
            });
            ['-0', '0', '-0.0', '0.0', '-1e-9999', '1e-9999'].forEach(function (text) {
                check('unmodified root ' + text, function () {
                    var visits = 0, source;
                    var result = JSON.parse('  ' + text + '\n', function (key, value, context) {
                        visits++; source = context.source; return value;
                    });
                    return visits === 1 && source === text && Object.is(result, text[0] === '-' ? -0 : 0);
                });
            });
            check('a getter changing zero sign invalidates source', function () {
                var context, getterCalls = 0;
                var result = JSON.parse('{"first":1,"target":-0}', function (key, value, c) {
                    if (key === 'first') Object.defineProperty(this, 'target', {
                        configurable: true, enumerable: true, get: function () { getterCalls++; return 0; }
                    });
                    if (key === 'target') context = c;
                    return value;
                });
                return getterCalls === 1 && Object.is(result.target, 0) && !('source' in context);
            });
            check('restoring the original sign before the visit preserves source', function () {
                var source;
                JSON.parse('{"first":1,"target":-0.00}', function (key, value, context) {
                    if (key === 'first') { this.target = 0; this.target = -0; }
                    if (key === 'target') source = context.source;
                    return value;
                });
                return source === '-0.00';
            });
            check('duplicate key source is the final signed-zero spelling', function () {
                var visits = 0, source;
                var result = JSON.parse('{"target":0,"target":-0e1}', function (key, value, context) {
                    if (key === 'target') { visits++; source = context.source; }
                    return value;
                });
                return visits === 1 && source === '-0e1' && Object.is(result.target, -0);
            });
            check('mutation also invalidates the final duplicate key source', function () {
                var context;
                JSON.parse('{"first":1,"target":0,"target":-0e1}', function (key, value, c) {
                    if (key === 'first') this.target = 0;
                    if (key === 'target') context = c;
                    return value;
                });
                return !('source' in context);
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 62") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 62");
}
