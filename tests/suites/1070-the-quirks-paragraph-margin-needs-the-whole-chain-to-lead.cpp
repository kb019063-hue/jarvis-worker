// Phase 1070: the landing session's return (7760261896) asks for a suite
// case -- "the default margin is ignored only where every box from the
// paragraph to the body leads its parent".
//
// In a quirks document a paragraph's *default* top margin is dropped where it
// would collapse with the body's top edge. Reaching the body's top means the
// whole chain leads: in `<div>before</div><div><p>x</p></div>` the second div
// is not the first thing in the body, so the margin stays and Chromium 158
// puts the paragraph at 44 -- 8 of body, 20 of the line before, 16 kept.
// Where every box leads it is still dropped: the paragraph stands at the
// body's own 8.
//
// Every expected value is Chromium 158's, on the page style the `dq` probe
// carries.
TEST(the_quirks_paragraph_margin_needs_the_whole_chain_to_lead) {
    using namespace litebird;
    // The chain does not reach the body: the margin is kept.
    {
        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(
            <style>body { font: 16px/20px monospace; width: 400px }</style>
            <div>before</div>
            <div><p id="pin">x</p></div>
            <div id="after">after</div>
        )HTML");
        JsInterpreter& js = page.js;
        auto top = [&js](const char* id) {
            return js.eval("Math.round(document.getElementById('" + std::string(id) +
                           "').getBoundingClientRect().top * 100) / 100")
                .to_string();
        };
        assert(top("pin") == "44");
        assert(top("after") == "80");
    }
    // Every box from the paragraph to the body leads its parent: dropped.
    {
        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(
            <style>body { font: 16px/20px monospace; width: 400px }</style>
            <div><p id="pin">x</p></div>
        )HTML");
        JsInterpreter& js = page.js;
        assert(js.eval("Math.round(document.getElementById('pin')"
                       ".getBoundingClientRect().top * 100) / 100")
                   .to_string() == "8");
    }
    // And the paragraph first in the body itself, the case the quirk is
    // named for.
    {
        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(
            <style>body { font: 16px/20px monospace; width: 400px }</style>
            <p id="pin">x</p>
        )HTML");
        JsInterpreter& js = page.js;
        assert(js.eval("Math.round(document.getElementById('pin')"
                       ".getBoundingClientRect().top * 100) / 100")
                   .to_string() == "8");
    }
    // The four neighbours the return of fd7220e9 loses its block-after lines
    // on: a `ul`, `ol`, `pre` or `blockquote` first in the quirks body drops
    // its default one-em top margin the same way, so the list stands at the
    // body's 8 and what follows at the browser's 80 (Chromium 158, dq and
    // pm).
    {
        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(
            <style>body { font: 16px/20px monospace; width: 400px }</style>
            <ul id="pin"><li>x</li></ul>
            <p>y</p>
            <div id="after">after</div>
        )HTML");
        JsInterpreter& js = page.js;
        auto top = [&js](const char* id) {
            return js.eval("Math.round(document.getElementById('" + std::string(id) +
                           "').getBoundingClientRect().top * 100) / 100")
                .to_string();
        };
        assert(top("pin") == "8");
        assert(top("after") == "80");
    }
    {
        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(
            <style>body { font: 16px/20px monospace; width: 400px }</style>
            <blockquote id="pin">q</blockquote>
            <p>y</p>
            <div id="after">after</div>
        )HTML");
        JsInterpreter& js = page.js;
        auto top = [&js](const char* id) {
            return js.eval("Math.round(document.getElementById('" + std::string(id) +
                           "').getBoundingClientRect().top * 100) / 100")
                .to_string();
        };
        assert(top("pin") == "8");
        assert(top("after") == "80");
    }
}
