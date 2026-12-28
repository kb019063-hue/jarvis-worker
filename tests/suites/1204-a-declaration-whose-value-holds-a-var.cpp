// Phase 1204, finding 1204: `main` refused a declaration whose value holds a
// `var()` function anywhere but the whole value. CSS Variables 1 §3.1 puts the
// grammar after substitution -- a declaration is valid when it is parsed, and
// only the substitution's own result can be invalid -- so Chromium 158 keeps
// `color: url("x") var(--x)`, `display: var(--x) nonsense` and
// `width: calc(10px + var(--x))`, and answers `CSS.supports` true for each.
// The engine's two doors (a sheet's declaration list and the style object's
// `setProperty`) refuse them where the value is not a bare `var()`.
//
// What is *not* a `var()` is here too: a quoted string holding the text is a
// string (`content: "var(--x)"` is kept and reads back as the string), and a
// `var(` whose `)` an escape takes away is not a function the value completes
// -- `color: var(--x\) extra` is refused by Chromium 158, and so is the
// condition `(color: var(--x\) extra)`, whose `)` that escape took away.
//
// Measured on Junco's escaped-token page (`near`, 3,457 answers, Chromium
// 158): 112 readings mended, 0 lost. The property that is neither a longhand
// nor in the keyword table (`counter-set`) is still refused -- a declaration
// for a property the style object does not know is a cause of its own and is
// not mended here.
TEST(a_declaration_whose_value_holds_a_var_is_valid_when_it_is_parsed) {
    using namespace litebird;

    TestPage page;
    page.load("<!doctype html><html><body><div id=a></div></body></html>");
    JsInterpreter& js = page.js;

    // A single-quoted JavaScript string literal, backslash and quote escaped.
    const auto single = [](const std::string& text) {
        std::string out;
        for (const char c : text) {
            if (c == '\\' || c == '\'') out += '\\';
            out += c;
        }
        return out;
    };
    // A double-quoted one: only the backslash has to be kept, so a `\)` in the
    // value is still one backslash when the page reads it.
    const auto double_quoted = [](const std::string& text) {
        std::string out;
        for (const char c : text) {
            if (c == '\\' || c == '"') out += '\\';
            out += c;
        }
        return out;
    };

    const auto rule_keeps = [&](const std::string& property, const std::string& value) {
        return js.eval("(function () { var s = document.createElement('style'); s.textContent = '#a{" +
                       single(property) + ":" + single(value) + "}'; document.head.appendChild(s);"
                       "var k = s.sheet.cssRules.length > 0 && s.sheet.cssRules[0].style.length > 0;"
                       "document.head.removeChild(s); return k; })()")
                   .to_string() == "true";
    };
    const auto rule_value = [&](const std::string& property, const std::string& value) {
        return js.eval("(function () { var s = document.createElement('style'); s.textContent = '#a{" +
                       single(property) + ":" + single(value) + "}'; document.head.appendChild(s);"
                       "var v = s.sheet.cssRules.length > 0 ? s.sheet.cssRules[0].style.getPropertyValue('" +
                       single(property) + "') : '<no rule>'; document.head.removeChild(s); return v; })()")
            .to_string();
    };
    const auto set_keeps = [&](const std::string& property, const std::string& value) {
        return js.eval("(function () { var e = document.getElementById('a'); e.removeAttribute('style');"
                       "e.style.setProperty('" + single(property) + "', '" + single(value) + "');"
                       "return e.style.length > 0; })()")
                   .to_string() == "true";
    };
    const auto set_value = [&](const std::string& property, const std::string& value) {
        return js.eval("(function () { var e = document.getElementById('a'); e.removeAttribute('style');"
                       "e.style.setProperty('" + single(property) + "', '" + single(value) + "');"
                       "return e.style.getPropertyValue('" + single(property) + "'); })()")
            .to_string();
    };
    const auto supports_two = [&](const std::string& property, const std::string& value) {
        return js.eval("CSS.supports('" + single(property) + "', '" + single(value) + "')").to_string() == "true";
    };
    const auto supports_one = [&](const std::string& condition) {
        return js.eval("CSS.supports(\"" + double_quoted(condition) + "\")").to_string() == "true";
    };

    // 1. A value that holds a `var()` is kept, and its declared value is the
    //    text as written -- a rule's declaration list and the style object's
    //    `setProperty` alike.
    assert(rule_keeps("color", "url(\"x\") var(--x)"));
    assert(rule_value("color", "url(\"x\") var(--x)") == "url(\"x\") var(--x)");
    assert(set_keeps("color", "url(\"x\") var(--x)"));
    assert(set_value("color", "url(\"x\") var(--x)") == "url(\"x\") var(--x)");

    assert(rule_keeps("display", "var(--x) nonsense"));
    assert(rule_value("display", "var(--x) nonsense") == "var(--x) nonsense");
    assert(set_keeps("display", "var(--x) nonsense"));
    assert(set_value("display", "var(--x) nonsense") == "var(--x) nonsense");

    assert(rule_keeps("width", "calc(10px + var(--x))"));
    assert(rule_value("width", "calc(10px + var(--x))") == "calc(10px + var(--x))");
    assert(set_keeps("width", "calc(10px + var(--x))"));
    assert(set_value("width", "calc(10px + var(--x))") == "calc(10px + var(--x))");

    // The priority is the declaration's, not the value's: a rule reads the
    // value back without it. `setProperty('color', 'var(--x) !important')`
    // takes the priority out of the value too in Chromium 158 and answers
    // `important` for it, where this engine keeps the text whole -- the
    // setter's priority parsing is a cause of its own (task 1204 says so) and
    // is not what this suite holds.
    assert(rule_keeps("color", "var(--x) !IMPORTANT"));
    assert(rule_value("color", "var(--x) !IMPORTANT") == "var(--x)");

    // 2. A string is not a function: the text inside its quotes is content.
    assert(rule_keeps("content", "\"var(--x)\""));
    assert(rule_value("content", "\"var(--x)\"") == "\"var(--x)\"");
    assert(set_keeps("content", "\"var(--x)\""));
    assert(set_value("content", "\"var(--x)\"") == "\"var(--x)\"");

    // 3. A `var(` whose `)` an escape takes away completes nothing, so the
    //    declaration is refused -- and so is the condition, whose `)` that
    //    escape took away from the condition itself.
    assert(!rule_keeps("color", "var(--x\\) extra"));
    assert(!set_keeps("color", "var(--x\\) extra"));
    assert(!supports_one("(color: var(--x\\) extra)"));

    // 3a. What the value's tokens are decides it, the way the tokenizer
    //     reads them: `--x(--c)` is a function of the page's own making and
    //     Chromium 158 keeps the declaration; `-var(--c)` is one ident and is
    //     refused; a `url()` is one token whose text is opaque, so
    //     `url(var(--c))` holds no `var()` even though the letters are there;
    //     and a comment's text is no token of the value's own.
    // A function whose name is a dashed ident is a substitution of the page's
    // own making (CSS Functions & Mixins): Chromium 158 keeps
    // `color: --x(--c)` and computes it as the colour it had, `rgb(0, 0, 0)`.
    // This engine has no such substitution yet, so it refuses the declaration
    // as `main` does -- the same answer a page reads from the computed value,
    // and the reason the parse-time acceptance is not taken further.
    assert(!rule_keeps("color", "--x(--c)"));
    assert(js.eval("(function () { var e = document.getElementById('a'); e.setAttribute('style', 'color: --x(--c)');"
                   "var c = getComputedStyle(e).color; e.removeAttribute('style'); return c; })()")
               .to_string() == "rgb(0, 0, 0)");
    assert(!rule_keeps("color", "-var(--c)"));
    assert(!set_keeps("color", "-var(--c)"));
    assert(!rule_keeps("color", "url(var(--c))"));
    assert(!set_keeps("color", "url(var(--c))"));
    assert(!rule_keeps("color", "url(http://example.com/var(--c))"));
    assert(!rule_keeps("color", "12px /* var(--c) */"));
    assert(!set_keeps("display", "bogus /* var(--d) */"));

    // 3a'. A `url()` is one token, quoted or not: a quoted one holds its `)`
    //      inside its string (`url("a)var(--c)")` has no function of the
    //      value's own), and an unquoted one that holds a `(` is a bad-url
    //      token, which a `<declaration-value>` excludes.
    assert(!rule_keeps("color", "url(\"a)var(--c)\")"));
    assert(!set_keeps("color", "url(\"a)var(--c)\")"));
    assert(!rule_keeps("color", "url(var(--u)) var(--c)"));
    assert(!set_keeps("color", "url(var(--u)) var(--c)"));

    // 3b'. A top-level `!` is a priority only when the rest spells one: a
    //      `!` that spells anything else is no part of a value.
    assert(!rule_keeps("color", "var(--c) !bogus"));
    assert(!rule_keeps("color", "var(--c) !"));
    assert(!set_keeps("color", "var(--c) !bogus"));
    assert(!set_keeps("color", "var(--c) !"));
    assert(!supports_two("color", "var(--c) !bogus"));
    assert(!supports_one("(color: var(--c) !)"));

    // 3b. The value is still a `<declaration-value>`: no `;` at the top level,
    //     no bracket closing before it opens.
    // A rule's `;` ends the declaration, so the rule keeps `var(--c)` and
    // reads it back; a `;` inside one value is the setter's and the query's
    // to refuse.
    assert(rule_keeps("color", "var(--c); extra"));
    assert(rule_value("color", "var(--c); extra") == "var(--c)");
    assert(!set_keeps("color", "var(--c); extra"));
    assert(!supports_two("color", "var(--c); extra"));
    assert(!rule_keeps("color", "var(--c) ]"));
    assert(!set_keeps("color", "var(--c) ]"));

    // 3c. A comment holds no bracket of a condition's own, and both references
    //     answer these true.
    assert(supports_one("(color: red) /* ( */"));
    assert(supports_one("(color: red) /* ) */"));
    assert(supports_one("(color: red) /* \" */"));
    assert(supports_one("(color: red) and /* [ */ (display: block)"));

    // 4. The feature query agrees with both doors.
    assert(supports_two("color", "url(\"x\") var(--x)"));
    assert(supports_two("display", "var(--x) nonsense"));
    assert(supports_two("width", "calc(10px + var(--x))"));
    assert(supports_one("(display: var(--x) nonsense)"));
    assert(supports_one("(color: url(\"x\") var(--x))"));
    assert(!supports_two("color", "var(--x\\) extra"));

    // 5. The tokenizer's own exclusions, found on the same page after the
    //    watch's third return (Virel, 06:54 UTC, head `b3418804`), where nine
    //    lines this pull request had mended were lost again.
    //
    // 5a. An unquoted `url()`'s text is the token's own: a comment inside it
    //     is that text and not a separator, so `url(a/*q*/b)` is one url token
    //     and Chromium 158 reads the value back with the comment in it. Both
    //     readers turned the comment into a space, which made a bad-url token
    //     of it and dropped the declaration.
    assert(rule_keeps("display", "var(--x, url(a/*q*/b))"));
    assert(rule_value("display", "var(--x, url(a/*q*/b))") == "var(--x, url(a/*q*/b))");
    assert(set_keeps("display", "var(--x, url(a/*q*/b))"));
    assert(set_value("display", "var(--x, url(a/*q*/b))") == "var(--x, url(a/*q*/b))");
    assert(supports_two("display", "var(--x, url(a/*q*/b))"));
    assert(supports_one("(display: var(--x, url(a/*q*/b)))"));
    // A custom property keeps the comment where the url holds it, as written.
    assert(rule_value("--x", "url(/*x*/a)") == "url(/*x*/a)");
    assert(rule_value("--x", "var(--x, url(a/*q*/b))") == "var(--x, url(a/*q*/b))");

    // 5b. Whitespace in an unquoted url is allowed before its `)` and nowhere
    //     else: `url(a b)` is a bad-url token, so a value that holds one beside
    //     a `var()` is refused, where `url( a )` is kept.
    assert(!rule_keeps("color", "url(a b) var(--c)"));
    assert(rule_keeps("color", "url( a ) var(--c)"));

    // 5c. A `<declaration-value>` holds no bad string and no `{` block at its
    //     own level -- a raw newline ends a string (§4.3.4) -- while a `[` or
    //     `(` block and a `{` under a function's parens are fine.
    assert(!rule_keeps("color", "var(--c) {}"));
    assert(!supports_two("color", "{ a: 1 }"));
    assert(rule_keeps("color", "var(--c) []"));
    assert(rule_keeps("color", "var(--c) ()"));
    assert(rule_keeps("display", "var(--x, { ! })"));
    // The newline is built in the page, so the CSS text holds one and the
    // JavaScript source does not (a raw one in a literal is a syntax error).
    assert(js.eval("(function () { var s = document.createElement('style');"
                   "s.textContent = '#a{color:var(--c) \"x' + String.fromCharCode(10) + 'y\"}';"
                   "document.head.appendChild(s);"
                   "var k = s.sheet.cssRules.length > 0 && s.sheet.cssRules[0].style.length > 0;"
                   "document.head.removeChild(s); return 'kept:' + k; })()")
               .to_string() == "kept:false");
}
