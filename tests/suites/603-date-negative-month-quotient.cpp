// Phase 603: floor the mathematical month quotient before binary64 rounding.
TEST(date_month_quotient_is_floored_exactly) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var cases = [
                [6004799503160662, -72057594037927936, -62146137600000],
                [12009599006321324, -144115188075855872, -62156764800000],
                [24019198012642648, -288230376151711744, -62146137600000],
                [-6004799503160661, 72057594037927936, -62156764800000],
                [768614336404564608, -9223372036854775808, -62156764800000],
                [2000, -1.5, 944006400000],
                [2000, 12.9, 978307200000],
                [2000, 9223372036854775808, NaN],
                [2000, -1.7976931348623157e308, NaN]
            ];
            for (var i = 0; i < cases.length; ++i) {
                var c = cases[i], a = Date.UTC(c[0], c[1], 1);
                var b = new Date(0).setUTCFullYear(c[0], c[1], 1), expected = c[2];
                if (expected !== expected ? (a === a || b === b) : (a !== expected || b !== expected))
                    return "bad:" + i + ":" + a + ":" + b;
            }
            return "ok " + cases.length * 2;
        })()
    )JS");
    assert(result.type == JsType::String);
    assert(result.string_val.str() == "ok 18");
}
