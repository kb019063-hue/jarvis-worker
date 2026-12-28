// Phase 790, finding 790: a column rule's width is not zeroed by a style that
// is not drawn. Phase 781 measured it beside `outline-width` -- CSS
// Multi-column 1 §4's computed-value line says `0` when `column-rule-style` is
// `none`, as CSS UI 4 §2.1 says for an outline -- and left it open because it
// was a second property. Both references keep the declared width: `7px` with
// no style at all, with `none` and with `hidden`, while `border-top-width: 7px`
// with no style is `0px` in all three. This suite holds the engine to that,
// and to the border's and the outline's answers, which must not move.
//
// Every expected value below was taken from jsdom 31.0.0 and Chromium 158.0.0
// on 4 December 2026, on a page that asked each engine for the same
// `getComputedStyle` and `el.style` values (docs/phases/790-….md says how the
// two were driven), and the two agreed on all of them.
//
// The engine, as the source stood: `drawn_decides` in `resolved()`'s `-width`
// branch zeroed every width whose style counterpart was `none`, `hidden` or
// undeclared, and `column-rule-width` was not in the table of property rules,
// so a negative length, a percentage and a unitless zero were kept as they
// were written. Both are changed: a border is now the only width the drawn
// style decides, and a column rule's width takes the outline's grammar.
TEST(a_column_rules_width_is_not_zeroed_by_a_style_nobody_drew) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;

    struct Case {
        const char* id;
        const char* property;
        const char* declarations;
        const char* expected;
    };
    const Case cases[] = {
        // A rule nobody draws: no style at all, `none`, `hidden`, and an
        // `!important` on both sides. The width is kept, rounded down to a
        // whole pixel and never less than one.
        {"u7", "column-rule-width", "column-rule-width: 7px", "7px"},
        {"u74", "column-rule-width", "column-rule-width: 7.4px", "7px"},
        {"u04", "column-rule-width", "column-rule-width: 0.4px", "1px"},
        {"uthin", "column-rule-width", "column-rule-width: thin", "1px"},
        {"umed", "column-rule-width", "column-rule-width: medium", "3px"},
        {"uthick", "column-rule-width", "column-rule-width: thick", "5px"},
        {"uzero", "column-rule-width", "column-rule-width: 0", "0px"},
        {"unone", "column-rule-width", "column-rule-width: 7px; column-rule-style: none", "7px"},
        {"uhidden", "column-rule-width", "column-rule-width: 7px; column-rule-style: hidden", "7px"},
        {"uimp", "column-rule-width", "column-rule-style: none !important; column-rule-width: 7px !important", "7px"},
        // A rule that is drawn, beside them: the same rounding.
        {"d7", "column-rule-width", "column-rule-style: solid; column-rule-width: 7px", "7px"},
        {"d74", "column-rule-width", "column-rule-style: solid; column-rule-width: 7.4px", "7px"},
        {"d04", "column-rule-width", "column-rule-style: solid; column-rule-width: 0.4px", "1px"},
        {"ddouble", "column-rule-width", "column-rule-style: double; column-rule-width: 7px", "7px"},
        {"ddotted", "column-rule-width", "column-rule-style: dotted; column-rule-width: 7px", "7px"},
        // What the grammar does not take is no declaration at all, and both
        // references resolve the initial `medium` to `3px`.
        {"rneg", "column-rule-width", "column-rule-width: -1px", "3px"},
        {"rpct", "column-rule-width", "column-rule-width: 50%", "3px"},
        {"rtwo", "column-rule-width", "column-rule-width: 7px 9px", "3px"},
        {"rnum", "column-rule-width", "column-rule-width: 7", "3px"},
        {"rbogus", "column-rule-width", "column-rule-width: bogus", "3px"},
        {"rnone", "column-rule-width", "color: red", "3px"},
        // The two properties that share the branch: a border's width is still
        // zeroed by a style nobody draws, an outline's is still not.
        {"b7", "border-top-width", "border-top-width: 7px", "0px"},
        {"bh", "border-top-width", "border-top-style: hidden; border-top-width: 7px", "0px"},
        {"b74", "border-top-width", "border-top-style: solid; border-top-width: 7.4px", "7px"},
        {"b04", "border-top-width", "border-top-style: solid; border-top-width: 0.4px", "1px"},
        {"bneg", "border-top-width", "border-top-style: solid; border-top-width: -1px", "3px"},
        {"o7", "outline-width", "outline-width: 7px", "7px"},
        {"o74", "outline-width", "outline-width: 7.4px", "7px"},
        {"o04", "outline-width", "outline-width: 0.4px", "1px"},
        {"o0", "outline-width", "outline-width: 0", "0px"},
    };

    std::string html = "<!DOCTYPE html><html><head><title>790</title><style>";
    for (const Case& c : cases) html += std::string("#") + c.id + "{" + c.declarations + "}";
    html += "</style></head><body>";
    for (const Case& c : cases) html += std::string("<div id=") + c.id + "></div>";
    html += "<div id=q></div></body></html>";
    js.load_page(html);
    js.notify_document_loaded();
    auto cs = [&](const char* id, const char* property) {
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id + "')).getPropertyValue('" +
                       property + "')")
            .to_string();
    };

    for (const Case& c : cases) assert(cs(c.id, c.property) == c.expected);
    // The styles are what was written, so the page is the one that was measured.
    assert(cs("u7", "column-rule-style") == "none" && cs("d7", "column-rule-style") == "solid" &&
           cs("uhidden", "column-rule-style") == "hidden");

    // `el.style` takes what an outline's width takes: a negative length, a
    // percentage, two values and a word that is not a width are refused and
    // leave nothing; a unitless zero is `0px` and `1e2px` is `100px`.
    const std::string set = js.eval(R"JS(
        (function () {
            var q = document.getElementById('q'), out = [];
            var values = ['7px', '0', '-1px', '50%', 'thin', 'bogus', '7.4px', '1e2px', '7px 9px'];
            for (var i = 0; i < values.length; i++) {
                q.style.cssText = '';
                q.style.columnRuleWidth = values[i];
                out.push(q.style.columnRuleWidth);
            }
            q.style.cssText = '';
            q.style.setProperty('column-rule-width', '-1px', 'important');
            out.push(q.style.getPropertyValue('column-rule-width'));
            q.style.cssText = '';
            q.style.columnRuleWidth = '7px';
            out.push(getComputedStyle(q).getPropertyValue('column-rule-width'));
            return out.join('|');
        })()
    )JS")
                               .to_string();
    assert(set == "7px|0px|||thin||7.4px|100px|||7px");
}
