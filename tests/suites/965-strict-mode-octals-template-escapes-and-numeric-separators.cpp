// Strict-mode legacy octal numbers and string escapes, untagged template
// octal/decimal escapes, and numeric separator placement rules.
TEST(strict_mode_octals_template_escapes_and_numeric_separators) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    const auto parse_fails = [&](const char* source, bool is_module = false) {
        try {
            JsLexer lexer(source);
            JsParserContext ctx;
            ctx.is_module = is_module;
            ctx.strict = is_module;
            JsParser parser(lexer.tokenize_all(), nullptr, ctx);
            (void)parser.parse_program();
            return false;
        } catch (const JsSyntaxError&) {
            return true;
        }
    };
    const auto is_true = [&](const JsValue& v) {
        return v.type == JsType::Boolean && v.bool_val;
    };

    const auto refuses = [&](const char* source) {
        js.eval(source);
        return js.last_eval_failed();
    };
    const auto accepts = [&](const char* source) {
        js.eval(source);
        return !js.last_eval_failed();
    };

    // ---- 1. Strict-mode numeric literals & legacy octal fraction rules ----
    assert(parse_fails("\"use strict\"; 00;"));
    assert(parse_fails("\"use strict\"; 01;"));
    assert(parse_fails("\"use strict\"; 077;"));
    assert(parse_fails("\"use strict\"; 08;"));
    assert(parse_fails("\"use strict\"; 09;"));
    assert(parse_fails("\"use strict\"; 008;"));
    assert(parse_fails("\"use strict\"; 08.5;"));
    assert(parse_fails("\"use strict\"; 09e2;"));
    assert(parse_fails("\"use strict\"; 08.;"));
    assert(parse_fails("01;", /*is_module=*/true));
    assert(parse_fails("08.5;", /*is_module=*/true));

    assert(parse_fails("\"use strict\"; var o = { 01: 1 };"));
    assert(parse_fails("\"use strict\"; var o = { 08: 1 };"));
    assert(parse_fails("\"use strict\"; var o = { get 01() { return 1; } };"));
    assert(parse_fails("\"use strict\"; var { 01: x } = {};"));
    assert(parse_fails("\"use strict\"; var { a = 01 } = {};"));
    assert(parse_fails("\"use strict\"; function f(a = 01) {}"));
    assert(parse_fails("\"use strict\"; var g = (a = 01) => a;"));
    assert(parse_fails("function f() { \"use strict\"; return 01; }"));
    assert(parse_fails("function outer() { \"use strict\"; function inner() { return 08; } }"));
    assert(parse_fails("class C { 01() {} }"));
    assert(parse_fails("class C { 08() {} }"));
    assert(parse_fails("class C { [01]() {} }"));
    assert(parse_fails("class C { x = 01; }"));
    assert(parse_fails("class C extends (01) {}"));
    assert(parse_fails("class C { static { 01; } }"));

    // Direct eval inside strict mode and Function("'use strict'; ...").
    assert(refuses("\"use strict\"; eval(\"01\");"));
    assert(refuses("new Function(\"\\\"use strict\\\"; return 01;\");"));

    // LegacyOctalIntegerLiteral cannot take a fraction or exponent even sloppy.
    assert(parse_fails("01.5;"));
    assert(parse_fails("07e1;"));
    assert(parse_fails("00.5;"));
    assert(parse_fails("01e+1;"));
    assert(parse_fails("01.;"));
    assert(parse_fails("08.toString();"));

    // Sloppy-mode numeric edge cases and valid strict forms.
    assert(accepts("\"use strict\"; 0; 0.5; 0e0; var o = { 0: 1, \"01\": 2 };"));
    assert(accepts("class C { 0() {} \"01\"() {} }"));
    assert(js.eval("01 + 077 + 08 + 08.5 + 08e-1 + 08.").to_number() == 89.3);
    assert(js.eval("01.toString() + ':' + 00.toString() + ':' + String(01.e1)").to_string() == "1:0:undefined");
    assert(js.eval("({ 01: 42 })[1] + ({ 08: 8 })[8]").to_number() == 50.0);
    assert(js.eval("(0, eval)('01')").to_number() == 1.0);
    assert(js.eval("(function () { 1; 'use strict'; return 01; })()").to_number() == 1.0);
    assert(js.eval("var x965 = 01; class C965 {} x965 + 02").to_number() == 3.0);

    // ---- 2. Strict-mode string octal / \8 / \9 escape sequences ----------
    assert(parse_fails("\"use strict\"; \"\\00\";"));
    assert(parse_fails("\"use strict\"; \"\\01\";"));
    assert(parse_fails("\"use strict\"; \"\\08\";"));
    assert(parse_fails("\"use strict\"; \"\\09\";"));
    assert(parse_fails("\"use strict\"; \"\\1\";"));
    assert(parse_fails("\"use strict\"; \"\\7\";"));
    assert(parse_fails("\"use strict\"; \"\\8\";"));
    assert(parse_fails("\"use strict\"; \"\\9\";"));
    assert(parse_fails("\"\\1\";", /*is_module=*/true));
    assert(parse_fails("\"use strict\"; var o = { \"\\1\": 1 };"));
    assert(parse_fails("\"use strict\"; var o = { \"\\8\": 1 };"));
    assert(parse_fails("class C { \"\\1\"() {} }"));
    assert(parse_fails("class C { \"\\8\"() {} }"));
    assert(parse_fails("class C { [\"\\1\"]() {} }"));

    // Directive prologue: octal/\8/\9 before "use strict" must still throw.
    assert(parse_fails("\"\\1\"; \"use strict\";"));
    assert(parse_fails("\"\\08\"; \"use strict\";"));
    assert(parse_fails("\"\\8\"; \"use strict\";"));
    assert(parse_fails("\"\\1\"\n\"use strict\";"));
    assert(parse_fails("function f() { \"\\052\"; \"use strict\"; }"));
    assert(parse_fails("function f() { \"ok\"; \"\\8\"; \"use strict\"; }"));
    assert(refuses("new Function(\"\\\"\\\\1\\\"; \\\"use strict\\\";\");"));

    // Non-directive expression before "use strict" stays sloppy, and \0 + non-digit is valid.
    assert(accepts("\"\\1\" + \"\"; \"use strict\";"));
    assert(accepts("\"\\0\"; \"use strict\"; \"\\0a\"; \"\\0\\n\"; \"\\0\\x41\"; \"\\0\\0\";"));
    assert(accepts("class C965s { \"\\0\"() { return \"\\0a\"; } }"));
    assert(is_true(js.eval("\"\\08\".length === 2 && \"\\08\".charCodeAt(0) === 0 && \"\\08\"[1] === \"8\"")));
    assert(is_true(js.eval("\"\\008\".length === 2 && \"\\008\".charCodeAt(0) === 0 && \"\\008\"[1] === \"8\"")));
    assert(is_true(js.eval("\"\\377\".charCodeAt(0) === 255 && \"\\400\" === \" 0\"")));
    assert(is_true(js.eval("\"\\8\\9\" === \"89\"")));

    // ---- 3. Untagged vs tagged template escape sequences -----------------
    assert(parse_fails("`\\00`;"));
    assert(parse_fails("`\\01`;"));
    assert(parse_fails("`\\07`;"));
    assert(parse_fails("`\\08`;"));
    assert(parse_fails("`\\09`;"));
    assert(parse_fails("`\\1`;"));
    assert(parse_fails("`\\7`;"));
    assert(parse_fails("`\\8`;"));
    assert(parse_fails("`\\9`;"));
    assert(parse_fails("`head${1}\\1mid${2}tail`;"));
    assert(parse_fails("`head${1}mid${2}\\08tail`;"));
    assert(parse_fails("tag`head ${`\\1`} tail`;"));
    assert(refuses("eval(\"`\\\\00`\");"));

    assert(accepts("`\\0`; `\\0a`; `\\0\\n`; `\\0${1}\\0b`; `\\\\1`; `\\\\08`;"));
    assert(accepts("\"use strict\"; `\\0`; `\\0a`;"));
    assert(accepts("function tag965(s) { return s[0] === '\\0a' && s.raw[0] === '\\\\0a'; } tag965`\\0a`;"));
    assert(accepts("function tag965b(s) { return s.raw[0]; } tag965b`\\1`; tag965b`\\08`;"));
    assert(is_true(js.eval("tag965`\\0a`")));
    assert(js.eval("tag965b`\\1`").to_string() == "\\1");
    assert(js.eval("tag965b`\\08`").to_string() == "\\08");

    // ---- 4. Numeric separators -------------------------------------------
    assert(js.eval("1_000 + 1_2.3_4 + 1.2e+1_0 + 1.5e-1_0 + .0_5 + 0.1_2 + 1_000.").to_number() > 1e10);
    assert(js.eval("0xDEAD_BEEF").to_number() == 3735928559.0);
    assert(js.eval("0b1010_0101").to_number() == 165.0);
    assert(js.eval("0o7_5_5").to_number() == 493.0);
    assert(js.eval("08.1_2 + 08e1_0").to_number() > 8e10);
    assert(is_true(js.eval("0e+1_0 === 0 && 0e-1_0 === 0")));

    assert(parse_fails("1__2;"));
    assert(parse_fails("1_;"));
    assert(parse_fails("1._2;"));
    assert(parse_fails("1_.2;"));
    assert(parse_fails("1.2_;"));
    assert(parse_fails("1e_2;"));
    assert(parse_fails("1e+_2;"));
    assert(parse_fails("1e-_2;"));
    assert(parse_fails("1e2_;"));
    assert(parse_fails("1_e2;"));
    assert(parse_fails("0_0;"));
    assert(parse_fails("0_1;"));
    assert(parse_fails("00_1;"));
    assert(parse_fails("01_2;"));
    assert(parse_fails("01_8;"));
    assert(parse_fails("08_1;"));
    assert(parse_fails("09_1;"));
    assert(parse_fails("08._1;"));
    assert(parse_fails("0x_1;"));
    assert(parse_fails("0x1_;"));
    assert(parse_fails("0x1__2;"));
    assert(parse_fails("0b_1;"));
    assert(parse_fails("0b1_;"));
    assert(parse_fails("0b1__0;"));
    assert(parse_fails("0o_1;"));
    assert(parse_fails("0o1_;"));
    assert(parse_fails("0o1__7;"));
}
