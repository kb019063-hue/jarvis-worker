// Remaining row-76 early-error, sloppy `let`, template escape, and global
// declaration rules (ECMA-262 §12.9.6, §13.3.9.1, §14.3.1, §14.7.4.1, §14.7.5,
// §15.3, §16.1.7; every verdict cross-checked against Node v22.22.3).
TEST(for_heads_templates_sloppy_let_and_restricted_globals) {
    using namespace litebird;

    const auto refuses = [](const char* source) {
        TestPage page;
        page.js.eval(source);
        return page.js.last_eval_failed();
    };
    const auto refuses_syntax = [](const char* source) {
        try {
            JsLexer lexer(source);
            JsParser parser(lexer.tokenize_all());
            (void)parser.parse_program();
            return false;
        } catch (const JsSyntaxError&) {
            return true;
        }
    };
    const auto eval_str = [](const char* source) {
        TestPage page;
        JsValue v = page.js.eval(source);
        assert(!page.js.last_eval_failed());
        return v.to_string();
    };
    const auto both_eq = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        JsValue a = walked.js.eval(source);
        assert(!walked.js.last_eval_failed());
        assert(a.to_string() == expected);
        JsValue b = compiled.js.eval_bytecode(source);
        assert(!compiled.js.last_eval_failed());
        assert(b.to_string() == expected);
    };

    // 1. C-style `for (let/const ...)` head/body var clashes (§14.7.4.1).
    assert(refuses_syntax("for (let x; false;) { var x; }"));
    assert(refuses_syntax("for (const x = 0; false;) { var x; }"));
    assert(refuses_syntax("for (let x = 0; false;) var x = 1;"));
    assert(refuses_syntax("for (const x = 0; false;) { { var x; } }"));
    assert(refuses_syntax("for (let [x, x] = [1, 2]; false;) {}"));
    assert(!refuses("for (let x = 0; false;) { let x = 1; }"));
    assert(!refuses("for (let x = 0; false;) { function x() {} }"));
    assert(!refuses("for (let x = 0; false;) { var y = 1; }"));
    assert(!refuses("for (let x = (() => { var x = 1; return x; })(); false;) {}"));

    // 2. `for (async of ...)` & `for (let ...)` lookahead + `for await` (§14.7.5).
    assert(refuses_syntax("for (async of [1]) {}"));
    assert(refuses_syntax("for (async\nof [1]) {}"));
    assert(refuses_syntax("for (let of [1]) {}"));
    assert(refuses_syntax("for (let.x of [1]) {}"));
    assert(refuses_syntax("for (let[0] = 1; false;) {}"));
    assert(refuses_syntax("for (let[0] in {}) {}"));
    assert(refuses_syntax("async function f() { for await (let of [1]) {} }"));
    assert(refuses_syntax("async function f() { for await (let.x of [1]) {} }"));
    assert(refuses_syntax("async function f() { for await (var x in {}) {} }"));
    assert(refuses_syntax("async function f() { for await (var x = 0; false;) {} }"));
    assert(refuses_syntax("\"use strict\"; for (let in {}) {}"));
    assert(refuses_syntax("\"use strict\"; for (let = 1; false;) {}"));
    assert(refuses_syntax("for (let of => {}; false;) {}"));

    assert(eval_str("var async = 0; for ((async) of [7]) {} async") == "7");
    assert(eval_str("var async = 0; for (\\u0061sync of [8]) {} async") == "8");
    assert(eval_str("var async = {x: 0}; for (async.x of [9]) {} async.x") == "9");
    assert(eval_str("var async = ''; for (async in {k: 1}) {} async") == "k");
    assert(!refuses("for (async of => {}; false;) {}"));
    assert(!refuses("async function f() { var async; for await (async of [1]) {} }"));
    assert(eval_str("var let = 0; for (let = 3; let < 5; let++) {} let") == "5");
    assert(eval_str("var let = 11; for (let; false;) {} let") == "11");
    assert(eval_str("var let = ''; for (let in {ab: 1}) {} let") == "ab");
    assert(eval_str("var let = {x: ''}; for (let.x in {cd: 1}) {} let.x") == "cd");
    assert(eval_str("var let = 0; for ((let) of [12]) {} let") == "12");
    assert(eval_str("var let = 0; for (\\u006cet of [13]) {} let") == "13");
    assert(eval_str("var out = 0; for (let of of [14]) { out = of; } out") == "14");

    // 3. Arrow ASI & contextual single-parameter arrows (§15.3).
    assert(refuses_syntax("var af = ()\n=> {};"));
    assert(refuses_syntax("var af = (x)\n=> x;"));
    assert(refuses_syntax("var af = (a = 1)\n=> a;"));
    assert(refuses_syntax("var af = (...a)\n=> a;"));
    assert(refuses_syntax("var af = async ()\n=> 1;"));
    assert(refuses_syntax("var af = yield\n=> 1;"));
    assert(refuses_syntax("var af = let\n=> 1;"));
    assert(refuses_syntax("var af = await\n=> 1;"));
    assert(refuses_syntax("\"use strict\"; var af = yield => 1;"));
    assert(refuses_syntax("\"use strict\"; var af = let => 1;"));
    assert(refuses_syntax("function* g() { var af = yield => 1; }"));
    assert(refuses_syntax("async function a() { var af = await => 1; }"));
    both_eq("var f = yield => yield + 1; var g = let => let * 2; var h = await => await - 3; f(10) + g(10) + h(10)",
            "38");

    // 4. Optional chaining before a tagged template (§13.3.9.1).
    assert(refuses_syntax("const a = { b: () => 1 }; a?.b`hi`;"));
    assert(refuses_syntax("const a = null; a?.b`hi`;"));
    assert(refuses_syntax("const a = { b: () => () => 1 }; a?.b()`hi`;"));
    assert(refuses_syntax("const a = [() => 1]; a?.[0]`hi`;"));
    assert(refuses_syntax("const a = { b: { c: () => 1 } }; a?.b.c`hi`;"));
    assert(refuses_syntax("const a = () => 1; a?.`hi`;"));
    assert(eval_str("const a = { b: s => s[0] }; (a?.b)`ok`") == "ok");

    // 5. Tagged template invalid escapes & raw CRLF/CR line continuation (§12.9.6).
    assert(refuses_syntax("`\\x1`"));
    assert(refuses_syntax("`\\u123`"));
    assert(refuses_syntax("`\\u{}`"));
    assert(refuses_syntax("`\\u{110000}`"));
    assert(refuses_syntax("`\\uD83D\\u12`"));
    assert(refuses_syntax("`\\01`"));
    assert(refuses_syntax("`\\8`"));

    both_eq(
        "function tag(s, a, b) { return JSON.stringify([s[0] === undefined, s[1] === undefined, s[2], s.raw[0], s.raw[1], s.raw[2], a, b]); }"
        "tag`\\x1${42}\\u{g}\\u12\\01\\1\\8\\9${7}ok`",
        "[true,true,\"ok\",\"\\\\x1\",\"\\\\u{g}\\\\u12\\\\01\\\\1\\\\8\\\\9\",\"ok\",42,7]");
    both_eq(
        "function tag(s) { return JSON.stringify([s[0] === undefined, s.raw[0]]); } tag`\\u{110000}`",
        "[true,\"\\\\u{110000}\"]");
    both_eq(
        "function tag(s) { return JSON.stringify([s[0], s.raw[0]]); } tag`\\u{0000000000000000000041}`",
        "[\"A\",\"\\\\u{0000000000000000000041}\"]");
    both_eq(
        "function tag(s) { return JSON.stringify([s[0] === undefined, s.raw[0]]); } tag`\\u{1000000000000000000000000}`",
        "[true,\"\\\\u{1000000000000000000000000}\"]");
    both_eq(
        "function tag(s, v) { return JSON.stringify([s[0] === undefined, s[1], s.raw[0], s.raw[1], v]); } tag`\\u{${9}}`",
        "[true,\"}\",\"\\\\u{\",\"}\",9]");
    both_eq(
        "function tag(s) { return JSON.stringify([s[0] === undefined, s.raw[0]]); } tag`\\x\\``",
        "[true,\"\\\\x\\\\`\"]");
    both_eq(
        "function tag(s) { return JSON.stringify([s[0] === undefined, s.raw[0]]); } tag`\\uD83D\\u12`",
        "[true,\"\\\\uD83D\\\\u12\"]");
    both_eq(
        "function tag(s) { return JSON.stringify([s[0], s.raw[0]]); } tag`a\\\r\nb\\\rc\\\nd`",
        "[\"abcd\",\"a\\\\\\nb\\\\\\nc\\\\\\nd\"]");
    both_eq(
        "function tag(s) { return JSON.stringify([s[0] === undefined, s.raw[0]]); } tag`\\u{\r\n}`",
        "[true,\"\\\\u{\\n}\"]");

    // 6. Sloppy `let` as identifier in statement lists / blocks / switches / labels,
    //    plus `await:` and `yield:` contextual labels (§14.3.1, §14.13).
    both_eq("var let = 0; { let = 42; } let", "42");
    assert(eval_str("var let = 1; switch (0) { case 0: let = 2; } let") == "2");
    assert(eval_str("var let = 3; { let\nvar z = 4; } let + z") == "7");
    assert(eval_str("var using = 1, let = 2; { using\nlet = 5; } let") == "5");
    assert(eval_str("var out = 0; let: { out += 1; break let; out += 9; }"
                    "await: { out += 10; break await; out += 90; }"
                    "yield: { out += 100; break yield; out += 900; } out") == "111");
    assert(eval_str("var x = 0; with ({}) let: { x = 6; break let; x = 7; } x") == "6");
    assert(refuses_syntax("with ({}) let: function f() {}"));
    assert(refuses_syntax("if (true) let: function f() {}"));
    assert(refuses_syntax("if (true) let: let x = 1;"));
    assert(refuses_syntax("\"use strict\"; { let = 1; }"));
    assert(refuses_syntax("\"use strict\"; let: 1;"));
    assert(refuses_syntax("\"use strict\"; yield: 1;"));
    assert(refuses_syntax("function* g() { yield: 1; }"));
    assert(refuses_syntax("async function a() { await: 1; }"));
    assert(refuses_syntax("{ let\n{ a = 1; } }"));
    assert(refuses_syntax("{ let\n[0]; }"));
    assert(refuses_syntax("{ let\nfoo(); }"));
    assert(refuses_syntax("function* g() { let\nyield 1; }"));
    assert(refuses_syntax("async function a() { let\nawait 1; }"));

    // 7. GlobalDeclarationInstantiation restricted & configurable globals (§16.1.7).
    assert(refuses("let undefined;"));
    assert(refuses("const NaN = 1;"));
    assert(refuses("class Infinity {}"));
    {
        TestPage page;
        page.js.eval("var ran = 0;");
        page.js.eval("ran = 1; let undefined;");
        assert(page.js.last_eval_failed());
        assert(page.js.eval("ran").to_string() == "0");
    }
    {
        TestPage page;
        page.js.eval("Object.defineProperty(globalThis, 'fixedG', { value: 1, configurable: false });");
        page.js.eval("let fixedG = 2;");
        assert(page.js.last_eval_failed());
    }
    {
        TestPage page;
        page.js.eval("var priorVar = 1;");
        page.js.eval("let priorVar = 2;");
        assert(page.js.last_eval_failed());
    }
    assert(eval_str("{ let undefined = 2; undefined }") == "2");
    assert(!refuses("eval('let undefined;');"));
    assert(eval_str("let Array; JSON.stringify([Array === undefined, typeof this.Array, "
                    "Object.getOwnPropertyDescriptor(this, 'Array').configurable])") ==
           "[true,\"function\",true]");
}
