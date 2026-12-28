// Phase 1284, finding 1284: CSSOM writes a number to six significant digits,
// and this engine wrote the shortest text that round trips — so a calculated
// number printed its whole fraction (`calc(1/3)` was `calc(0.3333333333333333)`
// where Chromium 158 writes `calc(0.333333)`) and so did every plain number and
// length in a declaration (`opacity: 0.123456789` read back as itself where the
// browser reads `0.123457`). An `<integer>` is the exception: it keeps its own
// digits (`z-index: 1234567` reads `1234567`, and its computed value too).
// Every string below is Chromium 158.0.0's answer (`/tmp/nf`, the pages
// `page.html` with the scripts `nf`, `nf2`, `nf3` and `nf4`), read whole before
// any code was written.
TEST(a_calculated_number_prints_six_significant_digits) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    // The declared text and the computed value, as `"<declared>" / "<computed>"`.
    const std::string decl =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.style[prop] = v;"
        " return JSON.stringify(e.style[prop]) + ' / ' +"
        " JSON.stringify(getComputedStyle(e)[prop]); }";

    {
        // A `<number>` is written to six significant digits, and an exponent
        // once the value needs one: `0.123456789` reads `0.123457`, `0.00001`
        // reads `1e-05`, `0.0001` stays `0.0001`, and `1234567` reads
        // `1.23457e+06`.
        assert(ask(decl + "return [at('tabSize', '0.123456789'), at('tabSize', '0.00001'),"
                          " at('tabSize', '0.0001'), at('tabSize', '1234567'),"
                          " at('tabSize', '1.23456789'), at('zoom', '0.1234567'),"
                          " at('opacity', '0.123456789'), at('flexGrow', '0.123456789')].join('|');") ==
               "\"0.123457\" / \"0.123457\"|\"1e-05\" / \"1e-05\"|\"0.0001\" / \"0.0001\"|"
               "\"1.23457e+06\" / \"1.23457e+06\"|\"1.23457\" / \"1.23457\"|"
               "\"0.123457\" / \"0.123457\"|\"0.123457\" / \"0.123457\"|"
               "\"0.123457\" / \"0.123457\"");
    }
    {
        // The same for a length and a percentage in a declaration: the number
        // inside them is written the same way, and a zero never keeps a sign.
        assert(ask("var e = document.createElement('div'); document.body.appendChild(e);"
                   " function w(prop, v) { e.style[prop] = ''; e.style[prop] = v;"
                   " return JSON.stringify(e.style[prop]); }"
                   " return [w('width', '0.1234567px'), w('width', '33.3333333px'),"
                   " w('width', '0.1234567%'), w('width', '0.3333333333333333px'),"
                   " w('marginTop', '0.00001px'), w('marginTop', '-0.1234567px'),"
                   " w('marginTop', '123456.5px'), w('marginTop', '999999.5px'),"
                   " w('marginTop', '-0px')].join('|');") ==
               "\"0.123457px\"|\"33.3333px\"|\"0.123457%\"|\"0.333333px\"|\"1e-05px\"|"
               "\"-0.123457px\"|\"123456px\"|\"1e+06px\"|\"0px\"");
    }
    {
        // A calculation in an `<integer>` slot keeps a number's six digits and
        // computes the integer it makes, rounded half up; an exact result is
        // exact in both.
        assert(ask(decl + "return [at('zIndex', 'calc(1/3)'), at('zIndex', 'calc(2/3)'),"
                          " at('zIndex', 'calc(1/7)'), at('zIndex', 'calc(100/3)'),"
                          " at('zIndex', 'calc(1/8)'), at('zIndex', 'calc(10/4)'),"
                          " at('zIndex', 'calc(3)'), at('zIndex', 'calc(123456)')].join('|');") ==
               "\"calc(0.333333)\" / \"0\"|\"calc(0.666667)\" / \"1\"|\"calc(0.142857)\" / \"0\"|"
               "\"calc(33.3333)\" / \"33\"|\"calc(0.125)\" / \"0\"|\"calc(2.5)\" / \"3\"|"
               "\"calc(3)\" / \"3\"|\"calc(123456)\" / \"123456\"");
    }
    {
        // An `<integer>` is not a number for this rule: it keeps its digits, in
        // the declaration and in the computed value both.
        assert(ask(decl + "return [at('zIndex', '1234567'), at('zIndex', '1000000'),"
                          " at('zIndex', '-1234567'), at('zIndex', '999999'),"
                          " at('columnCount', '03')].join('|');") ==
               "\"1234567\" / \"1234567\"|\"1000000\" / \"1000000\"|\"-1234567\" / \"-1234567\"|"
               "\"999999\" / \"999999\"|\"3\" / \"3\"");
    }
    {
        // A calculated number in a `<number>` slot, in a length and in a ratio:
        // the declared text carries six digits, and a negative one keeps its
        // sign.
        assert(ask("var e = document.createElement('div'); document.body.appendChild(e);"
                   " function w(prop, v) { e.style[prop] = ''; e.style[prop] = v;"
                   " return JSON.stringify(e.style[prop]); }"
                   " return [w('opacity', 'calc(1/3)'), w('opacity', 'calc(0.000001)'),"
                   " w('width', 'calc(1px/3)'), w('width', 'calc(1px * 0.3333333)'),"
                   " w('width', 'calc(2px * 0.5)'), w('aspectRatio', 'calc(1/3)'),"
                   " w('aspectRatio', 'calc(100/3)'), w('zoom', 'calc(1/3)'),"
                   " w('opacity', 'calc(-1/3)')].join('|');") ==
               "\"calc(0.333333)\"|\"calc(1e-06)\"|\"calc(0.333333px)\"|\"calc(0.333333px)\"|"
               "\"calc(1px)\"|\"calc(0.333333) / 1\"|\"calc(33.3333) / 1\"|\"calc(0.333333)\"|"
               "\"calc(-0.333333)\"");
    }
    {
        // The computed value of a calculation a `<number>` property can fold:
        // `zoom: calc(1/3)` computes `0.333333` and `zoom: calc(2147483648)`
        // computes `2.14748e+09`.
        assert(ask(decl + "return [at('zoom', 'calc(1/3)'), at('zoom', 'calc(2147483648)')].join('|');") ==
               "\"calc(0.333333)\" / \"0.333333\"|\"calc(2.14748e+09)\" / \"2.14748e+09\"");
    }
    {
        // The other doors to a declaration write the same text: a stylesheet's
        // rule, `cssText`, and the value a rule hands back.
        assert(ask("var sheet = document.createElement('style');"
                   " sheet.textContent = '#r { width: 33.3333333px } #s { opacity: 0.123456789 }';"
                   " document.head.appendChild(sheet);"
                   " var r = document.createElement('div'); r.id = 'r';"
                   " var s = document.createElement('div'); s.id = 's';"
                   " document.body.appendChild(r); document.body.appendChild(s);"
                   " var rules = sheet.sheet.cssRules;"
                   " var e = document.createElement('div');"
                   " e.style.cssText = 'margin-top: 0.1234567px';"
                   " return [JSON.stringify(rules[0].style.width), JSON.stringify(rules[1].style.opacity),"
                   " JSON.stringify(e.style.cssText), JSON.stringify(getComputedStyle(s).opacity)].join('|');") ==
               "\"33.3333px\"|\"0.123457\"|\"margin-top: 0.123457px;\"|\"0.123457\"");
    }
}
