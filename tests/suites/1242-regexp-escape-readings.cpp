// Phase 1242, finding 1242: what `RegExp.escape` answers, character class by
// character class. test262 grades it by nineteen tests at 2e58f87d8350
// (`built-ins/RegExp/escape`, 19 of 20 — `cross-realm.js` needs `$262`) and
// the default lane does not run that directory, so the only reading in
// `tests/test_suite.cpp` was three: the initial character, the fourteen
// syntax characters, and a round trip. The rules that were unheld are the
// ones a reader is most likely to get wrong: the initial-character `\xNN`
// applies to one character and not to the string, the sixteen other
// punctuators go to hex while the syntax characters go to a backslash, and
// the five control characters keep their short forms rather than hex.
TEST(regexp_escape_readings) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    auto text = [&js](const char* source) { return js.eval(source).to_string(); };

    // The empty string, and the initial character: only a decimal digit or an
    // ASCII letter at the start of the string becomes `\xNN`, in lower-case
    // hex, and only that one character — after it, letters and digits are
    // quoted by nothing.
    assert(text("RegExp.escape('')").empty());
    assert(text(R"JS([RegExp.escape('1111'), RegExp.escape('aaa'), RegExp.escape('.1'),
                     RegExp.escape('.a1b2c3D4E5F6')].join('|'))JS") ==
           "\\x31111|\\x61aa|\\.1|\\.a1b2c3D4E5F6");

    // Every letter and digit is quoted by nothing once the string has begun,
    // and each of the 62 of them is `\xNN` when it is the first character.
    assert(text(R"JS(
        var letters = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';
        var not_escaped = true, wrong_initial = '';
        for (var i = 0; i < letters.length; i++) {
            if (RegExp.escape('.' + letters[i]) !== '\\' + '.' + letters[i]) not_escaped = false;
            var got = RegExp.escape(letters[i] + letters[i]);
            var want = '\\x' + ('0' + letters.charCodeAt(i).toString(16)).slice(-2) + letters[i];
            if (got !== want) wrong_initial += letters[i] + ':' + got + ':';
        }
        not_escaped + '|' + (wrong_initial === '' ? 'all' : wrong_initial);
    )JS") == "true|all");

    // The fourteen syntax characters and U+002F go to a backslash and
    // themselves; the sixteen other punctuators go to `\xNN`, in lower-case
    // hex, which is what makes `RegExp.escape('-')` `\x2d` and not `\-`.
    assert(text(R"JS(
        var syntax = '^$\\.*+?()[]{}|/';
        var bad = '';
        for (var i = 0; i < syntax.length; i++) {
            if (RegExp.escape(syntax[i]) !== '\\' + syntax[i]) bad += syntax[i];
        }
        bad === '' ? 'all-' + syntax.length : bad;
    )JS") == "all-15");
    assert(text(R"JS(RegExp.escape(',-=<>#&!%:;@~\'`"'))JS") ==
           "\\x2c\\x2d\\x3d\\x3c\\x3e\\x23\\x26\\x21\\x25\\x3a\\x3b\\x40\\x7e\\x27\\x60\\x22");

    // WhiteSpace: up to U+00FF is two hex digits, above it is four, and the
    // two below are the ones a round trip through `\x` cannot confuse.
    assert(text(R"JS([RegExp.escape('\uFEFF'), RegExp.escape(' '), RegExp.escape('\u00A0'),
                     RegExp.escape('\u202F')].join('|'))JS") ==
           "\\ufeff|\\x20|\\xa0|\\u202f");

    // The five control characters keep their short forms: test262's
    // `escaped-control-characters.js` expects `\t\n\v\f\r`, so a reading of
    // EncodeForRegExpEscape that sent all of WhiteSpace to `\xNN` would be a
    // change of behaviour and not a mending.
    assert(text(R"JS(RegExp.escape('\t\n\v\f\r'))JS") == "\\t\\n\\v\\f\\r");

    // A lone surrogate is four hex digits per code unit, and a pair that is a
    // code point above the basic plane is left as it stands, as are letters
    // that are not ASCII: the space inside a Greek word is still escaped.
    assert(text(R"JS(
        var want = '\\ud800|\\udfff|\uD83D\uDE00|你好|Γειά\\x20σου';
        var got = [RegExp.escape('\uD800'), RegExp.escape('\uDFFF'),
                   RegExp.escape('\uD83D\uDE00'), RegExp.escape('你好'),
                   RegExp.escape('Γειά σου')].join('|');
        got === want ? 'ok' : got;
    )JS") == "ok");

    // What the escaping is for: the escaped string, anchored, matches itself
    // and nothing else — a `.` it escaped does not match `x`, and a string of
    // digits does not become a back reference.
    assert(text(R"JS(
        var samples = ['a.b*c?', '(x)[y]{z}', 'back\\slash', 'tab\there',
                       'dollar$caret^', 'pipe|slash/', '123', 'a-b'];
        var ok = true;
        for (var i = 0; i < samples.length; i++) {
            if (!new RegExp('^' + RegExp.escape(samples[i]) + '$', 'u').test(samples[i])) ok = false;
        }
        if (new RegExp('^' + RegExp.escape('a.b') + '$').test('axb')) ok = false;
        ok;
    )JS") == "true");

    // A non-string is a TypeError, including a Symbol, and the function is not
    // a constructor.
    assert(text(R"JS(
        var names = [];
        [42, null, undefined, true, {}, Symbol('s')].forEach(function (value) {
            try { RegExp.escape(value); names.push('no'); }
            catch (error) { names.push(error.name); }
        });
        var constructed;
        try { new RegExp.escape('a'); constructed = 'no'; }
        catch (error) { constructed = error.name; }
        names.join(',') + '|' + constructed + '|' +
            RegExp.escape.length + RegExp.escape.name;
    )JS") == "TypeError,TypeError,TypeError,TypeError,TypeError,TypeError|TypeError|1escape");
}
