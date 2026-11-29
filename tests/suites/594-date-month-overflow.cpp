// Phase 594: month normalization must not cast a huge floating remainder to int.
TEST(date_month_normalization_stays_in_integer_range) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var cases = [
                [2000, -25, 880934400000],
                [2000, -1, 944006400000],
                [2000, 12, 978307200000],
                [-6004799503160661, 72057594037927936, -62156764800000],
                [3002399751580331, -36028797018963968, -62156764800000],
                [2000, 1e308, NaN], [2000, -1e308, NaN],
                [2000, 1.7976931348623157e308, NaN],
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
