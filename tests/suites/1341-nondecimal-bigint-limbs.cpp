// Phase 1341, finding 1341: non-decimal BigInt parsing must preserve the
// value across 32-bit limbs, including a final partial limb.
TEST(nondecimal_bigint_limb_boundaries) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function(){" + body + "})()").to_string();
    };
    auto expect = [&](const std::string& body, const std::string& expected) {
        const std::string actual = ask(body);
        if (actual != expected) {
            std::cerr << "1341 expected: " << expected << "\n1341 actual:   " << actual << "\n";
        }
        assert(actual == expected);
    };

    // Strings and literals cross both 32-bit and 64-bit boundaries. The
    // expected decimal values are independently readable from Node/V8.
    expect(R"JS(
        var cases = [
            ['0x123456789', '4886718345'],
            ['0x100000000', '4294967296'],
            ['0x100000001', '4294967297'],
            ['0b100000000000000000000000000000000', '4294967296'],
            ['0b100000000000000000000000000000001', '4294967297'],
            ['0o40000000000', '4294967296'],
            ['0o40000000001', '4294967297'],
            ['0xffffffffffffffff', '18446744073709551615'],
            ['0x10000000000000000', '18446744073709551616'],
            ['4886718345', '4886718345'],
            ['-4886718345', '-4886718345']
        ], out = [];
        for (var i = 0; i < cases.length; ++i) out.push(BigInt(cases[i][0]).toString());
        return out.join('|');
    )JS", "4886718345|4294967296|4294967297|4294967296|4294967297|4294967296|4294967297|18446744073709551615|18446744073709551616|4886718345|-4886718345");

    expect(R"JS(
        return [
            (0x123456789n).toString(),
            (0x100000000n).toString(),
            (0b100000000000000000000000000000001n).toString(),
            (0o40000000001n).toString(),
            (0x1234_5678_9n).toString(),
            (0x123456789abcdef0123456789n).toString(16)
        ].join('|');
    )JS", "4886718345|4294967296|4294967297|4294967297|4886718345|123456789abcdef0123456789");

    // DataView uses the same ToBigInt string conversion as the constructor.
    expect(R"JS(
        var d = new DataView(new ArrayBuffer(8)), out = [];
        d.setBigUint64(0, '0x123456789', true);
        out.push(d.getBigUint64(0, true).toString());
        d.setBigInt64(0, '0b100000000000000000000000000000001', false);
        out.push(d.getBigInt64(0, false).toString());
        d.setBigUint64(0, '0o40000000001', true);
        out.push(d.getBigUint64(0, true).toString());
        return out.join('|');
    )JS", "4886718345|4294967297|4294967297");

    // The parser must still reject incomplete prefixes, misplaced separators,
    // invalid digits, and separators in strings (only literals allow them).
    expect(R"JS(
        var inputs = ['0x', '0b', '0o', '0x_1', '0b_1', '0o_1', '0x1_', '0b1__0', '0x1g', '0x1_0'],
            out = [];
        for (var i = 0; i < inputs.length; ++i) {
            try { BigInt(inputs[i]); out.push('accepted'); }
            catch (e) { out.push(e.name); }
        }
        return out.join('|');
    )JS", "SyntaxError|SyntaxError|SyntaxError|SyntaxError|SyntaxError|SyntaxError|SyntaxError|SyntaxError|SyntaxError|SyntaxError");
}
