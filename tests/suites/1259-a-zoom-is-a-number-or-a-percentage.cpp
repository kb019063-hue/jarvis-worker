// Phase 1259, finding 1259: `zoom` is `<number [0,∞]> | <percentage [0,∞]> |
// normal` (CSS Viewport 1 §5.3), and this engine had no grammar entry for it,
// so any text was a declaration — `zoom: red`, `zoom: -1`, `zoom: 1px`,
// `zoom: 1 2` and `zoom: auto` all read back and computed as they were
// written, and a calculation was never folded. The computed value is the
// number: a percentage is a hundredth of itself, `normal` is one, and a zoom
// of zero or less is one too (`0`, `0%`, `-0`, `calc(0)` and `calc(-1)` all
// compute `1`, where `0.5` stays `0.5`). A calculation of no type — a number
// and a percentage added, `calc(1 + 50%)` — and one that makes a length are no
// zoom. Every string below is Chromium 158's answer (`/tmp/zm`, the pages
// `page.html` and `page2.html` with the scripts `zm`, `zm2`, `zm4` and
// `zm5`), read whole before any code was written.
TEST(a_zoom_is_a_number_or_a_percentage) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='pile'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    // The declared text and the computed value, as `"<declared>" / "<computed>"`.
    const std::string decl =
        "function at(v) { var e = document.createElement('div');"
        " document.body.appendChild(e); e.style.zoom = v;"
        " return JSON.stringify(e.style.zoom) + ' / ' +"
        " JSON.stringify(getComputedStyle(e).zoom); }";

    {
        // A number is written as the number it makes — `1e3` is `1000`, `2.0`
        // is `2`, `03` is `3`, `.5` is `0.5`, `+2` is `2`, and a `-0` is `0` —
        // and a percentage keeps its own text (`50%` is `50%`). `normal` is the
        // one keyword, written back lowercased.
        assert(ask(decl + "return [at('1'), at('2'), at('0'), at('0.5'), at('1.5'),"
                          " at('1e3'), at('2.0'), at('03'), at('.5'), at('+2'), at('-0'),"
                          " at('0.0001'), at('1e-3'), at('2.5e-1'), at('000.5'), at('.5e1')].join('|');") ==
               "\"1\" / \"1\"|\"2\" / \"2\"|\"0\" / \"1\"|\"0.5\" / \"0.5\"|\"1.5\" / \"1.5\"|"
               "\"1000\" / \"1000\"|\"2\" / \"2\"|\"3\" / \"3\"|\"0.5\" / \"0.5\"|\"2\" / \"2\"|"
               "\"0\" / \"1\"|\"0.0001\" / \"0.0001\"|\"0.001\" / \"0.001\"|\"0.25\" / \"0.25\"|"
               "\"0.5\" / \"0.5\"|\"5\" / \"5\"");
    }
    {
        // The percentage half: the declared text keeps its `%` and the computed
        // value is the hundredth of it, so `150%` computes `1.5` and `0.5%`
        // computes `0.005`. `normal` computes one.
        assert(ask(decl + "return [at('50%'), at('0%'), at('150%'), at('100%'), at('10%'),"
                          " at('50.5%'), at('0.5%'), at('normal'), at('NORMAL')].join('|');") ==
               "\"50%\" / \"0.5\"|\"0%\" / \"1\"|\"150%\" / \"1.5\"|\"100%\" / \"1\"|\"10%\" / \"0.1\"|"
               "\"50.5%\" / \"0.505\"|\"0.5%\" / \"0.005\"|\"normal\" / \"1\"|\"normal\" / \"1\"");
    }
    {
        // What is no zoom at all: a negative number or percentage, a colour, a
        // keyword that is not `normal`, a length, two components, a calculation
        // that makes a length, one of no type (a number and a percentage added)
        // and a bad calculation. Each leaves the initial value, which is `1`.
        assert(ask(decl + "return [at('-1'), at('-50%'), at('red'), at('auto'), at('1px'),"
                          " at('1 2'), at('calc(1px)'), at('calc(1 + 50%)'), at('calc( 1+2 )'),"
                          " at('calc(1 + 1)px'), at('calc(1 + 1) 2')].join('|');") ==
               "\"\" / \"1\"|\"\" / \"1\"|\"\" / \"1\"|\"\" / \"1\"|\"\" / \"1\"|\"\" / \"1\"|"
               "\"\" / \"1\"|\"\" / \"1\"|\"\" / \"1\"|\"\" / \"1\"|\"\" / \"1\"");
    }
    {
        // A calculation is kept folded inside `calc(...)`: one that makes a
        // number (`calc(1 + 0.5)` is `calc(1.5)`, `max(1, 2)` is `calc(2)`) and
        // one that makes a percentage (`calc(50% * 2)` is `calc(100%)`), and a
        // negative one is kept as it makes it (`calc(-1)`) and computes one.
        assert(ask(decl + "return [at('calc(1 + 0.5)'), at('calc(2 * 3)'), at('max(1, 2)'),"
                          " at('calc(2/4)'), at('calc(1e3)'), at('Calc(1 + 1)'), at('calc(0.25)'),"
                          " at('calc(50% + 25%)'), at('calc(50% * 2)'), at('calc(100% - 50%)'),"
                          " at('calc(2 * 1%)'), at('calc(2%)')].join('|');") ==
               "\"calc(1.5)\" / \"1.5\"|\"calc(6)\" / \"6\"|\"calc(2)\" / \"2\"|\"calc(0.5)\" / \"0.5\"|"
               "\"calc(1000)\" / \"1000\"|\"calc(2)\" / \"2\"|\"calc(0.25)\" / \"0.25\"|"
               "\"calc(75%)\" / \"0.75\"|\"calc(100%)\" / \"1\"|\"calc(50%)\" / \"0.5\"|"
               "\"calc(2%)\" / \"0.02\"|\"calc(2%)\" / \"0.02\"");
    }
    {
        // The floor of one is a computed-value rule: `calc(0)`, `calc(-1)`,
        // `calc(-0.5)` and `calc(0%)` are kept as they are written and compute
        // `1`, and `calc(-0)` is written `calc(0)` — the sign of a zero is no
        // part of the value.
        assert(ask(decl + "return [at('calc(0)'), at('calc(-1)'), at('calc(-0.5)'),"
                          " at('calc(0%)'), at('calc(-0)'), at('calc(0.5)')].join('|');") ==
               "\"calc(0)\" / \"1\"|\"calc(-1)\" / \"1\"|\"calc(-0.5)\" / \"1\"|"
               "\"calc(0%)\" / \"1\"|\"calc(0)\" / \"1\"|\"calc(0.5)\" / \"0.5\"");
    }
    {
        // A calculation waiting on a custom property keeps its text and takes
        // the initial value until the property is set, and then computes what
        // the substitution makes. `inherit`, `initial` and `unset` are still
        // the keywords in the declaration.
        assert(ask("var e = document.createElement('div'); document.body.appendChild(e);"
                   " e.style.zoom = 'var(--z)';"
                   " var before = JSON.stringify(getComputedStyle(e).zoom);"
                   " var text = JSON.stringify(e.style.zoom);"
                   " e.style.setProperty('--z', '3');"
                   " var after = JSON.stringify(getComputedStyle(e).zoom);"
                   " e.style.removeProperty('--z'); e.style.zoom = 'inherit';"
                   " var inherit = JSON.stringify(getComputedStyle(e).zoom);"
                   " e.style.zoom = 'initial';"
                   " var initial = JSON.stringify(getComputedStyle(e).zoom);"
                   " e.style.zoom = 'unset';"
                   " var unset = JSON.stringify(getComputedStyle(e).zoom);"
                   " return [text, before, after, inherit, initial, unset].join('|');") ==
               "\"var(--z)\"|\"1\"|\"3\"|\"1\"|\"1\"|\"1\"");
    }
    {
        // The other doors: a priority survives a fold, an invalid declaration
        // leaves the one before it, `removeProperty` answers what it took, and
        // `CSS.supports` asks the same grammar the declaration does.
        assert(ask("var e = document.createElement('div'); document.body.appendChild(e);"
                   " e.style.cssText = 'zoom: 2 !important';"
                   " var important = JSON.stringify(e.style.zoom) + ' / ' +"
                   " JSON.stringify(getComputedStyle(e).zoom);"
                   " e.style.cssText = 'zoom: red';"
                   " var refused = JSON.stringify(e.style.zoom) + ' / ' +"
                   " JSON.stringify(getComputedStyle(e).zoom);"
                   " e.style.cssText = 'zoom: 3'; e.style.zoom = 'red';"
                   " var kept = JSON.stringify(e.style.zoom);"
                   " e.style.zoom = '4';"
                   " var removed = JSON.stringify(e.style.removeProperty('zoom'));"
                   " var then = JSON.stringify(getComputedStyle(e).zoom);"
                   " return [important, refused, kept, removed, then,"
                   " CSS.supports('zoom', '2'), CSS.supports('zoom', 'normal'),"
                   " CSS.supports('zoom', '50%'), CSS.supports('zoom', 'red'),"
                   " CSS.supports('zoom', '-1'), CSS.supports('zoom', 'calc(50%)'),"
                   " CSS.supports('zoom', 'calc(1px)'),"
                   " CSS.supports('zoom', 'calc(1 + 50%)')].join('|');") ==
               "\"2\" / \"2\"|\"\" / \"1\"|\"3\"|\"4\"|\"1\"|true|true|true|false|false|true|false|false");
    }
    {
        // The same grammar through a stylesheet's rule, which is the door that
        // never went through `canonicalize_css_value` at all, and the computed
        // value a page reads back off the elements it applies to.
        assert(ask("var sheet = document.createElement('style');"
                   " sheet.textContent = '#r { zoom: 150% } #s { zoom: calc(1 + 1) }"
                   " #t { zoom: red }';"
                   " document.head.appendChild(sheet);"
                   " var r = document.createElement('div'); r.id = 'r';"
                   " var s = document.createElement('div'); s.id = 's';"
                   " var t = document.createElement('div'); t.id = 't';"
                   " document.body.appendChild(r); document.body.appendChild(s);"
                   " document.body.appendChild(t);"
                   " var rule = sheet.sheet.cssRules;"
                   " return [JSON.stringify(rule[0].style.zoom), JSON.stringify(rule[1].style.zoom),"
                   " JSON.stringify(rule[2].style.zoom), JSON.stringify(getComputedStyle(r).zoom),"
                   " JSON.stringify(getComputedStyle(s).zoom),"
                   " JSON.stringify(getComputedStyle(t).zoom)].join('|');") ==
               "\"150%\"|\"calc(2)\"|\"\"|\"1.5\"|\"2\"|\"1\"");
    }
}
