// Phase 1466, finding 1466: the bytecode VM evaluates +, ==/!=, relational
// comparisons, bitwise/shift/exponentiation operators, nullish coalescing,
// compound and logical assignments, and BigInt arithmetic/updates via the
// ECMAScript abstract operations rather than host conversions.
TEST(the_bytecode_vm_evaluates_ecmascript_operators_and_bigint) {
    using namespace litebird;
    auto agree = [](const char* source, const char* expected, JsType expected_type = JsType::String) {
        TestPage walked;
        TestPage compiled;
        JsValue w = walked.js.eval(source);
        JsValue c = compiled.js.eval_bytecode(source);
        assert(w.type == expected_type);
        assert(c.type == expected_type);
        assert(w.to_string() == expected);
        assert(c.to_string() == expected);
        if (expected_type == JsType::Number && w.number_val == 0.0) {
            assert(std::signbit(w.number_val) == std::signbit(c.number_val));
        }
    };
    auto refuse = [](const char* source) {
        TestPage page;
        bool threw = false;
        try {
            page.js.eval_bytecode(source);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        assert(threw);
    };

    // Relational and loose equality previously routed through JsValue::to_number()
    // / to_string().
    agree(R"JS([ "10" < "2", "b" > "a", undefined < 1, NaN <= NaN ].join(","))JS",
          "true,true,false,false");
    agree(R"JS([ 9007199254740993n > 9007199254740992, 10n >= "10", 10n <= "invalid" ].join(","))JS",
          "true,true,false");
    agree(R"JS([ null == undefined, null != undefined, 1 == true, 0n == "", 1e21 == 1000000000000000000000n, 9007199254740993n == 9007199254740992 ].join(","))JS",
          "true,false,true,true,true,false");

    // Addition, numeric coercions, and exact BigInt arithmetic.
    agree(R"JS(100000000000000000000n + 1n)JS", "100000000000000000001", JsType::BigInt);
    agree(R"JS(7n / 3n)JS", "2", JsType::BigInt);
    agree(R"JS((-7n) % 3n)JS", "-1", JsType::BigInt);
    agree(R"JS(-0n)JS", "0", JsType::BigInt);
    agree(R"JS(-0)JS", "0", JsType::Number);
    agree(R"JS(undefined - 1)JS", "NaN", JsType::Number);
    agree(R"JS("abc" * 2)JS", "NaN", JsType::Number);
    agree(R"JS(+"0x10")JS", "16", JsType::Number);
    agree(R"JS(~"5" + "," + ~5n + "," + typeof ~5n + "," + ~9007199254740992n)JS",
          "-6,-6,bigint,-9007199254740993");
    agree(R"JS([
        (function(){ try { return 1n + 1; } catch (e) { return e.name; } })(),
        (function(){ try { return +1n; } catch (e) { return e.name; } })(),
        (function(){ try { return 1n / 0n; } catch (e) { return e.name; } })(),
        (function(){ try { return 2n ** -1n; } catch (e) { return e.name; } })(),
        (function(){ try { return 1n >>> 1n; } catch (e) { return e.name; } })(),
        (function(){ try { return Symbol("s") - 1; } catch (e) { return e.name; } })()
    ].join(","))JS", "TypeError,TypeError,RangeError,RangeError,TypeError,TypeError");

    // Exponentiation, bitwise, shifts, and nullish coalescing.
    agree(R"JS([ 2 ** 3 ** 2, 1 ** Infinity, (-1) ** Infinity, 1 / ((-0) ** 3) ].join(","))JS",
          "512,NaN,NaN,-Infinity");
    agree(R"JS(2n ** 65n)JS", "36893488147419103232", JsType::BigInt);
    agree(R"JS([ -8 >> 1, -1 >>> 1, 1 << 33, 5 & 3, 5 | 2, 5 ^ 3 ].join(","))JS",
          "-4,2147483647,2,1,7,6");
    agree(R"JS([ 1n << 70n, -8n >> 1n, 5n & 3n, 5n | 2n, 5n ^ 3n ].join(","))JS",
          "1180591620717411303424,-4,1,7,6");
    agree(R"JS(var c = 0; [ null ?? 1, undefined ?? 2, 0 ?? ++c, "" ?? ++c, false ?? ++c, 0n ?? ++c, c ].join(","))JS",
          "1,2,0,,false,0,0");

    // Compound and logical assignments on locals, upvalues, globals, dotted and computed refs.
    agree(R"JS(
        var g = 2n; g **= 8n; g <<= 2n; g >>= 1n; g |= 1n; g ^= 3n; g &= 1023n;
        let o = { x: 3 }; o.x **= 4; o["x"] >>>= 1;
        g + "," + typeof g + "," + o.x
    )JS", "514,bigint,40");
    agree(R"JS(
        function make() {
            let x = 0n;
            return function () { x ??= 9n; x ||= 5n; x &&= 12n; return x; };
        }
        make()()
    )JS", "12", JsType::BigInt);
    agree(R"JS(
        {
            const a = 0, b = 1, c = 0n;
            const skip = (a &&= 2) + "," + (b ||= 3) + "," + (c ??= 4);
            let err = "";
            try { b &&= 9; } catch (e) { err = e.name; }
            skip + "|" + err;
        }
    )JS", "0,1,0|TypeError");
    agree(R"JS(
        let o = {}, log = "";
        Object.defineProperty(o, "x", {
            get: function () { log += "g"; return 0; },
            set: function (v) { log += "s" + v; }
        });
        let r1 = (o.x &&= 5);
        let r2 = (o.x ??= 5);
        let r3 = (o.x ||= 9);
        r1 + "," + r2 + "," + r3 + "," + log
    )JS", "0,0,9,gggs9");
    agree(R"JS(
        let o = { a: 0 }, klog = 0;
        let k = { toString: function () { klog++; return "a"; } };
        let r1 = (o[k] ??= 7);
        let r2 = (o[k] ||= 9);
        r1 + "," + r2 + "," + o.a + "," + klog
    )JS", "0,9,9,3");
    agree(R"JS(
        let tdzErr = "";
        try { let x = (x &&= 1); } catch (e) { tdzErr = e.name; }
        let globalErr = "";
        try { neverDeclaredVar1466 &&= 1; } catch (e) { globalErr = e.name; }
        let f = null; f ??= function () {};
        let g = null; (g) ??= function () {};
        tdzErr + "," + globalErr + "," + f.name + "|" + g.name
    )JS", "ReferenceError,ReferenceError,f|");

    // Prefix/postfix BigInt updates, evaluation order, and GC rooting.
    agree(R"JS(
        function counter() {
            let n = 9007199254740992n;
            return function () { return n++; };
        }
        let next = counter();
        let o = { n: 5n };
        let a = [10n];
        [ next(), next(), ++o.n, o.n--, --a["0"], a[0] ].join(",")
    )JS", "9007199254740992,9007199254740993,6,6,9,9");
    agree(R"JS(
        let log = "";
        let a = { valueOf: function () { log += "L"; return Symbol("s"); } };
        let b = { valueOf: function () { log += "R"; return 1; } };
        try { a ** b; } catch (e) { log + ":" + e.name; }
    )JS", "L:TypeError");
    agree(R"JS(
        let log = "";
        let a = { tag: 100000000000000000000n, valueOf: function () { log += "A"; gc(); return this.tag; } };
        let b = { tag: 2n, valueOf: function () { log += "B"; gc(); return this.tag; } };
        (a + b) + "|" + log
    )JS", "100000000000000000002|AB");
    agree(R"JS(
        let x = { tag: 9007199254740992n, valueOf: function () { x = null; gc(); return this.tag; } };
        let r = x++;
        r + "," + x + "," + typeof x
    )JS", "9007199254740992,9007199254740993,bigint");

    // Constant deduplication preserves signed zero and deduplicates BigInt.
    {
        TestPage page;
        const char* src = "var a = 0; var b = -0; var c = 9007199254740993n + 9007199254740993n;";
        auto fn = page.js.compile_to_bytecode(src);
        assert(fn);
        size_t big_count = 0;
        for (const JsValue& c : fn->chunk.constants) {
            if (c.type == JsType::BigInt) ++big_count;
        }
        assert(big_count == 1);

        Chunk signed_zero_chunk;
        size_t pos = signed_zero_chunk.add_constant(JsValue::make_number(0.0));
        size_t neg = signed_zero_chunk.add_constant(JsValue::make_number(-0.0));
        assert(pos != neg);
        assert(signed_zero_chunk.add_constant(JsValue::make_number(-0.0)) == neg);

        std::ostringstream dump;
        auto op_fn = page.js.compile_to_bytecode(
            "var x = 1n; x = +1; x = ~x; x++; --x; x = x ?? 2; x = (2 ** 3) & (4 | 1 ^ 2) << 1 >> 1 >>> 1;");
        op_fn->chunk.disassemble(dump, "ops");
        const std::string asm_text = dump.str();
        for (const char* name : {"OP_POWER", "OP_BIT_AND", "OP_BIT_OR", "OP_BIT_XOR",
                                 "OP_SHIFT_LEFT", "OP_SHIFT_RIGHT", "OP_SHIFT_RIGHT_UNSIGNED",
                                 "OP_INCREMENT", "OP_DECREMENT", "OP_BIT_NOT",
                                 "OP_IS_NULLISH", "OP_TO_NUMERIC", "OP_TO_NUMBER"}) {
            assert(asm_text.find(name) != std::string::npos);
        }
    }

    // Phase 1593 enabled void and strict NFE writes.
    agree("void 0", "undefined", JsType::Undefined);
    agree("try { (function f() { 'use strict'; return f &&= 1; })(); } catch (e) { e.name }", "TypeError");

    // Phase 1771 enabled `with` statements.
    agree("with ({a:1}) { a }", "1", JsType::Number);

    // Retained boundary refusal.
    refuse("function* g() { yield 1; }");
}
