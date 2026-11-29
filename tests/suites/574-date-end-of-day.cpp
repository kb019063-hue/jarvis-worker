// Phase 574: 24:00 permits only zero-valued subordinate components.
TEST(date_end_of_day_validates_all_fraction_digits) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var dates = ["2024-02-29", "2000-12-31"];
            var starts = [1709164800000, 978220800000];
            var hours = [0, 23, 24], minutes = [0, 1, 59], seconds = [0, 1];
            var fractions = ["", ".000", ".0000", ".0001", ".000001", ".0100", ".1000", ".9999"];
            var suffixes = ["Z", "+02:30", "-05:45"], offsets = [0, 150, -345];
            var count = 0;
            function pad(n) { return n < 10 ? "0" + n : String(n); }
            for (var d = 0; d < dates.length; ++d)
                for (var h = 0; h < hours.length; ++h)
                    for (var m = 0; m < minutes.length; ++m)
                        for (var s = 0; s < seconds.length; ++s)
                            for (var f = 0; f < fractions.length; ++f)
                                for (var z = 0; z < suffixes.length; ++z) {
                                    var frac = fractions[f];
                                    var text = dates[d] + "T" + pad(hours[h]) + ":" +
                                        pad(minutes[m]) + ":" + pad(seconds[s]) + frac + suffixes[z];
                                    var nonzero = frac !== "" && /[1-9]/.test(frac);
                                    var invalid = hours[h] === 24 && (minutes[m] || seconds[s] || nonzero);
                                    var ms = frac ? Number((frac.slice(1) + "000").slice(0, 3)) : 0;
                                    var expected = starts[d] + ((hours[h] * 60 + minutes[m] - offsets[z]) * 60000) + seconds[s] * 1000 + ms;
                                    var a = Date.parse(text), b = new Date(text).getTime();
                                    if (invalid ? (a === a || b === b) : (a !== expected || b !== expected))
                                        return "bad:" + text + ":" + a + ":" + b;
                                    count += 2;
                                }
            var local = Date.parse("2024-02-29T24:00:00.0000");
            if (local !== new Date(2024, 2, 1).getTime()) return "bad local";
            if (!isNaN(Date.parse("2024-02-29T24:00:00.0001"))) return "bad local fraction";
            if (!isNaN(Date.parse("2024-02-29T24:01:00"))) return "bad local minute";
            return "ok " + count;
        })()
    )JS");
    assert(result.type == JsType::String);
    assert(result.string_val.str() == "ok 1728");
}
