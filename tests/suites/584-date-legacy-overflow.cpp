// Phase 584: legacy Date numeric fields must not overflow a signed int.
TEST(date_legacy_numeric_fields_are_bounded) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var base = 1709632800000;
            var bad = ["2147483648", "4294967296", "4294967297",
                "99999999999999999999999999999999999999999999999999999999999999999999999999999999"];
            var cases = [], count = 0;
            function add(s, expected) { cases.push([s, expected]); }
            add("Mar 5 2024 10:00:00 GMT", base);
            add("Mar 5 2024 10:59:59 GMT", base + 3599000);
            add("Mar 5 2024 10:00:00 GMT+0530", base - 330 * 60000);
            add("Mar 5 2024 10:00:00 GMT-0500", base + 300 * 60000);
            for (var i = 0; i < bad.length; ++i)
                for (var prefix = 0; prefix < 2; ++prefix) {
                    var n = (prefix ? "0000" : "") + bad[i];
                    add("Mar 5 2024 10:" + n + ":00 GMT", NaN);
                    add("Mar 5 2024 10:00:" + n + " GMT", NaN);
                    add("Mar 5 2024 10:00:00 GMT+" + n, NaN);
                }
            var zeros = ["0000", "0000000000", "00000000000000000000000000000000000000000000000000000000000000000000000000000000"];
            for (var z = 0; z < zeros.length; ++z) {
                add("Mar 5 2024 10:" + zeros[z] + ":00 GMT", base);
                add("Mar 5 2024 10:00:" + zeros[z] + " GMT", base);
                add("Mar 5 2024 10:00:00 GMT+" + zeros[z], z == 0 ? base : NaN);
            }
            // Unseparated legacy offsets have at most four digits.
            add("Mar 5 2024 10:00:00 GMT+2147483647", NaN);
            add("Mar 5 2024 10:00:00 GMT-2147483647", NaN);
            for (var j = 0; j < cases.length; ++j) {
                var a = Date.parse(cases[j][0]), b = new Date(cases[j][0]).getTime();
                var expected = cases[j][1];
                if (expected !== expected ? (a === a || b === b) : (a !== expected || b !== expected))
                    return "bad:" + cases[j][0] + ":" + a + ":" + b;
                count += 2;
            }
            return "ok " + count;
        })()
    )JS");
    assert(result.type == JsType::String);
    assert(result.string_val.str() == "ok 78");
}
