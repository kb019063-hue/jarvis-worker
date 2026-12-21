// Phase 1286, finding 1286: `DataView.prototype.getFloat16` and `setFloat16`,
// ES2025's binary16 pair — the two bytes `getUint16`/`setUint16` see, whose
// value is ToFloat16 of the number, which `Math.f16round` already answered.
// Thirty-four of the standard's forty-five tests were failing and eleven
// passed *because the method was absent* (a call on `undefined` throws the
// `TypeError` those eleven assert), so the suite pins the answers by value and
// by bit pattern, and the two functions' existence by their own properties.
TEST(dataview_binary16) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    auto text = [&js](const char* source) { return js.eval(source).to_string(); };

    // The pair exists, is not a constructor, and has the shape §25.3.4.6 and
    // §25.3.4.29 give it: `length` 1 and 2, the names, and no [[Construct]].
    assert(text(R"JS(
        var out = [];
        out.push(typeof DataView.prototype.getFloat16, typeof DataView.prototype.setFloat16);
        out.push(DataView.prototype.getFloat16.length, DataView.prototype.setFloat16.length);
        out.push(DataView.prototype.getFloat16.name, DataView.prototype.setFloat16.name);
        var threw = 'no';
        try { new DataView.prototype.getFloat16(); } catch (error) { threw = error.name; }
        out.push(threw);
        out.join('|');
    )JS") == "function|function|1|2|getFloat16|setFloat16|TypeError");

    // What a store writes, by bit pattern: 1.5, 0.1, 1.0, the largest finite
    // binary16, the smallest subnormal, zeroes, infinities, and the 65520 at
    // which anything larger becomes an infinity.
    assert(text(R"JS(
        var view = new DataView(new ArrayBuffer(2));
        var cases = [1.5, 0.1, 1.0, 65504, Math.pow(2, -24), 0, -0, Infinity, -Infinity, 65520];
        var bits = [];
        for (var i = 0; i < cases.length; i++) {
            view.setFloat16(0, cases[i]);
            bits.push(view.getUint16(0).toString(16));
        }
        bits.join('|');
    )JS") == "3e00|2e66|3c00|7bff|1|0|8000|7c00|fc00|7c00");

    // Ties round to the even significand, and a value just off the midpoint
    // goes to the side it is on: at 1.0 the spacing is 2^-10.
    assert(text(R"JS(
        var view = new DataView(new ArrayBuffer(2));
        var middles = [1.00048828125, 1.00146484375, 1.0004882813, 2049, 2051];
        var got = [];
        for (var i = 0; i < middles.length; i++) {
            view.setFloat16(0, middles[i]);
            got.push(view.getFloat16(0));
        }
        // 2049 and 2051 are integers above the binary16 spacing; what matters
        // is that they round the way f16round does, which is the next block.
        got.join('|');
    )JS") == "1|1.001953125|1.0009765625|2048|2052");

    // One rounding, not two: `Math.f16round` is ToFloat16, so the value a
    // binary16 store keeps is exactly `f16round`'s answer, for every value in
    // a spread of magnitudes and both signs.
    assert(text(R"JS(
        var view = new DataView(new ArrayBuffer(2));
        var samples = [0.1, 1234.5678, -3.14159, 65519.99, 65520.01, 1e-7, 6e-8,
                       1.0009765625, 1.00048828125, 1e30, -1e-30, 0.333333333333];
        var same = true;
        for (var i = 0; i < samples.length; i++) {
            view.setFloat16(0, samples[i]);
            var got = view.getFloat16(0), want = Math.f16round(samples[i]);
            if (!(got === want || (got !== got && want !== want))) same = false;
        }
        same;
    )JS") == "true");

    // Reading is the reverse: the bytes are read in either order, and a NaN
    // is a NaN whatever its payload.
    assert(text(R"JS(
        var view = new DataView(new ArrayBuffer(4));
        view.setUint8(0, 0x42); view.setUint8(1, 0x28);
        view.setUint8(2, 0x40); view.setUint8(3, 0xe0);
        var out = [view.getFloat16(0, false), view.getFloat16(2, false),
                   view.getFloat16(0, true), view.getFloat16(1, true),
                   view.getFloat16(2, true)];
        // 0x7e01 is a NaN with a payload and 0xfc00 is minus infinity: the
        // sign bit alone does not make one, the significand's zero does.
        view.setUint16(0, 0x7e01);
        out.push(String(view.getFloat16(0)));
        view.setUint16(0, 0xfc00);
        // The reciprocal of minus infinity is minus zero, which a joined
        // string prints as "0": `Object.is` is what keeps the sign.
        out.push(view.getFloat16(0), Object.is(1 / view.getFloat16(0), -0));
        out.join('|');
    )JS") == "3.078125|2.4375|0.03326416015625|2.078125|-544|NaN|-Infinity|true");

    // The steps are in the standard's order: the index is converted first and
    // a bad one is a RangeError before any value is converted; the value is
    // converted before the bounds are checked; a detached buffer is a
    // TypeError; and the receiver must carry the internal slot.
    assert(text(R"JS(
        var view = new DataView(new ArrayBuffer(8), 0);
        var out = [];
        var poisoned = { valueOf: function () { throw new Error('valueOf ran'); } };
        try { view.setFloat16(-1.5, poisoned); } catch (error) { out.push(error.name); }
        try { view.setFloat16(0, poisoned); } catch (error) { out.push(error.message); }
        try { view.getFloat16(-1); } catch (error) { out.push(error.name); }
        try { DataView.prototype.getFloat16.call({}, 0); } catch (error) { out.push(error.name); }
        var buffer = new ArrayBuffer(4), gone = new DataView(buffer);
        buffer.transfer();  // the language's own detach, and the harness has no $262
        try { gone.getFloat16(0); } catch (error) { out.push(error.name); }
        try { gone.setFloat16(0, 1); } catch (error) { out.push(error.name); }
        out.join('|');
    )JS") == "RangeError|valueOf ran|RangeError|TypeError|TypeError|TypeError");
}
