// Phase 1129, finding 1129: a generated box with no text in it that is
// absolutely positioned or floated had no box unless its `display` was
// `block`. `resolve_style` blockifies an element once its cascade is over
// (CSS 2.1 section 9.7, CSS Display 3 section 2.7); `resolve_pseudo_element`
// returned the style as the declarations left it, so a `::before` or
// `::after` with `position: absolute`, `position: fixed` or `float` stayed
// `inline`, and an inline box with no text in it is not generated outside a
// flex or grid container. `getComputedStyle(el, '::before').display` already
// answered `block` for such a box; the style the layout generated it from
// said `inline`.
//
// Now `resolve_pseudo_element` blockifies an out-of-flow or floated `inline`
// or `inline-block` generated box as `resolve_style` does, and `generated_box`
// takes its block branch: the box is generated with no text in it, and a
// generated box with text in it is a block box of its own instead of a run
// of its host's line.
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 15 December 2026 at 800x600. Every
// rectangle below is the browser's. Each of the 37 pages holds one host, a
// 200x90 box at (6, 6) with seven words of transparent text, and one
// generated box or none; on every page the head's picture is the browser's
// pixel for pixel (a pixel differs when a channel differs by more than 24).
// `main` differs on 24 of them: 960 pixels on 21, where a 40x24 box is
// missing; 180 where a positioned box with text in it is a run of its host's
// line; 1536 and 720 for the box with a border and the box sized in
// percentages.
//
// Still open, and not asserted here: an out-of-flow generated box with no
// offsets in a host that has text stands at the host's content origin, where
// every absolutely positioned box with no offsets inside an inline
// formatting context stands in this engine -- a real element beside it does
// the same, and a generated box with `display: block` did so on `main` too;
// a generated box on an inline host is a block box inside an inline box,
// which this engine lays out at no size.
// (docs/tasks/873-an-absolutely-positioned-box-among-text.md,
// docs/tasks/990-a-float-inside-an-inline-box-is-not-laid-out.md)
TEST(a_generated_box_with_no_text_that_is_floated_or_positioned_has_a_box) {
    using namespace litebird;

    constexpr int kW = 800;
    constexpr int kH = 600;
    const Color page(1, 2, 3, 255);
    const Color red(255, 0, 0, 255);
    const Color blue(0, 0, 255, 255);

    auto render = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}" + css +
                                     "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(page);
        bmp.render(list);
        return bmp;
    };
    // The box of the element with id `h`.
    auto host_box = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}" + css +
                                     "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        const std::shared_ptr<Element> element = doc->get_element_by_id("h");
        assert(element);
        std::shared_ptr<LayoutBox> found;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk = [&](const std::shared_ptr<LayoutBox>& box) {
            if (box->node.get() == element.get()) found = box;
            for (const auto& child : box->children) walk(child);
        };
        walk(root);
        assert(found);
        return found;
    };
    auto is_red = [&](const Color& c) { return c.r > 200 && c.g < 80 && c.b < 80; };
    auto is_dark = [&](const Color& c) { return std::max({c.r, c.g, c.b}) < 90 && !(c == page); };
    // The red of the page is the rectangle (x, y, w, h) and nothing else.
    auto only_red = [&](const BitmapRenderer& bmp, int x, int y, int w, int h) {
        int count = 0;
        for (int j = 0; j < kH; ++j)
            for (int i = 0; i < kW; ++i)
                if (is_red(bmp.get_pixel(i, j))) {
                    ++count;
                    if (i < x || i >= x + w || j < y || j >= y + h) return false;
                }
        return count == w * h;
    };
    auto no_red = [&](const BitmapRenderer& bmp) {
        for (int j = 0; j < kH; ++j)
            for (int i = 0; i < kW; ++i)
                if (is_red(bmp.get_pixel(i, j))) return false;
        return true;
    };
    // Some pixel of the rectangle (x, y, w, h) is the host's text, and none is.
    auto text_in = [&](const BitmapRenderer& bmp, int x, int y, int w, int h) {
        for (int j = y; j < y + h; ++j)
            for (int i = x; i < x + w; ++i)
                if (is_dark(bmp.get_pixel(i, j))) return true;
        return false;
    };
    auto rect_is = [&](const Rect& r, float x, float y, float w, float h) {
        return std::fabs(r.x - x) < 0.01f && std::fabs(r.y - y) < 0.01f && std::fabs(r.width - w) < 0.01f &&
               std::fabs(r.height - h) < 0.01f;
    };

    const std::string host =
        ".h{position:relative;margin:6px;width:200px;height:90px;background:rgb(230,230,230);"
        "color:transparent;font-family:monospace;font-size:16px;line-height:20px}";
    const std::string box = "width:40px;height:24px;background:rgb(255,0,0)";
    const std::string text = "<div class=h id=h>aaaa bbbb cccc dddd eeee ffff gggg</div>";
    const std::string empty = "<div class=h id=h></div>";
    const std::string with_i = "<div class=h id=h>aaaa bbbb cccc dddd eeee ffff gggg<i></i></div>";

    // One host a page, the generated box's rule, and the rectangle the
    // browser paints red. The host's content box is (6, 6) to (206, 96); its
    // two lines of text are 20px each, so an `::after` float stands on the
    // second line, at its top.
    struct Case {
        const char* name;
        std::string css;
        std::string body;
        int x, y, w, h;
    };
    const std::vector<Case> cases = {
        {"::before, absolute, left and top", ".h::before{content:\"\";position:absolute;left:6px;top:6px;", text, 12, 12, 40, 24},
        {"::before, absolute, right and bottom", ".h::before{content:\"\";position:absolute;right:6px;bottom:6px;", text, 160, 66, 40, 24},
        {"::before, absolute, left only", ".h::before{content:\"\";position:absolute;left:6px;", text, 12, 6, 40, 24},
        {"::before, absolute, margin", ".h::before{content:\"\";position:absolute;left:6px;top:6px;margin:4px;", text, 16, 16, 40, 24},
        {"::before, absolute, percentage size", ".h::before{content:\"\";position:absolute;left:10%;top:10%;width:20%;height:20%;background:rgb(255,0,0)}", text, 26, 15, 40, 18},
        {"::before, fixed, left and top", ".h::before{content:\"\";position:fixed;left:6px;top:6px;", text, 6, 6, 40, 24},
        {"::before, fixed, right and bottom", ".h::before{content:\"\";position:fixed;right:6px;bottom:6px;", text, 754, 570, 40, 24},
        {"::before, float left", ".h::before{content:\"\";float:left;", text, 6, 6, 40, 24},
        {"::before, float right", ".h::before{content:\"\";float:right;", text, 166, 6, 40, 24},
        {"::before, float left, margin", ".h::before{content:\"\";float:left;margin:4px;", text, 10, 10, 40, 24},
        {"::before, float left, clear both", ".h::before{content:\"\";float:left;clear:both;", text, 6, 6, 40, 24},
        {"::before, float left, percentage width", ".h::before{content:\"\";float:left;width:20%;height:24px;background:rgb(255,0,0)}", text, 6, 6, 40, 24},
        {"::before, float left, empty host", ".h::before{content:\"\";float:left;", empty, 6, 6, 40, 24},
        {"::after, absolute, left and top", ".h::after{content:\"\";position:absolute;left:6px;top:6px;", text, 12, 12, 40, 24},
        {"::after, absolute, right and top", ".h::after{content:\"\";position:absolute;right:6px;top:6px;", text, 160, 12, 40, 24},
        {"::after, absolute, right and bottom", ".h::after{content:\"\";position:absolute;right:6px;bottom:6px;", text, 160, 66, 40, 24},
        {"::after, float left", ".h::after{content:\"\";float:left;", text, 6, 26, 40, 24},
        {"::after, float right", ".h::after{content:\"\";float:right;", text, 166, 26, 40, 24},
        {"::after, float left, empty host", ".h::after{content:\"\";float:left;", empty, 6, 6, 40, 24},
        {"::before, inline-block, absolute", ".h::before{content:\"\";display:inline-block;position:absolute;left:6px;top:6px;", text, 12, 12, 40, 24},
        {"::before, inline-block, float left", ".h::before{content:\"\";display:inline-block;float:left;", text, 6, 6, 40, 24},
        {"::before, text, absolute", ".h::before{content:\"xxxx\";position:absolute;left:6px;top:6px;", text, 12, 12, 40, 24},
        {"::before, text, float left", ".h::before{content:\"xxxx\";float:left;", text, 6, 6, 40, 24},
        {"::after, text, float left", ".h::after{content:\"xxxx\";float:left;", text, 6, 26, 40, 24},
        {"::before, float left, empty flex host", ".h{display:flex}.h::before{content:\"\";float:left;", empty, 6, 6, 40, 24},
        {"::before, absolute, empty flex host", ".h{display:flex}.h::before{content:\"\";position:absolute;left:6px;top:6px;", empty, 12, 12, 40, 24},
        {"::before, float left, empty grid host", ".h{display:grid;grid-template-columns:60px 60px}.h::before{content:\"\";float:left;", empty, 6, 6, 40, 24},
        // The same box with `display: block`, which `main` already generated.
        {"::before, block, absolute", ".h::before{content:\"\";display:block;position:absolute;left:6px;top:6px;", text, 12, 12, 40, 24},
        {"::before, block, float left", ".h::before{content:\"\";display:block;float:left;", text, 6, 6, 40, 24},
        // In flow, where nothing is blockified.
        {"::before, inline-block, in flow", ".h::before{content:\"\";display:inline-block;", text, 6, 6, 40, 24},
        // A real element in the generated box's place.
        {"an element, absolute", ".h>i{position:absolute;left:6px;top:6px;", with_i, 12, 12, 40, 24},
        {"an element, float left", ".h>i{float:left;", with_i, 6, 26, 40, 24},
    };
    for (const Case& c : cases) {
        const BitmapRenderer bmp = render(host + c.css + box + "}", c.body);
        assert(only_red(bmp, c.x, c.y, c.w, c.h));
    }

    // A float with a padding and a border: the red is the padding box, 44x28
    // at (8, 8), inside a 2px blue border.
    {
        const BitmapRenderer bmp = render(
            host + ".h::before{content:\"\";float:left;padding:2px;border:2px solid rgb(0,0,255);" + box + "}", text);
        assert(only_red(bmp, 8, 8, 44, 28));
        for (int i = 6; i < 54; ++i) {
            assert(bmp.get_pixel(i, 6) == blue);
            assert(bmp.get_pixel(i, 37) == blue);
        }
        for (int j = 6; j < 38; ++j) {
            assert(bmp.get_pixel(6, j) == blue);
            assert(bmp.get_pixel(53, j) == blue);
        }
        assert(bmp.get_pixel(5, 6) != blue);
        assert(bmp.get_pixel(54, 6) != blue);
    }

    // The float moves the host's text: the first line of a `::before` float
    // begins to the right of it, and the second line of an `::after` float
    // does, the way a real float's does.
    {
        const std::string visible = ".h{color:rgb(0,0,0)}";
        const BitmapRenderer before = render(host + visible + ".h::before{content:\"\";float:left;" + box + "}", text);
        assert(!text_in(before, 6, 6, 40, 20));
        assert(text_in(before, 46, 6, 160, 20));
        assert(!text_in(before, 6, 66, 200, 30));
        const BitmapRenderer after = render(host + visible + ".h::after{content:\"\";float:left;" + box + "}", text);
        assert(text_in(after, 6, 6, 200, 20));
        assert(!text_in(after, 6, 26, 40, 20));
        assert(text_in(after, 46, 26, 160, 20));
        assert(!text_in(after, 6, 50, 200, 46));
    }

    // No box at all, as on `main` and in the browser: `content: normal` and
    // `content: none` generate no pseudo-element, and an inline box with no
    // text in it is not generated.
    {
        assert(no_red(render(host + ".h::before{content:normal;float:left;" + box + "}", text)));
        assert(no_red(render(host + ".h::before{content:none;position:absolute;left:6px;top:6px;" + box + "}", text)));
        assert(no_red(render(host + ".h::before{content:\"\";" + box + "}", text)));
        assert(no_red(render(host + ".h::after{content:\"\";" + box + "}", text)));
    }

    // The layout tree: the generated box is a block box with no node, where
    // the browser paints it.
    {
        const std::shared_ptr<LayoutBox> positioned =
            host_box(host + ".h::before{content:\"\";position:absolute;left:6px;top:6px;" + box + "}", text);
        assert(positioned->children.size() == 2);
        const std::shared_ptr<LayoutBox>& box_before = positioned->children[0];
        assert(box_before->box_type == BoxType::BlockNode);
        assert(!box_before->node);
        assert(box_before->style->display == Display::Block);
        assert(box_before->style->position == Position::Absolute);
        assert(rect_is(box_before->dimensions.border_box(), 12, 12, 40, 24));
        assert(box_before->children.empty());

        const std::shared_ptr<LayoutBox> floated =
            host_box(host + ".h::before{content:\"\";float:left;" + box + "}", text);
        assert(floated->children.size() == 2);
        const std::shared_ptr<LayoutBox>& float_before = floated->children[0];
        assert(float_before->box_type == BoxType::BlockNode);
        assert(!float_before->node);
        assert(float_before->style->display == Display::Block);
        assert(float_before->style->float_type == FloatType::Left);
        assert(rect_is(float_before->dimensions.border_box(), 6, 6, 40, 24));

        const std::shared_ptr<LayoutBox> after =
            host_box(host + ".h::after{content:\"\";float:left;" + box + "}", text);
        assert(after->children.size() == 2);
        const std::shared_ptr<LayoutBox>& float_after = after->children.back();
        assert(float_after->box_type == BoxType::BlockNode);
        assert(!float_after->node);
        assert(rect_is(float_after->dimensions.border_box(), 6, 26, 40, 24));

        // With text in it the box is a block box of its own and the text is
        // a text node inside it, not a run of the host's line.
        const std::shared_ptr<LayoutBox> with_text =
            host_box(host + ".h::before{content:\"xxxx\";position:absolute;left:6px;top:6px;" + box + "}", text);
        assert(with_text->children.size() == 2);
        const std::shared_ptr<LayoutBox>& text_before = with_text->children[0];
        assert(text_before->box_type == BoxType::BlockNode);
        assert(rect_is(text_before->dimensions.border_box(), 12, 12, 40, 24));
        assert(text_before->children.size() == 1);
        assert(text_before->children[0]->box_type == BoxType::TextNode);
        assert(text_before->children[0]->text == "xxxx");

        // `content: normal` generates nothing: the host holds its text alone.
        const std::shared_ptr<LayoutBox> normal =
            host_box(host + ".h::before{content:normal;float:left;" + box + "}", text);
        assert(normal->children.size() == 1);
        assert(normal->children[0]->box_type == BoxType::TextNode);
    }

    // The computed `display` of the generated box, as the layout is given it.
    auto display_of = [&](const std::string& css, int which) {
        auto doc = HtmlParser::parse("<!doctype html><style>" + css + "</style><div id=h></div>");
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        const std::shared_ptr<Element> element = doc->get_element_by_id("h");
        assert(element);
        const ComputedStyle base = resolver.resolve_style(element, nullptr);
        return resolver.resolve_pseudo_element(element, which, base).display;
    };
    const std::string before = "#h::before{content:\"\";";
    const std::string after = "#h::after{content:\"\";";
    // Out of flow or floated: `inline` and `inline-block` compute to `block`.
    assert(display_of(before + "position:absolute;left:0;top:0}", 1) == Display::Block);
    assert(display_of(before + "position:fixed;left:0;top:0}", 1) == Display::Block);
    assert(display_of(before + "float:left}", 1) == Display::Block);
    assert(display_of(before + "float:right}", 1) == Display::Block);
    assert(display_of(before + "display:inline;float:left}", 1) == Display::Block);
    assert(display_of(before + "display:inline-block;float:left}", 1) == Display::Block);
    assert(display_of(before + "display:inline-block;position:absolute;left:0;top:0}", 1) == Display::Block);
    assert(display_of(after + "float:left}", 2) == Display::Block);
    assert(display_of(after + "position:absolute;left:0;top:0}", 2) == Display::Block);
    // Every other `display` is left as the cascade left it.
    assert(display_of(before + "display:block;float:left}", 1) == Display::Block);
    assert(display_of(before + "display:table;float:left}", 1) == Display::Table);
    assert(display_of(before + "display:flex;position:absolute;left:0;top:0}", 1) == Display::Flex);
    assert(display_of(before + "display:grid;float:left}", 1) == Display::Grid);
    assert(display_of(before + "display:none;float:left}", 1) == Display::None);
    // In flow: nothing is blockified.
    assert(display_of(before + "}", 1) == Display::Inline);
    assert(display_of(before + "float:none;position:static}", 1) == Display::Inline);
    assert(display_of(before + "display:inline-block}", 1) == Display::InlineBlock);
    assert(display_of(after + "}", 2) == Display::Inline);
}
