// Phase 865, finding 865: a function left open at the end of a declaration
// list was refused, so `style='color: rgb(1,2,3'` read back as no declaration
// at all where jsdom 31's cssstyle and Chromium 158 both read the rgb() it is
// — CSS Syntax 3 §4.3.9 closes a function at the end of the input and keeps
// what it holds (finding 847's cause 4: 44 answers on 10 of the declaration
// differential's 200 cases, every one of them `color: rgb(1,2,3`).
//
// The consumer is Color.cpp's parse_func_call: it refused any text whose
// final character was not `)`. It now accepts a function whose `(` is never
// closed, taking everything after the `(` as the argument list, exactly as if
// the missing `)` were written — junk after a `)` that does close the function
// is still refused. The other paths through a declaration list already agree
// with both references and are held here so they stay that way: `width: min(`
// and `width: calc(` are dropped (a width is not a function this engine
// parses), `background: url(` becomes `url("")`, and `color: var(`, `min(`,
// `clamp(` with a missing argument are refused as colors.
//
// Every expected value below was read from both references through the
// declaration differential's own runners (tools/selectors/diff_selectors.py's
// run_jsdom and run_chromium, the same jsdom 31.0.0 and Chromium 158.0.0 the
// lane grades with), and they agreed on all of them.
TEST(a_function_left_open_at_the_end_of_a_declaration_list_is_closed) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>865</title></head><body>"
        "<div id=rgb style='color: rgb(1,2,3'></div>"
        "<div id=ok style='color: rgb(1, 2, 3)'></div>"
        "<div id=hsl style='color: hsl(0, 100%, 50%'></div>"
        "<div id=mn style='color: min(1, 2)'></div>"
        "<div id=vr style='color: var('></div>"
        "<div id=cl style='color: clamp('></div>"
        "<div id=wmin style='width: min('></div>"
        "<div id=wcalc style='width: calc('></div>"
        "<div id=url style='background: url('></div>"
        "</body></html>");
    js.notify_document_loaded();
    auto read = [&](const char* id, const std::string& expr) {
        return js.eval(std::string("((function () { var s = document.getElementById('") + id +
                       "').style; return String(" + expr + "); })())")
            .to_string();
    };

    // ---- the defect: the function the list ends inside is closed there ----
    //
    // jsdom 31 and Chromium 158 both answer these four for `color: rgb(1,2,3`,
    // and Phase 865's fix made the engine's four answers the same.
    {
        assert(read("rgb", "s.cssText") == "color: rgb(1, 2, 3);");
        assert(read("rgb", "s.length") == "1");
        assert(read("rgb", "s.getPropertyValue('color')") == "rgb(1, 2, 3)");
        assert(read("rgb", "getComputedStyle(document.getElementById('rgb')).getPropertyValue('color')") ==
               "rgb(1, 2, 3)");
        // The control: a list that was always balanced reads the same four.
        assert(read("ok", "s.cssText") == "color: rgb(1, 2, 3);");
        assert(read("ok", "s.length") == "1");
        assert(read("ok", "s.getPropertyValue('color')") == "rgb(1, 2, 3)");
        assert(read("ok", "getComputedStyle(document.getElementById('ok')).getPropertyValue('color')") ==
               "rgb(1, 2, 3)");
        // Another function left open, and a value it computes to: both
        // references answer `color: rgb(255, 0, 0)` for `hsl(0, 100%, 50%`.
        assert(read("hsl", "s.cssText") == "color: rgb(255, 0, 0);");
        assert(read("hsl", "s.length") == "1");
        assert(read("hsl", "s.getPropertyValue('color')") == "rgb(255, 0, 0)");
        assert(read("hsl", "getComputedStyle(document.getElementById('hsl')).getPropertyValue('color')") ==
               "rgb(255, 0, 0)");
    }

    // ---- closed at EOF is not closed with the wrong arguments -------------
    //
    // `min(`, `var(` and `clamp(` arrive at the color parser as colors now
    // too, and are refused: none of the three is a color function, so all
    // three references answer no declaration and a black computed color. The
    // row that named them asked for this probe before they were claimed.
    {
        for (const char* id : {"mn", "vr", "cl"}) {
            assert(read(id, "s.cssText") == "");
            assert(read(id, "s.length") == "0");
            assert(read(id, "s.getPropertyValue('color')") == "");
            assert(read(id, std::string("getComputedStyle(document.getElementById('") + id +
                                 "')).getPropertyValue('color')") ==
                   "rgb(0, 0, 0)");
        }
    }

    // ---- the other ends of a list already agreed, and must stay so --------
    //
    // A width that ends inside `min(` or `calc(` is dropped by all three
    // (only the computed width differs between the references, so the lane
    // does not grade it and neither does this suite). A background that ends
    // inside `url(` is the empty url both references serialise; their
    // shorthand lengths differ from each other, so length is not pinned.
    {
        assert(read("wmin", "s.cssText") == "");
        assert(read("wmin", "s.length") == "0");
        assert(read("wcalc", "s.cssText") == "");
        assert(read("wcalc", "s.length") == "0");
        assert(read("url", "s.cssText") == "background: url(\"\");");
        assert(read("url", "s.getPropertyValue('background')") == "url(\"\")");
    }
}
