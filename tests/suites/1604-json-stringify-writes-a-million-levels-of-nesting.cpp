// Phase 1604, finding 1604: `JSON.stringify` refused a deep value, where
// Chromium 158.0.8127.0 writes it.
//
// A value nests as deeply as it is made, and the browser writes a million
// levels of plain nesting (1,000,000 `[` → 2,000,000 characters). The writer
// here recursed through the native stack and refused at 30,000 — and at 100,000
// in the form measured here. The plain walk (no replacer, no allow list, no
// gap) now keeps its containers in a vector of frames, as the reader does since
// Phase 1573. The indented and replacer walks still recurse, and refuse a
// million levels in both engines (`RangeError`), which is what the browser does.
//
// Measured against Chromium 158.0.8127.0 on 10 December 2026: the thirteen
// lines below are the same browser's, one per call.
TEST(json_stringify_writes_a_million_levels_of_nesting) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><body><p>x</p></body>");
    page.js.eval(R"JS(
        // The browser's answers, in order.
        var expected = [
            'arr10000 ok 20000',
            'arr100000 ok 200000',
            'arr1000000 ok 2000000',
            'obj10000 ok 60001',
            'obj100000 ok 600001',
            'obj300000 ok 1800001',
            'indent1m throw RangeError',
            'replacer1m throw RangeError',
            'cycle throw TypeError',
            'tojson ok {"a":1}',
            'args ok "{\\"0\\":1,\\"1\\":2,\\"2\\":3}"',
            'holes ok [1,[null,3],null,null,{"y":2}]',
            'keys ok {"é":1,"a\\"b":2}',
        ];
        var lines = [];
        function say(s) { lines.push(s); }
        function arrDeep(n) { return '['.repeat(n) + ']'.repeat(n); }
        function objDeep(n) { return '{"a":'.repeat(n) + '1' + '}'.repeat(n); }
        function attempt(name, f) {
            try { say(name + ' ok ' + f()); }
            catch (e) { say(name + ' throw ' + (e && e.name)); }
        }
        attempt('arr10000', function () { return JSON.stringify(JSON.parse(arrDeep(10000))).length; });
        attempt('arr100000', function () { return JSON.stringify(JSON.parse(arrDeep(100000))).length; });
        attempt('arr1000000', function () { return JSON.stringify(JSON.parse(arrDeep(1000000))).length; });
        attempt('obj10000', function () { return JSON.stringify(JSON.parse(objDeep(10000))).length; });
        attempt('obj100000', function () { return JSON.stringify(JSON.parse(objDeep(100000))).length; });
        attempt('obj300000', function () { return JSON.stringify(JSON.parse(objDeep(300000))).length; });
        var million = JSON.parse(arrDeep(1000000));
        attempt('indent1m', function () { return JSON.stringify(million, null, 2).length; });
        attempt('replacer1m', function () { return JSON.stringify(million, function (k, v) { return v; }).length; });
        var cyc = {}; cyc.self = cyc;
        attempt('cycle', function () { return JSON.stringify(cyc); });
        attempt('tojson', function () { return JSON.stringify({ a: { toJSON: function () { return 1; } } }); });
        attempt('args', function () { return JSON.stringify((function (a, b, c) { return JSON.stringify(arguments); })(1, 2, 3)); });
        attempt('holes', function () { return JSON.stringify([1, [, 3], function () {}, undefined, { x: undefined, y: 2 }]); });
        attempt('keys', function () { return JSON.stringify({ "\u00e9": 1, "a\"b": 2 }); });
        var failures = [];
        for (var i = 0; i < expected.length; i++) {
            if (lines[i] !== expected[i]) failures.push((i + 1) + ': ' + lines[i] + ' not ' + expected[i]);
        }
        if (lines.length !== expected.length) failures.push('lines ' + lines.length + ' not ' + expected.length);
        window.__failures = failures.join('; ');
        window.__checks = expected.length;
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
    assert(static_cast<int>(page.js.eval("window.__checks").to_number()) == 13);
}
