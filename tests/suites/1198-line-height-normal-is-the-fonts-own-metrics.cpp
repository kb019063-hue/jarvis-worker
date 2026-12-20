// Phase 1198: the row of `docs/tasks/1070-an-open-dialog-is-one-pixel-
// taller-than-the-browser.md` -- `line-height: normal` was a flat 1.25em of
// the font size (20 for a 16px line, 125 for a 100px one) where Chromium
// draws the face's own metrics: its ascent, descent and line gap, each
// rounded to a whole pixel and added. On this machine's DejaVu Sans (1901,
// -483, 0 over 2048) that is 15 + 4 + 0 = 19 at 16px and 93 + 24 = 117 at
// 100px -- the rounding of each part, not of the sum, which would say 116.
// An open dialog is exactly the height of the lines in it, so it was one
// pixel taller here for the same reason: 25 with the browser now, 26 before.
//
// Every expected value is Chromium 158's, on the page style below.
TEST(line_height_normal_is_the_fonts_own_metrics) {
    using namespace litebird;
    // `normal` stated, `normal` initial, and a declared line-height that
    // must not move.
    {
        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(
            <style>
              body, div { margin: 0; padding: 0 }
              div { white-space: nowrap; font-family: sans-serif }
              #a, #b { line-height: normal }
            </style>
            <div id="a" style="font-size: 16px">Hg</div>
            <div id="b" style="font-size: 100px">Hg</div>
            <div id="c" style="font-size: 16px">Hg</div>
            <div id="d" style="font-size: 16px; line-height: 20px">Hg</div>
            <div id="e" style="font-size: 16px; line-height: 1.5">Hg</div>
        )HTML");
        JsInterpreter& js = page.js;
        auto top = [&js](const char* id) {
            return js.eval("Math.round(document.getElementById('" + std::string(id) +
                           "').getBoundingClientRect().height * 100) / 100")
                .to_string();
        };
        assert(top("a") == "19");   // line-height: normal, stated
        assert(top("b") == "117");  // the same at 100px, per-part rounding
        assert(top("c") == "19");   // initial is normal too
        assert(top("d") == "20");   // a declared length is untouched
        assert(top("e") == "24");   // a declared number is untouched
    }
    // The row's own case: an open dialog is exactly the height of the lines
    // in it, and with the face's metrics it is the browser's 25, not 26.
    {
        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(
            <style>
              body, dialog { margin: 0; padding: 0 }
              dialog { display: block; font-size: 16px; font-family: sans-serif;
                       line-height: normal }
            </style>
            <dialog open id="d">Hg</dialog>
        )HTML");
        JsInterpreter& js = page.js;
        assert(js.eval("Math.round(document.getElementById('d')"
                       ".getBoundingClientRect().height * 100) / 100")
                   .to_string() == "25");
    }
}
