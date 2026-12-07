// Phase 888, finding 888: an empty custom property is a value. Both
// references read `style="--x: "` back as the declaration `--x: ;` — CSS
// Variables 1 §2 allows any token sequence as a custom property's value,
// including none — and this engine dropped it: no declaration, `length` 0.
// It was twenty answers of Phase 847's declaration differential (cause 7),
// and the same text written through `cssText` dropped the same way.
//
// Two gates held it out: the declaration splitter refused any empty value
// before it looked at the name, and `normalize_value` answered false to an
// empty value before the custom-property branch could take it. A custom
// property now passes both, and every other property still meets the empty
// check where it did.
//
// Every expected value below was read from both references through the
// declaration differential's own runners (tools/selectors/diff_selectors.py's
// run_jsdom and run_chromium, the same jsdom 31.0.0 and Chromium 158.0.0 the
// lane grades with) and they agree — with one shape noted at the assertion:
// jsdom's raw `getPropertyValue('--x')` for the empty value is a single
// space, Chromium's is the empty string, and the lane strips each answer's
// line before comparing, so the three read alike there; the spec's
// serialisation of an empty token sequence is the empty string, which is
// what Chromium and this engine answer raw.
TEST(an_empty_custom_property_is_a_value) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>888</title>"
        "<style>#sheet { --x: ; color: red }</style></head><body>"
        "<div id=attr style='--x: '></div>"
        "<div id=sheet>x</div>"
        "<div id=ctl style='--x:7px;--y:8px'></div>"
        "<div id=upper style='--X: 7px'></div>"
        "<div id=blank style='color: '></div>"
        "</body></html>");
    js.notify_document_loaded();
    auto read = [&](const char* id, const std::string& expr) {
        return js.eval(std::string("((function () { var s = document.getElementById('") + id +
                       "').style; return String(" + expr + "); })())")
            .to_string();
    };

    // ---- the defect: the empty value survives to the serialisation -------
    {
        assert(read("attr", "s.cssText") == "--x: ;");
        assert(read("attr", "s.length") == "1");
        assert(read("attr", "s.getPropertyValue('--x')") == "");
        assert(read("attr", "document.getElementById('attr').getAttribute('style')") == "--x: ");
        assert(js.eval("String(getComputedStyle(document.getElementById('attr')).getPropertyValue('--x'))")
                   .to_string() == "");
        // A sheet's rule holds it too, and writes it the same way.
        assert(js.eval("String(document.styleSheets[0].cssRules[0].cssText)").to_string() ==
               "#sheet { --x: ; color: red; }");
        // The sheet's declaration reaches the computed style of the element
        // it names, as the empty value it is.
        assert(js.eval("String(getComputedStyle(document.getElementById('sheet')).getPropertyValue('--x'))")
                   .to_string() == "");
        // The same text written by a script: cssText round-trips it.
        assert(js.eval("(function () { var d = document.createElement('div');"
                       "d.style.cssText = '--x: ';"
                       "return d.style.cssText + '|' + d.style.length + '|' +"
                       " d.style.getPropertyValue('--x') + '|' + d.getAttribute('style'); })()")
                   .to_string() == "--x: ;|1||--x: ;");
        // CSSOM §6.2.1: setProperty with the empty string removes — jsdom's
        // own implementation and Chromium both do, and this engine did
        // before the fix and still does.
        assert(js.eval("(function () { var d = document.createElement('div');"
                       "d.style.cssText = '--x: 7px'; d.style.setProperty('--x', '');"
                       "return d.style.cssText + '|' + d.style.length; })()")
                   .to_string() == "|0");
    }

    // ---- what must not move ---------------------------------------------
    {
        // Two customs without spaces, and an upper-case name: both agreed
        // before and keep agreeing (the row's own controls).
        assert(read("ctl", "s.cssText") == "--x: 7px; --y: 8px;");
        assert(read("ctl", "s.length") == "2");
        assert(read("upper", "s.cssText") == "--X: 7px;");
        assert(read("upper", "s.length") == "1");
        // An empty value is still invalid for every other property.
        assert(read("blank", "s.cssText") == "");
        assert(read("blank", "s.length") == "0");
    }
}
