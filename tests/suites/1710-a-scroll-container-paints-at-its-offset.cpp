// Phase 1710, finding 1710: a scroll container's `scrollTop` moved what it
// answered (`getBoundingClientRect`, Phase 1355) and what it could scroll
// (Phase 1295), and nothing it painted. The display list drew a box's contents
// where the flow put them, whatever offset the box had been given, so a page
// scrolled by a script showed its first screenful again.
//
// CSSOM View §7 moves the contents and not the box: the border and the
// background stay on the port, the clip that wraps the contents stays on the
// port, and what the box holds is painted up and to the left by the offset. An
// absolutely positioned descendant whose containing block is outside the box
// does not move with it (CSS 2.1 §10.1); a positioned box is the containing
// block of its own absolute descendants, which do.
//
// The pixels below are the ones Chromium 158 paints for the same page with the
// offset set by script (`element.scrollTop = 20`), measured on 31 December 2026
// with HeadlessChrome 158.0.8127.0. The page is four 40x20 blocks in a 40x40
// port with a 2px border, so every number is geometry and not a font's.
TEST(a_scroll_container_paints_its_contents_at_its_offset) {
    using namespace litebird;

    constexpr int kW = 80;
    constexpr int kH = 80;
    const Color page(1, 2, 3, 255);
    const Color red(255, 0, 0, 255);
    const Color green(0, 128, 0, 255);
    const Color blue(0, 0, 255, 255);
    const Color yellow(255, 255, 0, 255);
    const Color magenta(255, 0, 255, 255);
    const Color ink(9, 9, 9, 255);

    // Parses `body`, sets the offset of the element `id` (if any) and paints.
    auto render = [&](const std::string& css, const std::string& body, const std::string& id, float top) {
        auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}" + css +
                                     "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, static_cast<float>(kW),
                                                                static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        if (!id.empty()) {
            auto element = doc->get_element_by_id(id);
            assert(element);
            element->set_scroll_top(top);
        }
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(page);
        bmp.render(list);
        return bmp;
    };
    // The four blocks: red 0-20, green 20-40, blue 40-60, yellow 60-80 of the content.
    const std::string blocks =
        "<div id=s><div style='height:20px;background:rgb(255,0,0)'></div>"
        "<div style='height:20px;background:rgb(0,128,0)'></div>"
        "<div style='height:20px;background:rgb(0,0,255)'></div>"
        "<div style='height:20px;background:rgb(255,255,0)'></div></div>";
    // The port: a 40x40 box at (10,10) with a 2px border, so its padding box is
    // (12,12)-(52,52), and the content's y is the screen's y minus 12, less the offset.
    const std::string box = "#s{margin:10px;width:40px;height:40px;border:2px solid rgb(9,9,9);overflow:hidden}";
    auto any = [&](const BitmapRenderer& bmp, int x, int y, int w, int h, const Color& c) {
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i)
                if (bmp.get_pixel(x + i, y + j) == c) return true;
        return false;
    };

    // Without an offset the port shows the top of the content, as before.
    {
        const BitmapRenderer bmp = render(box, blocks, "", 0.0f);
        assert(bmp.get_pixel(14, 20) == red);
        assert(bmp.get_pixel(14, 40) == green);
    }

    // scrollTop 20: the port shows content 20-60, so green fills its top
    // half and blue its bottom half, and nothing of the red block is painted.
    {
        const BitmapRenderer bmp = render(box, blocks, "s", 20.0f);
        assert(bmp.get_pixel(14, 12) == green);
        assert(bmp.get_pixel(14, 31) == green);
        assert(bmp.get_pixel(14, 32) == blue);
        assert(bmp.get_pixel(14, 51) == blue);
        assert(!any(bmp, 12, 12, 40, 40, red));
        assert(!any(bmp, 12, 12, 40, 40, yellow));
        // The border is the box's, and stays on the port (CSS 2.1 11.1.1).
        assert(bmp.get_pixel(20, 10) == ink);
        assert(bmp.get_pixel(20, 11) == ink);
        assert(bmp.get_pixel(20, 52) == ink);
        assert(bmp.get_pixel(10, 20) == ink);
        assert(bmp.get_pixel(9, 20) == page);
        assert(bmp.get_pixel(20, 54) == page);
    }

    // The same box, `overflow: auto`, scrolls the same way.
    {
        const BitmapRenderer bmp = render("#s{margin:10px;width:40px;height:40px;border:2px solid rgb(9,9,9);overflow:auto}",
                                          blocks, "s", 20.0f);
        assert(bmp.get_pixel(14, 12) == green);
        assert(bmp.get_pixel(14, 51) == blue);
    }

    // `overflow: visible` is not a scroll container: an offset written to it
    // paints nothing, and the content is where the flow put it, past the port.
    {
        const BitmapRenderer bmp =
            render("#s{margin:10px;width:40px;height:40px;border:2px solid rgb(9,9,9);overflow:visible}", blocks,
                   "s", 20.0f);
        assert(bmp.get_pixel(14, 12) == red);
        assert(bmp.get_pixel(14, 75) == yellow);
    }

    // An absolutely positioned child of a box that is not positioned has the
    // page as its containing block, so the offset does not move it: it stays at
    // its own top (40), while the flow beneath it scrolls to 20.
    {
        const std::string body = "<div id=s><div style='height:80px'></div>"
                                 "<div style='position:absolute;left:14px;top:40px;width:5px;height:5px;"
                                 "background:rgb(255,0,255)'></div></div>";
        const BitmapRenderer bmp = render(box, body, "s", 20.0f);
        assert(bmp.get_pixel(14, 40) == magenta);
        assert(bmp.get_pixel(14, 44) == magenta);
        assert(bmp.get_pixel(14, 20) != magenta);
        assert(bmp.get_pixel(14, 45) != magenta);
    }

    // The same child in a box that is positioned is the box's own, so it
    // scrolls with it. Its left and top are measured from the box's padding
    // edge, (12,12), so it is at x 26 and, scrolled up by 20, at y 32.
    {
        const std::string body = "<div id=s><div style='height:80px'></div>"
                                 "<div style='position:absolute;left:14px;top:40px;width:5px;height:5px;"
                                 "background:rgb(255,0,255)'></div></div>";
        const BitmapRenderer bmp =
            render(box + "#s{position:relative}", body, "s", 20.0f);
        assert(bmp.get_pixel(28, 32) == magenta);
        assert(bmp.get_pixel(28, 36) == magenta);
        assert(bmp.get_pixel(28, 40) != magenta);
        assert(bmp.get_pixel(14, 32) != magenta);
    }
}
