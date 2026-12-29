// Phase 1570, finding 1570: a number slot folds static abs()/sign(), keeps
// relative and percentage calls, and computes their result (Chromium 158).
TEST(number_slot_abs_and_sign) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>body { font-size: 16px; }"
              "#target { font-size: 16px; }</style></head><body><div id='target'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const auto expect = [&](const std::string& body, const std::string& expected) {
        const std::string actual = ask(body);
        if (actual != expected) std::cerr << "1570: " << actual << " != " << expected << '\n';
        assert(actual == expected);
    };
    const std::string decl =
        "var e = document.getElementById('target');"
        "function at(prop, v, width) { e.style.cssText = ''; if (width) e.style.width = width;"
        " e.style.setProperty(prop, v); return JSON.stringify(e.style.getPropertyValue(prop)) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).getPropertyValue(prop)); }";

    // All three opacity slots take a percentage as well as a number. Static
    // abs/sign folds; a relative argument, a percentage (even zero), and a
    // dynamic product/sum keep their calls. A type mismatch is refused.
    for (const char* property : {"opacity", "fill-opacity", "stroke-opacity"}) {
        const std::string p = std::string("'") + property + "'";
        expect(decl + "return [at(" + p + ", 'abs(-0.5)'), at(" + p + ", 'calc(abs(-0.5))'),"
               "at(" + p + ", 'sign(-1px)'), at(" + p + ", 'sign(1s)'), at(" + p + ", 'sign(-1deg)'),"
               "at(" + p + ", 'sign(1turn - 180deg)'), at(" + p + ", 'sign(1s + 2px)'),"
               "at(" + p + ", 'abs(-4em)')].join('|');",
               "\"calc(0.5)\" / \"0.5\"|\"calc(0.5)\" / \"0.5\"|\"calc(-1)\" / \"0\"|"
               "\"calc(1)\" / \"1\"|\"calc(-1)\" / \"0\"|\"calc(1)\" / \"1\"|"
               "\"\" / \"1\"|\"\" / \"1\"");
        expect(decl + "return [at(" + p + ", 'calc(sign(-4em))'), at(" + p + ", 'sign(4em)'),"
               "at(" + p + ", 'sign(0em)'), at(" + p + ", 'sign(1em - 16px)'),"
               "at(" + p + ", 'sign(50%)'), at(" + p + ", 'calc(sign(-50%))'),"
               "at(" + p + ", 'sign(0%)'), at(" + p + ", 'calc(abs(-50%))')].join('|');",
               "\"sign(-4em)\" / \"0\"|\"sign(4em)\" / \"1\"|\"sign(0em)\" / \"0\"|"
               "\"sign(1em - 16px)\" / \"0\"|\"sign(50%)\" / \"1\"|\"sign(-50%)\" / \"0\"|"
               "\"sign(0%)\" / \"0\"|\"abs(-50%)\" / \"0.5\"");
        expect(decl + "return [at(" + p + ", 'calc(1 + sign(-4em))'),"
               "at(" + p + ", 'calc(sign(-4em) * 2)'), at(" + p + ", 'calc(sign(4em) * 0.5)'),"
               "at(" + p + ", 'calc(sign(-4em) + sign(2em))'),"
               "at(" + p + ", 'calc(sign(1px) + sign(-4em))'),"
               "at(" + p + ", 'calc(sign(4em) * sign(2em))'),"
               "at(" + p + ", 'calc(sign(4em) * 0)')].join('|');",
               "\"calc(1 + sign(-4em))\" / \"0\"|\"calc(2 * sign(-4em))\" / \"0\"|"
               "\"calc(0.5 * sign(4em))\" / \"0.5\"|\"calc(sign(-4em) + sign(2em))\" / \"0\"|"
               "\"calc(1 + sign(-4em))\" / \"0\"|\"calc(sign(4em) * sign(2em))\" / \"1\"|"
               "\"calc(0 * sign(4em))\" / \"0\"");
    }

    // A flex factor, a font weight and a zoom accept sign() of a percentage
    // as a number, but refuse abs() of a percentage (only opacity and zoom
    // take a percentage value). The property ranges are applied afterward.
    expect(decl + "return [at('flex-grow', 'calc(sign(-4em))'), at('flex-shrink', 'sign(4em)'),"
           "at('flex-grow', 'sign(50%)'), at('flex-shrink', 'calc(sign(-50%))'),"
           "at('font-weight', 'calc(1 + sign(50%))'), at('font-weight', 'sign(-1s)'),"
           "at('zoom', 'sign(1deg)'), at('zoom', 'calc(1 + sign(50%))')].join('|');",
           "\"sign(-4em)\" / \"0\"|\"sign(4em)\" / \"1\"|\"sign(50%)\" / \"1\"|"
           "\"sign(-50%)\" / \"0\"|\"calc(1 + sign(50%))\" / \"2\"|\"calc(-1)\" / \"1\"|"
           "\"calc(1)\" / \"1\"|\"calc(1 + sign(50%))\" / \"2\"");
    expect(decl + "return [at('flex-grow', 'abs(-50%)'), at('flex-shrink', 'calc(abs(-50%))'),"
           "at('font-weight', 'abs(-50%)'), at('zoom', 'calc(abs(-50%))'),"
           "at('zoom', 'calc(abs(-50%) + 25%)'), at('zoom', 'abs(-4em)'),"
           "at('opacity', 'calc(1 + 50%)')].join('|');",
           "\"\" / \"0\"|\"\" / \"1\"|\"\" / \"400\"|\"abs(-50%)\" / \"0.5\"|"
           "\"calc(25% + abs(-50%))\" / \"0.75\"|\"\" / \"1\"|\"\" / \"1\"");

    // A line-height number uses the element's font, and a percentage uses the
    // font where it was declared. A bare length remains a length there.
    expect(decl + "return [at('line-height', 'calc(sign(-4em))'), at('line-height', 'sign(1s)'),"
           "at('line-height', 'calc(sign(50%))'), at('line-height', 'abs(-50%)'),"
           "at('line-height', 'calc(abs(-50%) + 25%)'), at('line-height', 'calc(abs(-4em))'),"
           "at('line-height', 'calc(abs(1px))'), at('line-height', 'abs(-1e6)')].join('|');",
           "\"sign(-4em)\" / \"0px\"|\"calc(1)\" / \"16px\"|\"sign(50%)\" / \"16px\"|"
           "\"abs(-50%)\" / \"8px\"|\"calc(25% + abs(-50%))\" / \"12px\"|"
           "\"abs(-4em)\" / \"64px\"|\"calc(1px)\" / \"1px\"|\"calc(1e+06)\" / \"1.6e+07px\"");

    // Comparison functions stay when a sign is dynamic, and fold when all
    // their arguments are static. Typed quotients remain in a kept sign.
    expect(decl + "return [at('opacity', 'min(sign(4em), 2)'), at('opacity', 'max(1, sign(-4em))'),"
           "at('opacity', 'clamp(0, sign(4em), 2)'), at('opacity', 'min(abs(-0.5), 2)'),"
           "at('opacity', 'calc(sign(1s / 2s) * 2)'), at('opacity', 'calc(abs(-0.5) * sign(-4em))'),"
           "at('opacity', 'abs(-1e6)')].join('|');",
           "\"min(sign(4em), 2)\" / \"1\"|\"max(1, sign(-4em))\" / \"1\"|"
           "\"clamp(0, sign(4em), 2)\" / \"1\"|\"calc(0.5)\" / \"0.5\"|"
           "\"calc(2 * sign(1s / 2s))\" / \"1\"|\"calc(0.5 * sign(-4em))\" / \"0\"|"
           "\"calc(1e+06)\" / \"1\"");

    // The font is read at computed-value time, not at declaration time.
    expect("var e = document.getElementById('target'); var a = [];"
           "for (var i = 0; i < 3; ++i) { var size = [10, 16, 20][i];"
           "e.style.cssText = 'font-size:' + size + 'px; opacity:sign(1em - 16px);' +"
           "'flex-grow:sign(1em - 16px); line-height:sign(1em - 16px); zoom:sign(1em - 16px)';"
           "var s = getComputedStyle(e); a.push([e.style.opacity, s.opacity, s.flexGrow, s.lineHeight, s.zoom].join('/')); }"
           "return a.join('|');",
           "sign(1em - 16px)/0/0/0px/1|sign(1em - 16px)/0/0/0px/1|sign(1em - 16px)/1/1/20px/1");

    // A mixed length/percentage in sign() uses the fixed 100-point hint, not
    // the element's width; a pure percentage is signed the same way.
    expect(decl + "var a = []; for (var i = 0; i < 2; ++i) { var w = [20, 200][i] + 'px';"
           "a.push(at('opacity', 'sign(51px - 50%)', w), at('opacity', 'sign(1px - 50%)', w),"
           "at('opacity', 'sign(1px - 1%)', w), at('opacity', 'sign(2px - 1%)', w)); } return a.join('|');",
           "\"sign(-50% + 51px)\" / \"1\"|\"sign(-50% + 1px)\" / \"0\"|"
           "\"sign(-1% + 1px)\" / \"0\"|\"sign(-1% + 2px)\" / \"1\"|"
           "\"sign(-50% + 51px)\" / \"1\"|\"sign(-50% + 1px)\" / \"0\"|"
           "\"sign(-1% + 1px)\" / \"0\"|\"sign(-1% + 2px)\" / \"1\"");

    // The same value through a stylesheet, a style attribute, CSS text, a
    // shorthand, and CSS.supports; priority is independent of normalization.
    expect("var e = document.getElementById('target'); var s = document.createElement('style');"
           "s.textContent = '#target { opacity: calc(sign(-4em)); flex-grow: calc(sign(4em)); }';"
           "document.head.appendChild(s); e.style.cssText = '';"
           "var a = [s.sheet.cssRules[0].style.opacity, getComputedStyle(e).opacity,"
           "s.sheet.cssRules[0].style.flexGrow, getComputedStyle(e).flexGrow];"
           "s.parentNode.removeChild(s); e.setAttribute('style', 'opacity: calc(sign(50%)) !important');"
           "a.push(e.style.opacity, e.style.getPropertyPriority('opacity'), getComputedStyle(e).opacity);"
           "e.style.cssText = 'opacity: calc(abs(-50%))';"
           "a.push(e.style.opacity, getComputedStyle(e).opacity);"
           "e.style.cssText = ''; e.style.flex = 'calc(sign(1px) + sign(-4em)) 1 0%';"
           "a.push(e.style.flexGrow, getComputedStyle(e).flexGrow);"
           "a.push(CSS.supports('opacity', 'sign(50%)'), CSS.supports('flex-grow', 'abs(-50%)'));"
           "return a.join('|');",
           "sign(-4em)|0|sign(4em)|1|sign(50%)|important|1|abs(-50%)|0.5|calc(1 + sign(-4em))|0|true|false");
}
