// Phase 818, finding 818: two properties handed back the author's spelling.
//
// `text-rendering` and `quotes` had no rule in `property_rules()`, so both fell
// to `ValueKind::Any`, which stores the text as written. `getComputedStyle`
// then answered `GeometricPrecision` for a declaration written that way (a
// computed keyword is lower case — CSSOM §6.2) and `'«' '»'` for a `quotes`
// pair written with single quotes (a computed string is serialised with `"`
// and an escape, the way `JSON.stringify` writes one). Both references of the
// computed-style differential, jsdom 31.0.0's cssstyle and Chromium 158.0.0,
// answer `geometricprecision` and `"«" "»"`; the twelve answers in
// `tests/computed/ledger.txt` that this closes were among the 193 the lane
// recorded.
//
// The matching half is that these are now grammars and not free text: a fourth
// `text-rendering` keyword does not exist, and `quotes` takes strings in pairs,
// so a lone string is not a declaration.
TEST(two_keywords_are_serialised_not_echoed) {
    TestPage page;
    JsInterpreter& js = page.js;

    // The computed value of a property declared in a style sheet, as a browser
    // would answer it. `setProperty` writes to the same store the cascade
    // resolves into, so the declaration path under test is the real one.
    // The value is written into a single-quoted JavaScript literal, and these
    // values carry quotes of their own: escape what would end it.
    auto literal = [](const std::string& text) {
        std::string out;
        for (const char c : text) {
            if (c == '\\' || c == '\'') out += '\\';
            out += c;
        }
        return out;
    };
    auto computed = [&](const char* property, const char* value) {
        js.eval(std::string("var d = document.createElement('div');"
                            "document.body.appendChild(d);"
                            "d.style.cssText = '';"
                            "d.style.setProperty('") + property + "', '" + literal(value) + "');");
        return js.eval(std::string("getComputedStyle(d).getPropertyValue('") + property + "')").to_string();
    };
    auto accepts = [&](const char* property, const char* value) {
        js.eval(std::string("d.style.cssText = '';"
                            "d.style.setProperty('") + property + "', '" + literal(value) + "');");
        return !js.eval(std::string("d.style.getPropertyValue('") + property + "')").to_string().empty();
    };

    // `text-rendering`: four keywords, each answered lower case however it was
    // written. The engine answered the author's spelling before this.
    assert(computed("text-rendering", "optimizeSpeed") == "optimizespeed");
    assert(computed("text-rendering", "GeometricPrecision") == "geometricprecision");
    assert(computed("text-rendering", "optimizeLegibility") == "optimizelegibility");
    assert(computed("text-rendering", "AUTO") == "auto");
    // The initial value when nothing declares it. (A detached element has no
    // computed style at all and answers "", which is why the probe is attached.)
    js.eval("var probe = document.createElement('div'); document.body.appendChild(probe);");
    assert(js.eval("getComputedStyle(probe).getPropertyValue('text-rendering')").to_string() == "auto");
    // It is a grammar of four: a fifth keyword is not a declaration.
    assert(!accepts("text-rendering", "speediest"));
    assert(!accepts("text-rendering", "optimize"));

    // `quotes`: the computed strings are written with `"`, an inner `"` escaped.
    assert(computed("quotes", "'\u00ab' '\u00bb'") == "\"\u00ab\" \"\u00bb\"");
    assert(computed("quotes", "\"\u00ab\" \"\u00bb\"") == "\"\u00ab\" \"\u00bb\"");
    assert(computed("quotes", "'a' \"b\" 'c' \"d\"") == "\"a\" \"b\" \"c\" \"d\"");
    assert(computed("quotes", "none") == "none");
    // A `"` that the author escaped inside a single-quoted string stays one
    // character, and a `"` that was not escaped becomes an escape: both are the
    // same computed string, which is what `JSON.stringify` writes.
    assert(computed("quotes", "'say \"hi\"' '\u00ab'") == "\"say \\\"hi\\\"\" \"\u00ab\"");
    // Pairs of strings, so an odd number is not a declaration, and `auto` is
    // the initial value rather than something a page can declare.
    assert(!accepts("quotes", "'only one'"));
    assert(!accepts("quotes", "'a' 'b' 'c'"));
    assert(!accepts("quotes", "open-quote"));
    assert(js.eval("getComputedStyle(probe).getPropertyValue('quotes')").to_string() == "auto");

    // Both properties are inherited, so `inherit` on a child is the parent's
    // computed value — canonicalised, not the keyword and not the parent's
    // spelling. (`INHERIT` and `inherit` are the same keyword: CSS is ASCII
    // case-insensitive.)
    js.eval(std::string("var p = document.createElement('div');"
                        "p.style.setProperty('text-rendering', 'GeometricPrecision');"
                        "p.style.setProperty('quotes', '") + literal("'a' 'b'") + "');"
                        "var child = document.createElement('div');"
                        "p.appendChild(child);"
                        "document.body.appendChild(p);"
                        "child.style.setProperty('text-rendering', 'INHERIT');"
                        "child.style.setProperty('quotes', 'inherit');");
    assert(js.eval("getComputedStyle(child).getPropertyValue('text-rendering')").to_string()
               == "geometricprecision");
    assert(js.eval("getComputedStyle(child).getPropertyValue('quotes')").to_string()
               == "\"a\" \"b\"");
}
