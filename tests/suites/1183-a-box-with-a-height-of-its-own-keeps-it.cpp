// Phase 1183, finding 1183: a block formatting context grew to its lowest
// float whatever height its style gave it. CSS 2.1 §10.6.3 and §10.6.5: a box
// whose height is not `auto` is that high; §10.6.6 contains the floats inside
// it only so far as the height is auto. So `float: left; height: 10px`,
// `overflow: hidden; height: 10px` and `display: inline-block; height: 10px`
// around a 40x30 float are 10px high in Chromium 158 and were 30 here: the
// grow-to-the-lowest-float line in `LayoutBox::layout_block`
// (`src/layout/LayoutBox.cpp`) asked `establishes_bfc()` and not the height.
// Phase 1156 had narrowed it for an out-of-flow box only; this row's change is
// for every box.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 16 December 2026 at 800x600. Every number
// below is the browser's. `main` (`311889e`) answers 30 for the first four
// boxes of the table and 30 for `min-height: 10px`.
TEST(a_box_with_a_height_of_its_own_keeps_it) {
    using namespace litebird;

    // --- 1. The table of the row: each box 200px wide around a 40x30 float,
    // its height by `getBoundingClientRect()`.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        struct Case {
            const char* css;
            const char* expected;
        };
        const Case cases[] = {
            // A height of its own is the box's height; the float overflows.
            {"float:left;width:200px;height:10px", "10"},
            {"float:left;width:200px;height:10px", "10"},            // with a word after
            {"width:200px;height:10px;overflow:hidden", "10"},
            {"display:inline-block;width:200px;height:10px", "10"},
            // In flow, no block formatting context: the float is not held at
            // all, and the height was already 10.
            {"width:200px;height:10px", "10"},
            // `min-height` is a minimum, not a height: the box still grows.
            {"float:left;width:200px;min-height:10px", "30"},
            // The controls: an auto height grows to the lowest float.
            {"float:left;width:200px", "30"},
            {"width:200px;overflow:hidden", "30"},
            {"display:inline-block;width:200px", "30"},
            // A height taller than the float is that height.
            {"float:left;width:200px;height:40px", "40"},
            // `min-height` and `max-height` are applied after, and win.
            {"float:left;width:200px;height:10px;min-height:20px", "20"},
            {"float:left;width:200px;height:40px;max-height:20px", "20"},
            // `box-sizing: border-box`: the 10px is the border box.
            {"float:left;width:200px;height:10px;box-sizing:border-box;padding:5px", "10"},
            // A height of zero is a height of zero.
            {"float:left;width:200px;height:0", "0"},
            // An out-of-flow box keeps its height too (Phase 1156).
            {"position:absolute;left:10px;top:10px;width:200px;height:10px", "10"},
            // A float with `overflow: hidden` and a height of its own.
            {"float:left;width:200px;height:10px;overflow:hidden", "10"},
        };
        std::string body;
        for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const std::string n = std::to_string(i + 1);
            std::string css = cases[i].css;
            // The second case is the first with a word after the float.
            if (i == 1) {
                body += "<div id='o" + n + "' style='" + css + "'><div class='f'></div>word</div>";
            } else {
                body += "<div id='o" + n + "' style='" + css + "'><div class='f'></div></div>";
            }
            body += "<div style='clear:both'></div>";
        }
        js.load_page("<!doctype html><html><head><style>html,body{margin:0;padding:0}"
                     "body{font:16px/20px monospace}"
                     ".f{float:left;width:40px;height:30px}"
                     "</style></head><body>" + body + "</body></html>");
        js.notify_document_loaded();

        for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const std::string n = std::to_string(i + 1);
            const std::string got = js.eval(
                "(function(){var o=document.getElementById('o" + n + "').getBoundingClientRect();"
                "return String(Math.round(o.height*100)/100);})()").to_string();
            assert(got == cases[i].expected);
        }
    }

    // --- 2. The float is not contained: with `overflow: visible` it is painted
    // below the box's bottom edge, and with `overflow: hidden` it is clipped.
    {
        constexpr int kW = 400;
        constexpr int kH = 80;
        const Color page(1, 2, 3, 255);

        auto render = [&](const std::string& css) {
            auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}" + css +
                                         "</style><div class='w'><div class='b'><div class='f'></div></div></div>");
            StyleResolver resolver = DocumentStyles::build_resolver(
                *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
            auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
            assert(root);
            const DisplayList list = DisplayList::build(root);
            BitmapRenderer bmp(kW, kH);
            bmp.clear(page);
            bmp.render(list);
            return bmp;
        };
        auto red_rows = [&](const BitmapRenderer& bmp) {
            int first = -1, last = -1;
            for (int j = 0; j < kH; ++j) {
                bool any = false;
                for (int i = 0; i < kW; ++i) {
                    const Color c = bmp.get_pixel(i, j);
                    if (c.r > 200 && c.g < 80 && c.b < 80) any = true;
                }
                if (any) { if (first < 0) first = j; last = j; }
            }
            return std::pair<int, int>(first, last);
        };
        const std::string host = ".w{position:relative;width:400px;height:80px;font:16px/20px monospace}"
                                  ".b{width:200px;height:10px}.f{float:left;width:40px;height:30px;background:rgb(255,0,0)}";

        // `overflow: visible`: the float paints from 0 to 30, past the box's
        // 10px bottom edge.
        const BitmapRenderer visible = render(host);
        assert((red_rows(visible) == std::pair<int, int>(0, 29)));
        // `overflow: hidden`: the float is clipped to the box.
        const BitmapRenderer hidden = render(host + ".b{overflow:hidden}");
        assert((red_rows(hidden) == std::pair<int, int>(0, 9)));
        // The control: an auto height contains the float, so the box is 30 high
        // and the float is inside it either way.
        const BitmapRenderer auto_box = render(".w{position:relative;width:400px;height:80px;font:16px/20px monospace}"
                                               ".b{width:200px}.f{float:left;width:40px;height:30px;background:rgb(255,0,0)}");
        assert((red_rows(auto_box) == std::pair<int, int>(0, 29)));
    }
}
