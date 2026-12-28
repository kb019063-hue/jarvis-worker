// Phase 1319, finding 1319: Canvas lineWidth uses Web IDL numeric conversion.
TEST(canvas_linewidth_assignment_uses_webidl_conversion) {
    using namespace litebird;
    TestPage page;
    auto& js = page.js;

    js.eval(R"JS(
        function fresh() { return new OffscreenCanvas(16, 16).getContext('2d'); }
        var x = fresh();
        x.lineWidth = '3';
    )JS");
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 3.0);

    js.eval("x = fresh(); x.lineWidth = ' 5 '; ");
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 5.0);
    js.eval("x = fresh(); x.lineWidth = '5e1'; ");
    assert(js.eval("x.lineWidth").to_number() == 50.0);
    js.eval("x = fresh(); x.lineWidth = '0x10'; ");
    assert(js.eval("x.lineWidth").to_number() == 16.0);
    js.eval("x = fresh(); x.lineWidth = true; ");
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 1.0);
    js.eval("x = fresh(); x.lineWidth = 0.1; ");
    assert(js.eval("x.lineWidth").to_number() == static_cast<double>(static_cast<float>(0.1)));
    js.eval("x = fresh(); x.lineWidth = '1e40'; ");
    assert(js.eval("x.lineWidth").to_number() == static_cast<double>(std::numeric_limits<float>::max()));
    js.eval("x = fresh(); x.lineWidth = '1e-50'; x.save(); x.lineWidth = 9; x.restore();");
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 0.0);

    js.eval(R"JS(
        x = fresh();
        var conversionLog = [];
        var convertedWidth = {
            get valueOf() {
                conversionLog.push('get valueOf');
                return function() {
                    conversionLog.push('call valueOf');
                    return 2.5;
                };
            },
            get toString() {
                conversionLog.push('get toString');
                return function() {
                    conversionLog.push('call toString');
                    return '7';
                };
            }
        };
        x.lineWidth = convertedWidth;
    )JS");
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 2.5);
    assert(js.eval("conversionLog.join(',')").to_string() == "get valueOf,call valueOf");

    js.eval(R"JS(
        x = fresh(); x.lineWidth = 4;
        var conversionSentinel = { marker: 'conversion error' };
        var caughtConversion;
        try {
            x.lineWidth = { valueOf: function() { throw conversionSentinel; } };
        } catch (error) {
            caughtConversion = error;
        }
        x.beginPath(); x.moveTo(8, 2); x.lineTo(8, 14);
    )JS");
    assert(js.eval("caughtConversion === conversionSentinel").is_truthy());
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 4.0);
    assert(js.eval("x.isPointInStroke(9.5, 8)").is_truthy());

    js.eval(R"JS(
        x = fresh(); x.lineWidth = 6;
        x.lineWidth = '3px';
        x.lineWidth = '3.5abc';
        x.lineWidth = 0;
        x.lineWidth = -2;
        x.lineWidth = NaN;
        x.lineWidth = Infinity;
        x.lineWidth = false;
        x.lineWidth = null;
        var symbolError = '';
        try { x.lineWidth = Symbol('width'); } catch (e) { symbolError = e.name; }
    )JS");
    assert(js.eval("symbolError").to_string() == "TypeError");
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 6.0);

    // An explicit own property is an author shadow, not the native attribute.
    js.eval(R"JS(
        x = fresh();
        Object.defineProperty(x, 'lineWidth', {
            value: 'author', writable: true, configurable: true
        });
        x.lineWidth = '8';
        x.beginPath(); x.moveTo(8, 2); x.lineTo(8, 14);
    )JS");
    assert(js.eval("x.lineWidth").to_string() == "8");
    assert(js.eval("typeof x.lineWidth").to_string() == "string");
    assert(!js.eval("x.isPointInStroke(11, 8)").is_truthy());

    js.eval(R"JS(
        x = fresh(); var assigned = '';
        Object.defineProperty(x, 'lineWidth', {
            get: function() { return 'author getter'; },
            set: function(value) { assigned = typeof value + ':' + value; },
            configurable: true
        });
        x.lineWidth = '8';
        x.beginPath(); x.moveTo(8, 2); x.lineTo(8, 14);
    )JS");
    assert(js.eval("x.lineWidth").to_string() == "author getter");
    assert(js.eval("assigned").to_string() == "string:8");
    assert(!js.eval("x.isPointInStroke(11, 8)").is_truthy());

    // HTML and offscreen contexts share this assignment path.
    js.eval("var html = document.createElement('canvas').getContext('2d'); html.lineWidth = '3';");
    assert(js.eval("typeof html.lineWidth").to_string() == "number");
    assert(js.eval("html.lineWidth").to_number() == 3.0);
    js.eval(R"JS(
        Object.defineProperty(html, 'lineWidth', {
            value: 'author', writable: true, configurable: true
        });
        html.lineWidth = '8';
        html.beginPath(); html.moveTo(8, 2); html.lineTo(8, 14);
    )JS");
    assert(js.eval("typeof html.lineWidth").to_string() == "string");
    assert(js.eval("html.lineWidth").to_string() == "8");
    assert(!js.eval("html.isPointInStroke(11, 8)").is_truthy());

    js.eval("x = fresh(); x.lineWidth = '3'; x.save(); x.lineWidth = 9; x.restore();");
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    assert(js.eval("x.lineWidth").to_number() == 3.0);

    // One ToNumber conversion, and the outer assignment wins over a nested
    // write made by valueOf while its argument is being converted.
    js.eval(R"JS(
        x = fresh(); var conversions = 0;
        var reentrantWidth = { valueOf: function() {
            conversions++;
            x.lineWidth = 9;
            return 3;
        }};
        x.lineWidth = reentrantWidth;
    )JS");
    assert(js.eval("conversions").to_number() == 1.0);
    assert(js.eval("x.lineWidth").to_number() == 3.0);
}
