// Phase 1267, finding 1267: `aspect-ratio` is `auto || <ratio>` (CSS Sizing 4
// §5.1) and this engine had no grammar for it at all — a property with no
// entry keeps whatever text it is given, so `aspect-ratio: red`, `-1`, `16/`,
// `50%` and `16 / 9 / 1` were all declarations, `16/9` was never written
// `16 / 9`, and a `calc()` was never folded. The strings below are Chromium
// 158's answers, read whole from the pages `ar`, `ar2`, `ar3`, `ar4` and `ar5`
// (the readings that turn on a repeating fraction, which differ only in the
// number's digits, are in finding 1267 and not here).
TEST(aspect_ratio_is_a_ratio_with_spaces) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string decl =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.setAttribute('style', prop + ': ' + v);"
        " return JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).getPropertyValue(prop)); }";

    {
        // A `<ratio>` is written as the browser writes it: one number takes a
        // `/ 1`, two take one space on each side of the `/`, and a number
        // with a fraction, an exponent or a leading zero is the number it is.
        // `1 / 0` and `0` are ratios; `AUTO` is the keyword.
        assert(ask(decl + "return [at('aspect-ratio', '16/9'), at('aspect-ratio', '16 / 9'),"
                          " at('aspect-ratio', '1'), at('aspect-ratio', '1.5'),"
                          " at('aspect-ratio', '0'), at('aspect-ratio', '1/0'),"
                          " at('aspect-ratio', '0/1'), at('aspect-ratio', '0.5'),"
                          " at('aspect-ratio', '1/2'), at('aspect-ratio', '2.0'),"
                          " at('aspect-ratio', '1e3'), at('aspect-ratio', '03'),"
                          " at('aspect-ratio', 'AUTO'), at('aspect-ratio', '16/9 ')].join('|');") ==
               "\"16 / 9\" / \"16 / 9\"|\"16 / 9\" / \"16 / 9\"|\"1 / 1\" / \"1 / 1\"|"
               "\"1.5 / 1\" / \"1.5 / 1\"|\"0 / 1\" / \"0 / 1\"|\"1 / 0\" / \"1 / 0\"|"
               "\"0 / 1\" / \"0 / 1\"|\"0.5 / 1\" / \"0.5 / 1\"|\"1 / 2\" / \"1 / 2\"|"
               "\"2 / 1\" / \"2 / 1\"|\"1000 / 1\" / \"1000 / 1\"|\"3 / 1\" / \"3 / 1\"|"
               "\"auto\" / \"auto\"|\"16 / 9\" / \"16 / 9\"");
    }
    {
        // `auto` is a component of its own and is written first, whichever
        // side of the ratio it stood on; a single number beside it takes its
        // `/ 1` too.
        assert(ask(decl + "return [at('aspect-ratio', 'auto'), at('aspect-ratio', 'auto 16/9'),"
                          " at('aspect-ratio', '16/9 auto'), at('aspect-ratio', 'auto 2'),"
                          " at('aspect-ratio', '2 auto'), at('aspect-ratio', 'auto 0'),"
                          " at('aspect-ratio', 'auto 1e3'), at('aspect-ratio', '1/0 auto'),"
                          " at('aspect-ratio', 'auto  16  /  9')].join('|');") ==
               "\"auto\" / \"auto\"|\"auto 16 / 9\" / \"auto 16 / 9\"|"
               "\"auto 16 / 9\" / \"auto 16 / 9\"|\"auto 2 / 1\" / \"auto 2 / 1\"|"
               "\"auto 2 / 1\" / \"auto 2 / 1\"|\"auto 0 / 1\" / \"auto 0 / 1\"|"
               "\"auto 1000 / 1\" / \"auto 1000 / 1\"|\"auto 1 / 0\" / \"auto 1 / 0\"|"
               "\"auto 16 / 9\" / \"auto 16 / 9\"");
    }
    {
        // What is no ratio at all: a negative number, a missing side, a third
        // side, `auto` twice with no ratio, a length, a colour, a percentage,
        // a keyword — and `auto/2`, since a component stands apart from the
        // next by whitespace.
        assert(ask(decl + "return [at('aspect-ratio', '-1'), at('aspect-ratio', '16/'),"
                          " at('aspect-ratio', '16 /'), at('aspect-ratio', '/ 2'),"
                          " at('aspect-ratio', '16 / 9 / 1'), at('aspect-ratio', 'auto auto'),"
                          " at('aspect-ratio', 'auto 16/9 auto'), at('aspect-ratio', '16px'),"
                          " at('aspect-ratio', 'red'), at('aspect-ratio', '50%'),"
                          " at('aspect-ratio', 'none'), at('aspect-ratio', 'auto/2')].join('|');") ==
               "\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|"
               "\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|"
               "\"\" / \"auto\"|\"\" / \"auto\"");
    }
    {
        // A side may be a math function: a static one is written back folded
        // inside `calc(...)` and the computed value resolves it, while a
        // plain side stays plain. A calculation that makes a length is no
        // side, and neither is one whose operator has no space (CSS Values 4
        // §10.1).
        assert(ask(decl + "return [at('aspect-ratio', 'calc(1 + 1)'), at('aspect-ratio', 'calc(2) / 3'),"
                          " at('aspect-ratio', '2 / calc(3)'), at('aspect-ratio', 'calc(1.5) / calc(2)'),"
                          " at('aspect-ratio', 'calc(1 + 2) / calc(1 + 1)'),"
                          " at('aspect-ratio', 'max(1, 2)'), at('aspect-ratio', 'clamp(1, 2, 3)'),"
                          " at('aspect-ratio', 'calc(10/4)'), at('aspect-ratio', 'calc(1/8)'),"
                          " at('aspect-ratio', 'auto calc(2)'), at('aspect-ratio', 'calc(2) auto')].join('|');") ==
               "\"calc(2) / 1\" / \"2 / 1\"|\"calc(2) / 3\" / \"2 / 3\"|"
               "\"2 / calc(3)\" / \"2 / 3\"|\"calc(1.5) / calc(2)\" / \"1.5 / 2\"|"
               "\"calc(3) / calc(2)\" / \"3 / 2\"|\"calc(2) / 1\" / \"2 / 1\"|"
               "\"calc(2) / 1\" / \"2 / 1\"|\"calc(2.5) / 1\" / \"2.5 / 1\"|"
               "\"calc(0.125) / 1\" / \"0.125 / 1\"|\"auto calc(2) / 1\" / \"auto 2 / 1\"|"
               "\"auto calc(2) / 1\" / \"auto 2 / 1\"");
    }
    {
        // A calculated side is kept whatever it makes and the computed value
        // floors it at zero — `calc(-1)` computes `0 / 1` where a plain `-1`
        // is no declaration — and a calculation that makes a length, or one
        // whose operator has no space, is refused.
        assert(ask(decl + "return [at('aspect-ratio', 'calc(-1)'), at('aspect-ratio', 'calc(1px)'),"
                          " at('aspect-ratio', 'calc( 1+2 )')].join('|');") ==
               "\"calc(-1) / 1\" / \"0 / 1\"|\"\" / \"auto\"|\"\" / \"auto\"");
    }
    {
        // The global keywords are still theirs, `!important` survives the
        // grammar, and `CSS.supports` reads the same grammar the declaration
        // does — it said yes to `red` and to `-1` before this.
        assert(ask(decl + "return [at('aspect-ratio', 'inherit'), at('aspect-ratio', 'initial'),"
                          " at('aspect-ratio', 'unset'), at('aspect-ratio', '16/9 !important'),"
                          " String(CSS.supports('aspect-ratio', '16/9')),"
                          " String(CSS.supports('aspect-ratio', 'red')),"
                          " String(CSS.supports('aspect-ratio', '16/9 auto')),"
                          " String(CSS.supports('aspect-ratio', '-1'))].join('|');") ==
               "\"inherit\" / \"auto\"|\"initial\" / \"auto\"|\"unset\" / \"auto\"|"
               "\"16 / 9\" / \"16 / 9\"|true|false|true|false");
    }
    {
        // The same grammar through a stylesheet's rule, which is the door that
        // never went through `canonicalize_css_value` at all.
        assert(ask("var sheet = document.createElement('style');"
                   " sheet.textContent = '#r { aspect-ratio: 16/9 auto; }"
                   " #s { aspect-ratio: red; }';"
                   " document.head.appendChild(sheet);"
                   " var d = document.createElement('div'); d.id = 'r';"
                   " document.body.appendChild(d);"
                   " var e = document.createElement('div'); e.id = 's';"
                   " document.body.appendChild(e);"
                   " return [JSON.stringify(sheet.sheet.cssRules[0].style.getPropertyValue('aspect-ratio')),"
                   " JSON.stringify(getComputedStyle(d).getPropertyValue('aspect-ratio')),"
                   " JSON.stringify(sheet.sheet.cssRules[1].style.getPropertyValue('aspect-ratio')),"
                   " JSON.stringify(getComputedStyle(e).getPropertyValue('aspect-ratio'))].join('|');") ==
               "\"auto 16 / 9\"|\"auto 16 / 9\"|\"\"|\"auto\"");
    }
}
