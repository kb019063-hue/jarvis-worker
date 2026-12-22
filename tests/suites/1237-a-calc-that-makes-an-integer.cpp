// Phase 1237, finding 1237: a `calc()` in an `<integer>` slot. `z-index`,
// `order` and `column-count` took a plain integer and nothing else, so a math
// function was no declaration at all here — `z-index: calc(1 + 2)` read `""`
// and computed `auto` — where Chromium 158 keeps it, writes the folded number
// back inside `calc(...)`, and computes the integer it makes, rounded half up.
// The strings below are Chromium 158's answers (`/tmp/cz`, the pages `cz`,
// `cz2`, `cz4` and `cz5`), read whole; the one place this engine writes its own
// text is a folded number Chromium prints to seven digits (`calc(2147483648)`),
// and only the computed value is held to the browser there.
TEST(a_calc_that_makes_an_integer) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    // The declared text and the computed value of one write, as
    // `"<declared>" / "<computed>"`.
    const std::string decl =
        "function at(prop, v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.setAttribute('style', prop + ': ' + v);"
        " return JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).getPropertyValue(prop)); }"
        " function pair(prop, v) { return at(prop, v); }";

    {
        // A static calculation folds to the number it makes, and the property
        // computes the integer: Chromium 158 rounds half up, so `calc(1.5)` is
        // 2 and `calc(-0.5)` is 0.
        assert(ask(decl + "return [at('z-index', 'calc(1 + 2)'), at('z-index', 'calc(2 * 3)'),"
                          " at('z-index', 'calc(7 / 2)'), at('z-index', 'calc(-1 - 2)'),"
                          " at('z-index', 'calc(1.5)'), at('z-index', 'calc(-1.5)'),"
                          " at('z-index', 'calc(-0.5)')].join('|');") ==
               "\"calc(3)\" / \"3\"|\"calc(6)\" / \"6\"|\"calc(3.5)\" / \"4\"|"
               "\"calc(-3)\" / \"-3\"|\"calc(1.5)\" / \"2\"|\"calc(-1.5)\" / \"-1\"|"
               "\"calc(-0.5)\" / \"0\"");
    }
    {
        // A `min()`, a `max()` and a `clamp()` are written back as the
        // `calc()` holding the number they choose, a fraction and a product
        // alike. `order` reads the same way, and its initial value is `0`.
        assert(ask(decl + "return [at('z-index', 'max(1, 2)'), at('z-index', 'min(3, 2)'),"
                          " at('z-index', 'clamp(1, 5, 3)'), at('order', 'calc(2 + 3)'),"
                          " at('order', 'calc(3 / 2)'), at('order', 'min(1, 5)')].join('|');") ==
               "\"calc(2)\" / \"2\"|\"calc(2)\" / \"2\"|\"calc(3)\" / \"3\"|"
               "\"calc(5)\" / \"5\"|\"calc(1.5)\" / \"2\"|\"calc(1)\" / \"1\"");
    }
    {
        // What is no integer is no declaration: a calculation that makes a
        // length, one whose `+` has no spaces around it, and an empty one. The
        // property keeps its initial value in every case.
        assert(ask(decl + "return [at('z-index', 'calc(1px)'), at('z-index', 'calc(1 + 2px)'),"
                          " at('z-index', 'calc( 1+2 )'), at('z-index', 'calc()'),"
                          " at('z-index', 'calc(1 + 2%)')].join('|');") ==
               "\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"|\"\" / \"auto\"");
    }
    {
        // A calculation waiting on a substitution is kept as it was written and
        // computes the initial value (CSS Variables 1 §3.1): Chromium 158 keeps
        // the text of `calc(1 + var(--x))` and reads `auto` for it.
        assert(ask(decl + "function outer(prop, v, extra) { var e = document.createElement('div');"
                          " e.setAttribute('style', extra); document.body.appendChild(e);"
                          " e.style.setProperty(prop, v);"
                          " return JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
                          " JSON.stringify(getComputedStyle(e).getPropertyValue(prop)); }"
                          " return [outer('z-index', 'calc(1 + var(--x))'),"
                          " outer('order', 'calc(1 + env(x))'),"
                          " outer('z-index', 'calc(1 + var(--x))', '--x: 2'),"
                          " outer('z-index', 'calc(1px + var(--x))')].join('|');") ==
               "\"calc(1 + var(--x))\" / \"auto\"|\"calc(1 + env(x))\" / \"0\"|"
               "\"calc(1 + var(--x))\" / \"3\"|\"calc(1px + var(--x))\" / \"auto\"");
    }
    {
        // A count is at least one column, and a stack is as wide as an `int`:
        // Chromium 158 reads `column-count: calc(0)` as one column and clamps
        // `z-index: calc(2147483648)` to 2147483647.
        assert(ask(decl + "return [at('column-count', 'calc(1 + 1)'), at('column-count', 'calc(0)'),"
                          " at('column-count', 'calc(1.5)'), at('column-count', 'calc(-1)')].join('|')"
                          " + '|' + JSON.stringify(getComputedStyle((function () {"
                          " var e = document.createElement('div'); document.body.appendChild(e);"
                          " e.setAttribute('style', 'z-index: calc(2147483648)'); return e; })())"
                          ".getPropertyValue('z-index'));") ==
               "\"calc(2)\" / \"2\"|\"calc(0)\" / \"1\"|\"calc(1.5)\" / \"2\"|\"calc(-1)\" / \"1\"|"
               "\"2147483647\"");
    }
    {
        // The same text through the other doors: the camelCase property, the
        // `!important` priority (which survives the fold), and a stylesheet's
        // rule, whose own declaration and computed value both fold.
        assert(ask(decl + "var e = document.createElement('div'); document.body.appendChild(e);"
                          " e.style.zIndex = 'calc(1 + 2)';"
                          " var out = [JSON.stringify(e.style.zIndex),"
                          " JSON.stringify(getComputedStyle(e).zIndex)];"
                          " var f = document.createElement('div'); document.body.appendChild(f);"
                          " f.setAttribute('style', 'z-index: calc(1 + 2) !important');"
                          " out.push(JSON.stringify(f.style.getPropertyValue('z-index')),"
                          " JSON.stringify(f.style.getPropertyPriority('z-index')));"
                          " var sheet = document.createElement('style');"
                          " sheet.textContent = '#r { order: calc(2 + 3); z-index: calc(4 - 1) }';"
                          " document.head.appendChild(sheet);"
                          " var d = document.createElement('div'); d.id = 'r';"
                          " document.body.appendChild(d);"
                          " var rule = sheet.sheet.cssRules[0];"
                          " out.push(JSON.stringify(rule.style.getPropertyValue('order')),"
                          " JSON.stringify(getComputedStyle(d).order));"
                          " return out.join('|');") ==
               "\"calc(3)\"|\"3\"|\"calc(3)\"|\"important\"|\"calc(5)\"|\"5\"");
    }
}
