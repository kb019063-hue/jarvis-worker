// Phase 569: timezone components are bounded before an ISO parse succeeds.
TEST(date_rejects_out_of_range_numeric_offsets) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var dates = ["2024-03-05T12:34:56.789", "2000-01-01T00:00:00.000"];
            var bases = [1709642096789, 946684800000];
            var hours = [0, 1, 12, 23, 24, 25, 99];
            var minutes = [0, 1, 30, 59, 60, 61, 99];
            var count = 0;
            function pad(n) { return n < 10 ? "0" + n : String(n); }
            for (var d = 0; d < dates.length; ++d)
                for (var sign = 0; sign < 2; ++sign)
                    for (var h = 0; h < hours.length; ++h)
                        for (var m = 0; m < minutes.length; ++m)
                            for (var colon = 0; colon < 2; ++colon) {
                                var text = dates[d] + (sign ? "-" : "+") +
                                    pad(hours[h]) + (colon ? ":" : "") + pad(minutes[m]);
                                var invalid = hours[h] > 23 || minutes[m] > 59;
                                var expected = bases[d] - (sign ? -1 : 1) *
                                    (hours[h] * 60 + minutes[m]) * 60000;
                                var a = Date.parse(text), b = new Date(text).getTime();
                                if (invalid ? (a === a || b === b) : (a !== expected || b !== expected))
                                    return "bad:" + text + ":" + a + ":" + b;
                                count += 2;
                            }
            return "ok " + count;
        })()
    )JS");
    assert(result.type == JsType::String);
    assert(result.string_val.str() == "ok 784");
}
