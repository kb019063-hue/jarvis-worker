// Phase 1361, finding 1361: a `<number>` property's computed value is the
// number its calculation makes, not the text the calculation was written in.
// `opacity: calc(1/3)` computed `calc(0.333333)` here and `0.333333` in
// Chromium 158, `line-height: calc(1/3)` computed the text here and `5.33333px`
// there (a number line-height is a length of the element's own font size), and
// `font-weight: calc(1/3)` computed the initial `400` here and `1` there -- the
// property's own 1..1000 range and quarter step were never applied. Every
// string below is Chromium 158.0.0's answer, read whole through
// `tools/watch/chrome.sh` before any code was written (`/tmp/p128`).
TEST(a_number_property_computes_the_number_its_calculation_makes) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    // The declared text and the computed value, as `"<declared>" / "<computed>"`.
    const std::string decl =
        "function at(prop, v, fs) { var e = document.createElement('div');"
        " document.body.appendChild(e); if (fs) e.style.fontSize = fs;"
        " e.style[prop] = v;"
        " return JSON.stringify(e.style[prop]) + ' / ' +"
        " JSON.stringify(getComputedStyle(e)[prop]); }";
    {
        // `opacity` computes to its number (CSS Color 4 §10.1): a percentage
        // is a hundredth of itself, a calculation is what it makes, and the
        // result is clamped to [0, 1]. `50%` reads back `0.5` in the
        // declaration too.
        assert(ask(decl + "return [at('opacity', 'calc(1/3)'), at('opacity', 'calc(1/7)'),"
                          " at('opacity', 'calc(-1/3)'), at('opacity', 'calc(2)'),"
                          " at('opacity', '1.5'), at('opacity', '-0.5'),"
                          " at('opacity', '50%'), at('opacity', 'calc(50%)'),"
                          " at('opacity', 'calc(1e-7)'), at('opacity', 'min(0.25, 0.75)')].join('|');") ==
               "\"calc(0.333333)\" / \"0.333333\"|\"calc(0.142857)\" / \"0.142857\"|"
               "\"calc(-0.333333)\" / \"0\"|\"calc(2)\" / \"1\"|\"1.5\" / \"1\"|"
               "\"-0.5\" / \"0\"|\"0.5\" / \"0.5\"|\"calc(50%)\" / \"0.5\"|"
               "\"calc(1e-07)\" / \"1e-07\"|\"calc(0.25)\" / \"0.25\"");
    }
    {
        // A `line-height` that a calculation reduces to a bare number computes
        // to the length that number makes of the element's own font size
        // (CSS 2.1 §10.8.1), at 16px and at 10px.
        assert(ask(decl + "return [at('lineHeight', 'calc(1/3)'), at('lineHeight', 'calc(2)'),"
                          " at('lineHeight', 'calc(0.5)'), at('lineHeight', 'calc(-1/3)'),"
                          " at('lineHeight', 'min(1, 2)'), at('lineHeight', 'max(1, 2)'),"
                          " at('lineHeight', 'clamp(0.5, 1, 2)'), at('lineHeight', 'calc(1e-7)'),"
                          " at('lineHeight', 'calc(1.5)'), at('lineHeight', 'calc(1/3)', '10px'),"
                          " at('lineHeight', 'calc(2)', '10px')].join('|');") ==
               "\"calc(0.333333)\" / \"5.33333px\"|\"calc(2)\" / \"32px\"|"
               "\"calc(0.5)\" / \"8px\"|\"calc(-0.333333)\" / \"0px\"|"
               "\"calc(1)\" / \"16px\"|\"calc(2)\" / \"32px\"|\"calc(1)\" / \"16px\"|"
               "\"calc(1e-07)\" / \"1.6e-06px\"|\"calc(1.5)\" / \"24px\"|"
               "\"calc(0.333333)\" / \"3.33333px\"|\"calc(2)\" / \"20px\"");
    }
    {
        // `font-weight` computes to its number (CSS Fonts 4 §5.2.1), clamped
        // to 1..1000 and taken down to a quarter step: `calc(1/3)` is `1`,
        // `calc(1e6)` is `1000`, `1.4` is `1.25` and `999.999` is `999.75`.
        assert(ask(decl + "return [at('fontWeight', 'calc(1/3)'), at('fontWeight', 'calc(400.5)'),"
                          " at('fontWeight', 'calc(1e6)'), at('fontWeight', 'calc(0)'),"
                          " at('fontWeight', 'calc(2000)'), at('fontWeight', '1.4'),"
                          " at('fontWeight', '1.25'), at('fontWeight', '999.999'),"
                          " at('fontWeight', '400.5'), at('fontWeight', 'bold')].join('|');") ==
               "\"calc(0.333333)\" / \"1\"|\"calc(400.5)\" / \"400.5\"|"
               "\"calc(1e+06)\" / \"1000\"|\"calc(0)\" / \"1\"|\"calc(2000)\" / \"1000\"|"
               "\"1.4\" / \"1.25\"|\"1.25\" / \"1.25\"|\"999.999\" / \"999.75\"|"
               "\"400.5\" / \"400.5\"|\"bold\" / \"700\"");
    }
    {
        // A number `line-height` is inherited as a number, so the recipient's
        // own font size is the basis: a parent at 32px with `calc(1/3)` is
        // 10.6667px and its 16px child 5.33333px.
        assert(ask("var p = document.createElement('div'); p.style.fontSize = '32px';"
                   " p.style.lineHeight = 'calc(1/3)';"
                   " var k = document.createElement('span'); k.style.fontSize = '16px';"
                   " k.textContent = 'x'; p.appendChild(k); document.body.appendChild(p);"
                   " var q = document.createElement('div'); q.style.fontSize = '16px';"
                   " q.style.lineHeight = 'calc(1/3)';"
                   " var j = document.createElement('span'); j.style.fontSize = '32px';"
                   " j.textContent = 'x'; q.appendChild(j); document.body.appendChild(q);"
                   " return [getComputedStyle(p).lineHeight, getComputedStyle(k).lineHeight,"
                   " getComputedStyle(q).lineHeight, getComputedStyle(j).lineHeight].join('|');") ==
               "10.6667px|5.33333px|5.33333px|10.6667px");
    }
    {
        // The other `<number>` properties keep the folds they already had: a
        // grow or shrink factor is a number clamped at zero, and a zoom is a
        // number of which zero or less is `1`.
        assert(ask(decl + "return [at('flexGrow', 'calc(1/3)'), at('flexGrow', 'calc(4)'),"
                          " at('flexShrink', 'calc(1/3)'), at('zoom', 'calc(1/3)'),"
                          " at('zoom', 'calc(0)'), at('zoom', '50%')].join('|');") ==
               "\"calc(0.333333)\" / \"0.333333\"|\"calc(4)\" / \"4\"|"
               "\"calc(0.333333)\" / \"0.333333\"|\"calc(0.333333)\" / \"0.333333\"|"
               "\"calc(0)\" / \"1\"|\"50%\" / \"0.5\"");
    }
}
