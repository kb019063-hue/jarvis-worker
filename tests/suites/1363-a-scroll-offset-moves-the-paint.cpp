// Phase 1363, finding 1363: `scrollTop`/`scrollLeft` moved a box's descendants
// where the DOM asked them, and the paint did not follow. A scrolled container
// was painted as if it had never been scrolled, and the clip around it (which
// the engine has had since finding 156) therefore held the part of the page
// that had been scrolled *away* while the part that should show stayed below
// it — so a page that scrolled a box showed the wrong rows, and a page that
// scrolled and then read its own rects disagreed with itself.
//
// CSS Overflow 3 §2.2 puts the offset where the paint can see it: what a scroll
// container holds is translated by its offset, inside the clip that is its
// scrollport. Every number below was measured on the rendered bitmap of a page
// of sized `div`s (so nothing turns on a font), with the matching page read in
// Chromium 158.0.8127.0 on 23 December 2026 for the rects it states:
//
//   A 200x100 box at (20,20) with a 5px border holds, in the padding box that
//   is 25..125, 60 black rows, 140 white, then 200 black. Unscrolled its ink is
//   rows 25..84. At `scrollTop: 50` the black that is left is rows 25..34, and
//   at 150 the second block starts at row 75 and runs to the clip's last row,
//   124 — not one pixel below it.
//
//   `overflow: hidden` scrolls the same way. `overflow: visible` clips nothing:
//   the same page paints 25..84 and then 225..299, past the box's bottom edge.
//
//   A `padding: 10px` container clips at the padding box and starts its content
//   10px in: at `scrollTop: 30` its 60 black rows are 25..64 and its content is
//   at x 35..84.
//
//   Two scroll containers compose: 30 outside and 20 inside is 50.
//
//   A `position: fixed` box is placed against the viewport, so no ancestor's
//   scroll moves it — and its `getBoundingClientRect` does not move either,
//   which is the half of this that Phase 1355 could not answer (it counted
//   every ancestor's offset, so a fixed header slid away on `getBoundingClientRect`
//   while Chromium held it still).
TEST(a_scroll_offset_moves_the_paint) {
    using namespace litebird;

    struct Ink {
        int top{-1};
        int bottom{-1};
        int left{-1};
        int right{-1};
        bool empty() const { return top < 0; }
    };
    // The page each case is drawn on: a 200x100 box at (20,20), 5px of white
    // border (so the ink is the content's and nothing else's), holding 60 black
    // rows, 140 white and 200 black.
    auto page_for = [](const std::string& extra_style, const std::string& inner) {
        return "<!doctype html><html><body style=\"margin:0;background:#fff\">"
               "<div id=sc style=\"position:absolute;left:20px;top:20px;width:200px;height:100px;"
               "border:5px solid #fff;" + extra_style + "\">" + inner + "</div></body></html>";
    };
    const std::string striped =
        "<div style=\"height:60px;width:50px;background:#000\"></div>"
        "<div style=\"height:140px;width:50px;background:#fff\"></div>"
        "<div style=\"height:200px;width:50px;background:#000\"></div>";
    auto paint = [](const std::string& html, const char* scroll_id, float sx, float sy) {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 300.0f);
        auto root = LayoutTree::build(doc, resolver, 400.0f, 300.0f);
        if (scroll_id) {
            if (auto el = doc->get_element_by_id(scroll_id)) {
                el->set_scroll_left(sx);
                el->set_scroll_top(sy);
            }
        }
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(400, 300);
        bmp.render(list);
        return bmp;
    };
    // The rows that carry ink, as bands: `overflow: visible` paints two, and a
    // clip is a band that stops. A pixel is ink below 200 in red, which is
    // black, the black of a border and nothing of a white page.
    auto bands = [](const BitmapRenderer& bmp) {
        std::vector<Ink> out;
        Ink run;
        auto extent = [&](int y, Ink& into) {
            for (int x = 0; x < 400; ++x) {
                if (bmp.get_pixel(x, y).r < 200) {
                    if (into.left < 0 || x < into.left) into.left = x;
                    if (x > into.right) into.right = x;
                    if (into.top < 0) into.top = y;
                    into.bottom = y;
                }
            }
        };
        bool in_run = false;
        for (int y = 0; y < 300; ++y) {
            bool ink = false;
            for (int x = 0; x < 400 && !ink; ++x) ink = bmp.get_pixel(x, y).r < 200;
            if (ink && !in_run) { run = Ink{}; in_run = true; }
            if (ink) extent(y, run);
            if (!ink && in_run) { out.push_back(run); in_run = false; }
        }
        if (in_run) out.push_back(run);
        return out;
    };
    auto only_band = [&](const BitmapRenderer& bmp) {
        const auto found = bands(bmp);
        assert(found.size() == 1);
        return found.front();
    };

    // The offset moves the content, and the scrollport stops it.
    {
        const Ink home = only_band(paint(page_for("overflow:auto", striped), "sc", 0, 0));
        assert(home.top == 25 && home.bottom == 84 && home.left == 25 && home.right == 74);
        const Ink half = only_band(paint(page_for("overflow:auto", striped), "sc", 0, 50));
        assert(half.top == 25 && half.bottom == 34 && half.left == 25 && half.right == 74);
        const Ink deep = only_band(paint(page_for("overflow:auto", striped), "sc", 0, 150));
        // The second black block starts at content row 200: 25 + 200 - 150 = 75,
        // and the clip's last row is 124 -- the padding box is 25..125.
        assert(deep.top == 75 && deep.bottom == 124);
        const Ink across = only_band(paint(page_for("overflow:auto", striped), "sc", 25, 0));
        assert(across.top == 25 && across.bottom == 84);
        assert(across.left == 25 && across.right == 49);
    }

    // `overflow: hidden` is a scroll container too, and `overflow: visible` is
    // neither a scroll container nor a clip: its content is painted past the
    // box's own bottom.
    {
        const Ink hidden = only_band(paint(page_for("overflow:hidden", striped), "sc", 0, 40));
        assert(hidden.top == 25 && hidden.bottom == 44);
        const auto open = bands(paint(page_for("overflow:visible", striped), "sc", 0, 0));
        assert(open.size() == 2);
        assert(open[0].top == 25 && open[0].bottom == 84);
        assert(open[1].top == 225 && open[1].bottom == 299);
    }

    // The clip is the padding box, and the content starts inside the padding.
    {
        const Ink padded = only_band(paint(page_for("overflow:auto;padding:10px", striped), "sc", 0, 30));
        assert(padded.top == 25 && padded.bottom == 64);
        assert(padded.left == 35 && padded.right == 84);
    }

    // Two scroll containers compose: the pen is translated by both.
    {
        const std::string nested =
            "<!doctype html><html><body style=\"margin:0;background:#fff\">"
            "<div id=sc style=\"position:absolute;left:20px;top:20px;width:200px;height:100px;"
            "overflow:auto;border:5px solid #fff\">"
            "<div id=in style=\"height:80px;width:50px;overflow:auto\">" + striped + "</div></div></body></html>";
        auto doc = HtmlParser::parse(nested);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 300.0f);
        auto root = LayoutTree::build(doc, resolver, 400.0f, 300.0f);
        doc->get_element_by_id("sc")->set_scroll_top(30);
        doc->get_element_by_id("in")->set_scroll_top(20);
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(400, 300);
        bmp.render(list);
        const Ink band = only_band(bmp);
        // 60 black rows less the 50 they were scrolled by, from the padding box.
        assert(band.top == 25 && band.bottom == 34);
    }

    // A fixed box does not travel with the scroll, and neither does its rect.
    {
        const std::string pinned =
            "<!doctype html><html><body style=\"margin:0;background:#fff\">"
            "<div id=sc style=\"position:absolute;left:20px;top:20px;width:200px;height:100px;"
            "overflow:auto;border:5px solid #fff\">"
            "<div style=\"position:absolute;left:0;top:0;width:20px;height:20px;background:#000\"></div>"
            "<div style=\"position:fixed;left:150px;top:60px;width:20px;height:20px;background:#000\"></div>"
            "<div style=\"height:300px\"></div></div></body></html>";
        const Ink band = only_band(paint(pinned, "sc", 0, 40));
        assert(band.top == 60 && band.bottom == 79);
        assert(band.left == 150 && band.right == 169);
    }
    {
        // Chromium 158.0.8127.0, the same page: the container at (10,250) with
        // 5px of border, `scrollTop: 40`, and the fixed box at `left: 120px;
        // top: 260px` answers 260 -- not 220, which is where an ancestor's
        // scroll would put it.
        TestPage page;
        const std::string top = page.js.eval(R"JS(
            (function () {
                document.body.setAttribute('style', 'margin:0');
                var sc = document.createElement('div');
                sc.setAttribute('style', 'position:absolute;left:10px;top:250px;width:200px;' +
                                          'height:100px;overflow:auto;border:5px solid #fff');
                var fixed = document.createElement('div');
                fixed.setAttribute('style', 'position:fixed;left:120px;top:260px;width:20px;height:20px');
                var tall = document.createElement('div');
                tall.setAttribute('style', 'height:300px');
                sc.appendChild(fixed);
                sc.appendChild(tall);
                document.body.appendChild(sc);
                sc.scrollTop = 40;
                return String(fixed.getBoundingClientRect().top) + ' ' + String(sc.scrollTop);
            })()
        )JS").to_string();
        assert(top == "260 40");
    }
}
