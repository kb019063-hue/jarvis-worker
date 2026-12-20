// Phase 1248, finding 1248: `orphans` and `widows` are `<integer>` counts with
// a floor of one and `tab-size` is a `<number> | <length>` that is not
// negative, and this engine had no grammar for any of the three — any text was
// a declaration, so `orphans: red`, `orphans: 0`, `tab-size: -1` and
// `tab-size: normal` all read back, and `orphans: calc(2 + 1)` was never
// folded. A calculation is the exception to the floor: it is kept whatever it
// makes and the computed value floors it (`orphans: calc(-1)` computes `1`).
// The same pass found that a `<integer>` is a token: `2.0` and `1e3` are
// numbers and no integers, which `z-index`, `order` and `column-count` were
// reading as 2 and 1000. The strings below are Chromium 158's answers
// (`/tmp/ow`, the pages `ow`, `ow2`, `ow3`, `ow4` and `ow5`), read whole.
TEST(orphans_and_widows_are_integers_with_a_floor) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    // The declared text and the computed value, as `"<declared>" / "<computed>"`.
    const std::string decl =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.setAttribute('style', prop + ': ' + v);"
        " return JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).getPropertyValue(prop)); }";

    {
        // A count below one, a fraction, a number with a fraction in its text,
        // a length, a colour, a keyword and two components are no declaration
        // at all; the property keeps its initial value of two.
        assert(ask(decl + "return [at('orphans', '0'), at('orphans', '-1'), at('orphans', '1.5'),"
                          " at('orphans', '2.0'), at('orphans', 'red'), at('orphans', '2px'),"
                          " at('orphans', 'auto'), at('orphans', '2 3'), at('widows', '2px'),"
                          " at('widows', '0')].join('|');") ==
               "\"\" / \"2\"|\"\" / \"2\"|\"\" / \"2\"|\"\" / \"2\"|\"\" / \"2\"|\"\" / \"2\"|"
               "\"\" / \"2\"|\"\" / \"2\"|\"\" / \"2\"|\"\" / \"2\"");
    }
    {
        // What the grammar does take: one and up, a signed integer written back
        // without its sign, and `inherit`, which is still the keyword in the
        // declaration and computes the parent's value — here the initial `2`.
        assert(ask(decl + "return [at('orphans', '1'), at('orphans', '3'), at('orphans', '+3'),"
                          " at('widows', '4'), at('orphans', 'inherit')].join('|');") ==
               "\"1\" / \"1\"|\"3\" / \"3\"|\"3\" / \"3\"|\"4\" / \"4\"|\"inherit\" / \"2\"");
    }
    {
        // A calculation is kept whatever it makes, folded the way a math
        // function in an integer slot folds (Phase 1237), and the computed
        // value is the integer it makes, rounded half up.
        assert(ask(decl + "return [at('orphans', 'calc(2 + 1)'), at('orphans', 'calc(1.5)'),"
                          " at('orphans', 'calc(2.5)'), at('orphans', 'calc(3 - 0.5)'),"
                          " at('widows', 'calc(4 - 1)'), at('widows', 'calc(1.5)')].join('|');") ==
               "\"calc(3)\" / \"3\"|\"calc(1.5)\" / \"2\"|\"calc(2.5)\" / \"3\"|"
               "\"calc(2.5)\" / \"3\"|\"calc(3)\" / \"3\"|\"calc(1.5)\" / \"2\"");
    }
    {
        // The floor of one is a computed-value rule: a calculation that makes
        // zero, a negative number or a half is kept as written and computes
        // one, and `!important` survives the fold.
        assert(ask(decl + "return [at('orphans', 'calc(0)'), at('orphans', 'calc(-1)'),"
                          " at('orphans', 'calc(0.5)'), at('widows', 'calc(0)'),"
                          " at('orphans', 'calc(2 + 1) !important')].join('|');") ==
               "\"calc(0)\" / \"1\"|\"calc(-1)\" / \"1\"|\"calc(0.5)\" / \"1\"|"
               "\"calc(0)\" / \"1\"|\"calc(3)\" / \"3\"");
    }
    {
        // A `tab-size` is a bare number, which keeps its text (`0` is `0`, not
        // the `0px` a length property writes), or a length; neither is
        // negative, a keyword is no value, and two components are no value.
        assert(ask(decl + "return [at('tab-size', '4'), at('tab-size', '2.5'), at('tab-size', '0'),"
                          " at('tab-size', '10px'), at('tab-size', '2em'), at('tab-size', '-1'),"
                          " at('tab-size', '-1px'), at('tab-size', 'normal'),"
                          " at('tab-size', '1px 2px')].join('|');") ==
               "\"4\" / \"4\"|\"2.5\" / \"2.5\"|\"0\" / \"0\"|\"10px\" / \"10px\"|\"2em\" / \"32px\"|"
               "\"\" / \"8\"|\"\" / \"8\"|\"\" / \"8\"|\"\" / \"8\"");
    }
    {
        // A calculation of either kind computes to what it makes, floored at
        // zero: a number stays a number, a length stays a length, and a sum of
        // the two is no tab size at all.
        assert(ask(decl + "return [at('tab-size', 'calc(2 + 2)'), at('tab-size', 'calc(2.5)'),"
                          " at('tab-size', 'calc(0)'), at('tab-size', 'calc(-1)'),"
                          " at('tab-size', 'calc(10px)'), at('tab-size', 'calc(0px)'),"
                          " at('tab-size', 'calc(-1px)'), at('tab-size', 'calc(2 + 2px)')].join('|');") ==
               "\"calc(4)\" / \"4\"|\"calc(2.5)\" / \"2.5\"|\"calc(0)\" / \"0\"|\"calc(-1)\" / \"0\"|"
               "\"calc(10px)\" / \"10px\"|\"calc(0px)\" / \"0px\"|\"calc(-1px)\" / \"0px\"|"
               "\"\" / \"8\"");
    }
    {
        // An `<integer>` is a token of digits: `2.0`, `2.00` and `1e3` are
        // numbers and no integers, and `03` is an integer that reads `3` —
        // the rule the three integer properties of Phase 1237 share.
        assert(ask(decl + "return [at('z-index', '2.0'), at('z-index', '2.00'), at('z-index', '1e3'),"
                          " at('order', '3.0'), at('order', '1e3'), at('column-count', '2.0'),"
                          " at('z-index', '03')].join('|');") ==
               "\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"0\"|\"\" / \"0\"|"
               "\"\" / \"auto\"|\"3\" / \"3\"");
    }
    {
        // The same grammar through a stylesheet's rule, which is the door that
        // never went through `canonicalize_css_value` at all.
        assert(ask("var sheet = document.createElement('style');"
                   " sheet.textContent = '#r { orphans: 0; widows: calc(2 + 2); tab-size: -1 }';"
                   " document.head.appendChild(sheet);"
                   " var d = document.createElement('div'); d.id = 'r';"
                   " document.body.appendChild(d);"
                   " var rule = sheet.sheet.cssRules[0];"
                   " return [JSON.stringify(rule.style.getPropertyValue('orphans')),"
                   " JSON.stringify(rule.style.getPropertyValue('widows')),"
                   " JSON.stringify(rule.style.getPropertyValue('tab-size')),"
                   " JSON.stringify(getComputedStyle(d).orphans),"
                   " JSON.stringify(getComputedStyle(d).widows),"
                   " JSON.stringify(getComputedStyle(d).tabSize)].join('|');") ==
               "\"\"|\"calc(4)\"|\"\"|\"2\"|\"4\"|\"8\"");
    }
}
