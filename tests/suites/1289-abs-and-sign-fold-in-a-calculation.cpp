// Phase 1289, finding 1289: `abs()` and `sign()` are math functions like the
// others (CSS Values 4 §10.9 and §10.10), and this engine echoed them as they
// were written — `calc(abs(-1px))` read back as itself where Chromium 158
// writes `calc(1px)`, `calc(sign(1em) * 2em)` stayed in that order where the
// browser writes `calc(2em * sign(1em))`, and the type errors they make
// (`calc(sign(-1) + 1px)`, a `sign()` in a length's place) were declarations
// where it refuses them. An argument that is absolute folds — a number, `px`,
// `s`, `deg` — and one that is a relative unit, a percentage or a kept
// function leaves the call whole with its argument folded. The strings below
// are Chromium 158's answers, read whole from `/tmp/sg/sg{,2,3,4,5}.js`.
TEST(abs_and_sign_fold_in_a_calculation) {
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
        // An `abs()` of an absolute value is that value: the magnitude of a
        // plain length, of a subtraction that folds to one, of a comparison
        // that folds to one, and of a product with a number.
        assert(ask(decl + "return [at('margin-left', 'calc(abs(1px))'),"
                          " at('margin-left', 'calc(abs(-1px))'),"
                          " at('margin-left', 'calc(abs(1px - 3px))'),"
                          " at('margin-left', 'calc(abs(1e3px))'),"
                          " at('margin-left', 'calc(abs(0px))'),"
                          " at('margin-left', 'calc(abs(min(1px, 2px)))'),"
                          " at('margin-left', 'calc(abs(1px) + 1px)'),"
                          " at('margin-left', 'calc(abs(1px) * 2)')].join('|');") ==
               "\"calc(1px)\" / \"1px\"|\"calc(1px)\" / \"1px\"|\"calc(2px)\" / \"2px\"|"
               "\"calc(1000px)\" / \"1000px\"|\"calc(0px)\" / \"0px\"|\"calc(1px)\" / \"1px\"|"
               "\"calc(2px)\" / \"2px\"|\"calc(2px)\" / \"2px\"");
    }
    {
        // An `abs()` of anything else — a relative unit, a percentage, a sum
        // with a relative term — keeps its call, at the top of a declaration
        // without the calc() around it, with its argument folded and sorted;
        // a product of it with a number keeps the number first.
        assert(ask(decl + "return [at('margin-left', 'calc(abs(4em))'),"
                          " at('margin-left', 'calc(abs(-4em))'),"
                          " at('margin-left', 'calc(abs(50%))'),"
                          " at('margin-left', 'calc(abs(-50%))'),"
                          " at('margin-left', 'calc(abs(1px + 2em))'),"
                          " at('margin-left', 'calc(abs(-4em) * 2)')].join('|');") ==
               "\"abs(4em)\" / \"64px\"|\"abs(-4em)\" / \"64px\"|\"abs(50%)\" / \"abs(50%)\"|"
               "\"abs(-50%)\" / \"abs(-50%)\"|\"abs(2em + 1px)\" / \"33px\"|"
               "\"calc(2 * abs(-4em))\" / \"128px\"");
    }
    {
        // A `sign()` of an absolute value is a number — -1, 0 or 1 — and it
        // folds into whatever it multiplies, wherever it stands.
        assert(ask(decl + "return [at('margin-left', 'calc(sign(1px) * 2em)'),"
                          " at('margin-left', 'calc(sign(-1px) * 2em)'),"
                          " at('margin-left', 'calc(sign(0px) * 2em)'),"
                          " at('margin-left', 'calc(2em * sign(1px))'),"
                          " at('margin-left', 'calc(sign(-0px) * 2em)')].join('|');") ==
               "\"calc(2em)\" / \"32px\"|\"calc(-2em)\" / \"-32px\"|\"calc(0em)\" / \"0px\"|"
               "\"calc(2em)\" / \"32px\"|\"calc(0em)\" / \"0px\"");
    }
    {
        // A `sign()` of a relative value keeps its call, and the product it
        // makes writes the length first and the function after it, as both
        // references do.
        assert(ask(decl + "return [at('margin-left', 'calc(sign(1em) * 2em)'),"
                          " at('margin-left', 'calc(sign(-1em) * 2em)'),"
                          " at('margin-left', 'calc(sign(1px + 2em) * 2em)'),"
                          " at('margin-left', 'calc(sign(2em - 1px) * 2em)')].join('|');") ==
               "\"calc(2em * sign(1em))\" / \"32px\"|\"calc(2em * sign(-1em))\" / \"-32px\"|"
               "\"calc(2em * sign(2em + 1px))\" / \"32px\"|\"calc(2em * sign(2em - 1px))\" / \"32px\"");
    }
    {
        // The types these two make are refused where they do not fit: a
        // `sign()` is a number everywhere (CSS Values 4 §10.10), so it is no
        // length, and a number beside a length is no sum, as `calc(2 + 3px)`
        // has been refused since Phase 1142.
        assert(ask(decl + "return [at('margin-left', 'calc(sign(-1) + 1px)'),"
                          " at('margin-left', 'calc(abs(1) + 1px)'),"
                          " at('margin-left', 'calc(sign(1px))'),"
                          " at('margin-left', 'calc(abs(1 - 3))'),"
                          " at('margin-left', 'calc(abs(1px))')].join('|');") ==
               "\"\" / \"0px\"|\"\" / \"0px\"|\"\" / \"0px\"|\"\" / \"0px\"|\"calc(1px)\" / \"1px\"");
    }
    {
        // The computed value of a kept `abs()` is the length it makes — and so
        // is that of a kept `min()`, `max()` or `clamp()`, which this engine
        // left as its declaration from Phase 932 until now.
        assert(ask(decl + "return [at('margin-left', 'calc(abs(4em))'),"
                          " at('margin-left', 'calc(abs(1px + 2em))'),"
                          " at('margin-left', 'min(1px, 2em)'),"
                          " at('margin-left', 'max(1px, 2em)'),"
                          " at('margin-left', 'clamp(1px, 2em, 3px)'),"
                          " at('width', 'min(1px, 2em)')].join('|');") ==
               "\"abs(4em)\" / \"64px\"|\"abs(2em + 1px)\" / \"33px\"|\"min(1px, 2em)\" / \"1px\"|"
               "\"max(1px, 2em)\" / \"32px\"|\"clamp(1px, 2em, 3px)\" / \"3px\"|"
               "\"min(1px, 2em)\" / \"1px\"");
    }
    {
        // A kept `sign()` with a unit is a product, and a sum writes it in
        // parentheses: Chromium 158 answers `calc(10px + (5px * sign(1em)))`
        // where `folded_body` wrote `calc(10px + 5px * sign(1em))`. A scalar
        // beside it folds into the length — `2 * (sign(1em) * 5px)` is
        // `10px * sign(1em)` — and `-1 *` keeps its minus on that length.
        assert(ask(decl + "return [at('margin-left', 'calc(10px + (sign(1em) * 5px))'),"
                          " at('margin-left', 'calc(10px - (sign(1em) * 5px))'),"
                          " at('margin-left', 'calc(-1 * (sign(1em) * 5px))'),"
                          " at('margin-left', 'calc(2 * (sign(1em) * 5px))'),"
                          " at('margin-left', 'calc(10px + (2 * (sign(1em) * 5px)))'),"
                          " at('margin-left', 'calc(2em * sign(1em))')].join('|');") ==
               "\"calc(10px + (5px * sign(1em)))\" / \"15px\"|"
               "\"calc(10px - (5px * sign(1em)))\" / \"5px\"|"
               "\"calc(-5px * sign(1em))\" / \"-5px\"|"
               "\"calc(10px * sign(1em))\" / \"10px\"|"
               "\"calc(10px + (10px * sign(1em)))\" / \"20px\"|"
               "\"calc(2em * sign(1em))\" / \"32px\"");
    }
    {
        // The WPT flex lane's own value, which this phase refused for an hour:
        // a container unit is a length (`grid_length_unit` knows `cqw`), so
        // `sign(20cqw - 10px)` is a number and `calc(10px + (sign(20cqw -
        // 10px) * 5px))` is a declaration. The values are the ones the page
        // reads; `cqw`'s own computed value is left as written here where
        // Chromium answers `160px` — recorded as left in finding 1289.
        assert(ask(decl + "return [at('margin-left', 'calc(20cqw)'),"
                          " at('margin-left', 'calc(10px + (sign(20cqw - 10px) * 5px))'),"
                          " at('flex', '1 1 calc(10px + (sign(20cqw - 10px) * 5px))'),"
                          " at('margin-left', 'calc(sign(20cqw))')].join('|');") ==
               "\"calc(20cqw)\" / \"calc(20cqw)\"|"
               "\"calc(10px + (5px * sign(20cqw - 10px)))\" / "
               "\"calc(10px + (5px * sign(20cqw - 10px)))\"|"
               "\"1 1 calc(10px + (5px * sign(20cqw - 10px)))\" / "
               "\"1 1 calc(10px + (5px * sign(20cqw - 10px)))\"|"
               "\"\" / \"0px\"");
    }
    {
        // A math function stands where a length does, without a calc() around
        // it, and both doors — the style attribute's `setProperty` and a
        // stylesheet's rule — read the same grammar.
        assert(ask("var e = document.createElement('div'); document.body.appendChild(e);"
                   " e.style.setProperty('margin-left', 'abs(-4em)', 'important');"
                   " var sheet = document.createElement('style');"
                   " sheet.textContent = '#r { margin-left: calc(abs(-1px)) }';"
                   " document.head.appendChild(sheet);"
                   " var d = document.createElement('div'); d.id = 'r';"
                   " document.body.appendChild(d);"
                   " return [JSON.stringify(e.style.getPropertyValue('margin-left')),"
                   " JSON.stringify(e.style.getPropertyPriority('margin-left')),"
                   " JSON.stringify(sheet.sheet.cssRules[0].style.getPropertyValue('margin-left')),"
                   " JSON.stringify(getComputedStyle(d).marginLeft)].join('|');") ==
               "\"abs(-4em)\"|\"important\"|\"calc(1px)\"|\"1px\"");
    }
}
