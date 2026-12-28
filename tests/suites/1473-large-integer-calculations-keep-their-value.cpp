// Phase 1473, finding 1473: a static calculation in an integer slot writes six
// significant digits, but its computed integer comes from the original value.
// The public spelling of calc(1234567) is calc(1.23457e+06); reading it back
// as the value would incorrectly compute 1234570. The answers below were read
// in Chromium 158.0.0 through tools/watch/chrome.sh.
TEST(large_integer_calculations_keep_their_value) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style id='sheet'>#rule { z-index: calc(1234567); }</style></head>"
              "<body><div id='rule'></div><div id='raw' style='z-index: calc(1000001)'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string at =
        "function at(v) { var e = document.createElement('div'); document.body.appendChild(e);"
        " e.style.zIndex = v; return e.style.zIndex + ' / ' + getComputedStyle(e).zIndex; }";

    {
        assert(ask(at + "return [at('calc(1234567)'), at('calc(-1234567)'), at('calc(1000000)'),"
                          " at('calc(999999)'), at('calc(1000001)'), at('calc(12345678)'),"
                          " at('calc(2147483648)'), at('calc(-2147483649)'), at('1234567'),"
                          " at('1e6')].join('|');") ==
               "calc(1.23457e+06) / 1234567|calc(-1.23457e+06) / -1234567|calc(1e+06) / 1000000|"
               "calc(999999) / 999999|calc(1e+06) / 1000001|calc(1.23457e+07) / 12345678|"
               "calc(2.14748e+09) / 2147483647|calc(-2.14748e+09) / -2147483648|1234567 / 1234567| / auto");
        assert(ask(at + "return [at('calc(1234567.4)'), at('calc(1234567.6)'),"
                          " at('calc(-1234567.4)'), at('calc(-1234567.6)'), at('calc(999999.5)'),"
                          " at('calc(-999999.5)'), at('calc(1000001.4)'), at('calc(1000001.6)'),"
                          " at('calc(1/3)'), at('calc(2/3)')].join('|');") ==
               "calc(1.23457e+06) / 1234567|calc(1.23457e+06) / 1234568|calc(-1.23457e+06) / -1234567|"
               "calc(-1.23457e+06) / -1234568|calc(1e+06) / 1000000|calc(-1e+06) / -999999|"
               "calc(1e+06) / 1000001|calc(1e+06) / 1000002|calc(0.333333) / 0|calc(0.666667) / 1");
        assert(ask(at + "return [at('calc(1234567 / 1)'), at('max(1234566, 1234567)'),"
                          " at('min(1234567, 1234568)'), at('clamp(1, 1234567, 2000000)'),"
                          " at('calc(1e6 + 1)')].join('|');") ==
               "calc(1.23457e+06) / 1234567|calc(1.23457e+06) / 1234567|calc(1.23457e+06) / 1234567|"
               "calc(1.23457e+06) / 1234567|calc(1e+06) / 1000001");
        // A length-percentage quotient is a number too, but its division is
        // part of the public text (Phase 1475), including after a CSSOM write.
        assert(ask(at + "return [at('calc(2px / 1px)'), at('calc(3px / 2px)'),"
                          " at('min(2px / 1px, 3)')].join('|');") ==
               "calc(2px / 1px) / 2|calc(3px / 2px) / 2|min(2px / 1px, 3) / 2");
        assert(ask("var e = document.createElement('div'); e.style.zIndex = 'calc(2px / 1px)';"
                   " var f = e.cloneNode(true); document.body.appendChild(f);"
                   " return [e.getAttribute('style'), f.getAttribute('style'), f.style.zIndex,"
                   " getComputedStyle(f).zIndex].join('|');") ==
               "z-index: calc(2px / 1px);|z-index: calc(2px / 1px);|calc(2px / 1px)|2");
    }
    {
        assert(ask("var e = document.getElementById('raw');"
                   " var rule = document.getElementById('sheet').sheet.cssRules[0];"
                   " return [e.style.zIndex, getComputedStyle(e).zIndex, e.getAttribute('style'),"
                   " rule.style.zIndex, getComputedStyle(document.getElementById('rule')).zIndex, rule.cssText].join('|');") ==
               "calc(1e+06)|1000001|z-index: calc(1000001)|calc(1.23457e+06)|1234567|"
               "#rule { z-index: calc(1.23457e+06); }");
        assert(ask("var e = document.getElementById('raw'); e.style.cssText = 'z-index: calc(1234567)';"
                   " e.style.setProperty('color', 'red'); var f = e.cloneNode(true); f.id = 'clone';"
                   " document.body.appendChild(f); return [e.style.getPropertyValue('z-index'),"
                   " getComputedStyle(e).zIndex, e.getAttribute('style'), f.style.zIndex,"
                   " getComputedStyle(f).zIndex, f.getAttribute('style')].join('|');") ==
               "calc(1.23457e+06)|1234567|z-index: calc(1.23457e+06); color: red;|calc(1.23457e+06)|1234567|"
               "z-index: calc(1.23457e+06); color: red;");
        assert(ask("var e = document.getElementById('raw'); var before = e.getAttribute('style');"
                   " e.setAttribute('style', before); var a = getComputedStyle(e).zIndex;"
                   " e.setAttribute('style', before + ' '); var b = getComputedStyle(e).zIndex;"
                   " e.style.zIndex = 'calc(1234567)'; var c = getComputedStyle(e).zIndex;"
                   " e.style.zIndex = 'calc(1.23457e+06)'; var d = getComputedStyle(e).zIndex;"
                   " return [a, b, c, d, e.style.zIndex, e.style.removeProperty('z-index'),"
                   " getComputedStyle(e).zIndex].join('|');") ==
               "1234567|1234570|1234567|1234570|calc(1.23457e+06)|calc(1.23457e+06)|auto");
        // The inline cascade must both keep a custom-property block whole and
        // read the exact snapshot rather than the rounded public spelling.
        assert(ask("var e = document.createElement('div'); e.id = 'nested';"
                   " e.style.cssText = '--probe: {a; z-index: 999}; z-index: calc(1234567.6)';"
                   " document.body.appendChild(e); var c = getComputedStyle(e);"
                   " return [e.style.zIndex, c.zIndex, c.getPropertyValue('--probe'),"
                   " e.getAttribute('style')].join('|');") ==
               "calc(1.23457e+06)|1234568|{a; z-index: 999}|"
               "--probe: {a; z-index: 999}; z-index: calc(1.23457e+06);");
        auto nested = page.document().get_element_by_id("nested");
        assert(nested && StyleResolver().resolve_style(nested).z_index == 1234568);
        // The ARIA reference and style precision are independent rare state:
        // changing or removing either attribute must not clear the other.
        assert(ask("var e = document.createElement('div'), target = document.createElement('span');"
                   " target.id = 'target'; document.body.appendChild(e); e.appendChild(target);"
                   " e.style.zIndex = 'calc(1234567)'; e.ariaActiveDescendantElement = target;"
                   " var a = e.ariaActiveDescendantElement === target && getComputedStyle(e).zIndex === '1234567';"
                   " e.setAttribute('style', e.getAttribute('style'));"
                   " var b = e.ariaActiveDescendantElement === target && getComputedStyle(e).zIndex === '1234567';"
                   " e.removeAttribute('aria-activedescendant');"
                   " var c = e.ariaActiveDescendantElement === null && getComputedStyle(e).zIndex === '1234567';"
                   " e.setAttribute('style', e.getAttribute('style') + ' '); var d = getComputedStyle(e).zIndex;"
                   " e.style.zIndex = 'calc(1234567)'; e.ariaActiveDescendantElement = target;"
                   " var publicText = e.getAttribute('style'); e.removeAttribute('style');"
                   " var f = e.ariaActiveDescendantElement === target && getComputedStyle(e).zIndex === 'auto';"
                   " e.setAttribute('style', publicText);"
                   " return [a, b, c, d, f, getComputedStyle(e).zIndex].join('|');") ==
               "true|true|true|1234570|true|1234570");
    }
    {
        assert(ask("var r = document.getElementById('sheet').sheet.cssRules[0];"
                   " var e = document.getElementById('rule'); r.style.zIndex = 'calc(1234567.6)';"
                   " var a = [r.style.zIndex, getComputedStyle(e).zIndex, r.cssText].join('/');"
                   " r.style.color = 'red'; var b = [r.style.zIndex, getComputedStyle(e).zIndex].join('/');"
                   " r.style.cssText = 'z-index: calc(1000001)';"
                   " var c = [r.style.zIndex, getComputedStyle(e).zIndex, r.cssText].join('/');"
                   " return [a, b, c].join('|');") ==
               "calc(1.23457e+06)/1234568/#rule { z-index: calc(1.23457e+06); }|calc(1.23457e+06)/1234568|"
               "calc(1e+06)/1000001/#rule { z-index: calc(1e+06); }");
        assert(ask("var e = document.createElement('div'); document.body.appendChild(e);"
                   " e.style.columns = 'calc(1234567)'; var a = e.style.columns + '/' + e.style.columnCount;"
                   " e.style.order = 'calc(1234567)'; e.style.orphans = 'calc(1234567)';"
                   " return [a, e.style.order, e.style.orphans].join('|');") ==
               "calc(1.23457e+06)/calc(1.23457e+06)|calc(1.23457e+06)|calc(1.23457e+06)");
    }
    {
        assert(ask("var e = document.createElement('div'); e.id = 'typed'; e.style.zIndex = 'calc(1234567)';"
                   " document.body.appendChild(e); var f = e.cloneNode(true); f.id = 'typed-clone';"
                   " document.body.appendChild(f); var low = document.createElement('div'); low.id = 'typed-low';"
                   " low.style.zIndex = 'calc(1234567.4)'; document.body.appendChild(low);"
                   " var high = document.createElement('div'); high.id = 'typed-high';"
                   " high.style.zIndex = 'calc(1234567.6)'; document.body.appendChild(high);"
                   " return [e.getAttribute('style'), getComputedStyle(e).zIndex, getComputedStyle(f).zIndex].join('|');") ==
               "z-index: calc(1.23457e+06);|1234567|1234567");
        StyleResolver resolver;
        auto typed = page.document().get_element_by_id("typed");
        auto cloned = page.document().get_element_by_id("typed-clone");
        auto low = page.document().get_element_by_id("typed-low");
        auto high = page.document().get_element_by_id("typed-high");
        assert(typed && cloned && low && high);
        assert(typed->get_attribute("style") == "z-index: calc(1.23457e+06);");
        assert(typed->style_attribute_for_cascade() == "z-index: calc(1234567);");
        assert(resolver.resolve_style(typed).z_index == 1234567);
        assert(resolver.resolve_style(cloned).z_index == 1234567);
        assert(resolver.resolve_style(low).z_index == 1234567);
        assert(resolver.resolve_style(high).z_index == 1234568);
    }
}
