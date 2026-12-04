// `StringToNumber` trims every `WhiteSpace` code point before it reads a
// numeral, and three of them it used to leave in place.
//
// ECMA-262 §12.2 defines two sets that `StringNumericLiteral` allows around a
// numeral:
//
//   WhiteSpace :: <TAB> <VT> <FF> <SP> <NBSP> <ZWNBSP> <USP>
//   <USP>      :: any other Unicode "Space_Separator" code point
//
// "Space_Separator" is Unicode's `Zs` category: U+0020, U+00A0, **U+1680**,
// U+2000–U+200A, U+202F, **U+205F** and U+3000. §7.1.4.1 StringToNumber then
// trims the whole run and reads what is left, so
//
//     Number("\u1680")        // 0   — a string of nothing but WhiteSpace
//     Number("12\u205F")      // 12
//     Number("\u3000-1\u3000") // -1
//
// and a lone WhiteSpace that the trim misses makes the *whole* string NaN.
//
// This engine writes that table four times. `JsLexer.cpp`'s
// `is_unicode_whitespace` and `BuiltinsString.cpp`'s `is_space_unit` (UTF-16,
// for `trim`) were right; `BuiltinsNumber.cpp`'s literal reader was right and
// says why; `JsOps.cpp`'s `is_js_space` decodes UTF-8 by byte prefix and had
// every code point that shares a prefix with U+2000's block, and neither
// OGHAM SPACE MARK (E1 9A 80) nor MEDIUM MATHEMATICAL SPACE (E2 81 9F).
// `js_string_to_number` is the single path for `Number(x)`, `+x`, the
// relational operators, `==` and every array/sort coercion, so the two
// characters were not one builtin's bug:
//
//     Number("\u1680")   // Node 0,    engine NaN
//     "\u205F" < 1       // Node true, engine false
//
// Every expected value below was run in Node v22.22.3 first. The cases that
// must NOT move are beside them: `Number("")` is 0, an ASCII tab or newline
// still trims, `+`/`-` still parse, `0x`/`0o`/`0b` still work, and
// `Number("+")` is still NaN.
TEST(stringtonumber_trims_every_whitespace_code_point) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the two that were missing, alone and around a numeral -----------
    {
        const std::string out = run(R"JS(
            (function () {
                var ogham = '\u1680', math = '\u205F';
                return [Number(ogham), +ogham, Number(math), +math,
                        Number('12' + ogham), Number(ogham + '12'),
                        Number(math + '1e3' + math), Number(ogham + '-' + math + '1' + ogham)].join('|');
            })()
        )JS");
        assert(out == "0|0|0|0|12|12|1000|NaN");  // whitespace between a sign and its digits is NaN, as Node says
    }

    // ---- the whole WhiteSpace table, every code point --------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var points = [0x09, 0x0B, 0x0C, 0x20, 0xA0, 0x1680,
                              0x2000, 0x2001, 0x2002, 0x2003, 0x2004, 0x2005, 0x2006, 0x2007, 0x2008, 0x2009, 0x200A,
                              0x202F, 0x205F, 0x3000, 0xFEFF];
                var bad = [];
                for (var i = 0; i < points.length; i++) {
                    var s = String.fromCharCode(points[i]);
                    if (Number(s) !== 0 || Number('7' + s) !== 7 || Number(s + '7') !== 7) bad.push(points[i].toString(16));
                }
                // The line terminators are WhiteSpace too, through the same trim.
                if (Number('\u000A') !== 0 || Number('\u000D') !== 0 || Number('\u2028') !== 0 || Number('\u2029') !== 0) bad.push('lt');
                return bad.length ? bad.join(',') : 'all';
            })()
        )JS");
        assert(out == "all");
    }

    // ---- what must not move: empty, sign, radix prefixes -----------------
    {
        const std::string out = run(R"JS(
            (function () {
                return [Number(''), Number('   '), Number('+'), Number('-'),
                        Number('+5'), Number('-5'), Number('0x1f'), Number('0o17'), Number('0b101'),
                        Number('1e3'), Number('.5'), Number('Infinity'), Number('-Infinity')].join('|');
            })()
        )JS");
        assert(out == "0|0|NaN|NaN|5|-5|31|15|5|1000|0.5|Infinity|-Infinity");
    }

    // ---- the operators go through the same conversion --------------------
    {
        const std::string out = run(R"JS(
            (function () {
                var ogham = '\u1680', math = '\u205F';
                return [ogham < 1, math < 1, ('3' + ogham) > 2,
                        Number('5' + math) == 5, ['9' + ogham].sort()[0]].join('|');
            })()
        )JS");
        assert(out == "true|true|true|true|9\u1680");
    }

    // ---- a string that is only the two code points is 0, not NaN ---------
    {
        const std::string out = run("[Number('\\u1680\\u205F'), Number('\\u205F\\u1680')].join('|')");
        assert(out == "0|0");
    }
}
