// Phase 1232, finding 1232: legacy timezone offsets follow Chromium's measured grammar.
TEST(date_legacy_timezone_offsets_follow_chromium_grammar) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var base = 807926400000;
            var zones = ["GMT", "UTC", "UT"];
            var cases = [
                ["+0", 0], ["+1", 60], ["+01", 60], ["+001", 1], ["+0001", 1],
                ["+00001", NaN], ["+01000", NaN], ["+12345", NaN], ["+999999", NaN],
                ["-001", -1], ["-0001", -1], ["-00001", NaN],
                ["+01:00", 60], ["+0100:00", 6000], ["+01:000", 60], ["+01:000000", 60],
                ["+000100:00", 6000], ["+000001:00", 60], ["+000000:00", 0],
                ["+01:05", 65], ["+01:59", 119], ["+01:60", 60], ["+01:123", 60],
                ["+01:", 60], ["+01::00", 60], ["+01:00:", NaN], ["+01:00:00", NaN]
            ];
            var count = 0;
            function matches(actual, expected) {
                return expected !== expected ? actual !== actual : actual === expected;
            }
            for (var z = 0; z < zones.length; ++z)
                for (var i = 0; i < cases.length; ++i) {
                    var text = "Wed, 09 Aug 1995 00:00:00 " + zones[z] + cases[i][0];
                    var delta = cases[i][1];
                    var expected = delta !== delta ? NaN : base - delta * 60000;
                    var parsed = Date.parse(text);
                    var constructed = new Date(text).getTime();
                    if (!matches(parsed, expected) || !matches(constructed, expected))
                        return "bad:" + text + ":" + parsed + ":" + constructed + ":" + expected;
                    count += 2;
                }
            return "ok " + count;
        })()
    )JS");
    assert(result.type == JsType::String);
    assert(result.string_val.str() == "ok 162");
}
