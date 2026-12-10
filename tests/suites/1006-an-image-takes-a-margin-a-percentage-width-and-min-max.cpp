// Phase 1006, finding 1006: an `<img>` takes its margins, a percentage in its
// width is a share of the containing block and not a number of pixels, and
// `min-width`/`max-width` clamp the size it was given. The task file measured
// these rows in a 400px block with a 96px black PNG; this suite uses a 2x2
// black data URI and a 400px block, so every expectation is the standard's
// arithmetic written out by hand.
//
// The controls are the rows the task file already had right: the intrinsic size
// of an image nobody sized, and the painted `padding-left`/`border-left`.
TEST(an_image_takes_a_margin_a_percentage_width_and_its_min_and_max) {
    using namespace litebird;

    // A well-formed 4x4 opaque black PNG: four scanlines, each an uncompressed
    // filter byte and four RGBA pixels, so the intrinsic size is known and
    // small enough to paint into a corner.
    const std::string image =
        "data:image/png;base64,"
        "iVBORw0KGgoAAAANSUhEUgAAAAQAAAAECAYAAACp8Z5+AAAAEUlEQVR4nGNgYGD4j4ZJ"
        "FQAABloP8SzApEkAAAAASUVORK5CYII=";

    auto render_html = [&](const std::string& html, int w, int h) -> BitmapRenderer {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, static_cast<float>(w), static_cast<float>(h));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(w), static_cast<float>(h));
        assert(root);
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(w, h);
        bmp.clear(Color::white());
        bmp.render(list);
        return bmp;
    };

    auto box_of = [](const std::shared_ptr<LayoutBox>& root, const std::string& id) -> Rect {
        Rect found{};
        bool hit = false;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b || hit) return;
                if (b->node && b->node->is_element() &&
                    b->node->as_element()->get_attribute("id") == id) {
                    found = b->dimensions.border_box();
                    hit = true;
                    return;
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        return found;
    };

    auto page = [&](const std::string& body) {
        return "<!doctype html><body style=\"margin:0\">"
               "<div id=wrap style=\"width:400px\">" + body + "</div>";
    };

    struct Case {
        const char* what;
        std::string body;
        float left;    // relative to the 400px line's left edge
        float width;
        float height;
    };
    const Case cases[] = {
        // A margin on an inline image moves it and is not ink.
        {"margin-left:20px;width:20px;height:20px",
         "<img id=t src=\"" + image + "\" style=\"margin-left:20px;width:20px;height:20px\">",
         20, 20, 20},
        {"margin-left:-10px", "<img id=t src=\"" + image + "\" style=\"margin-left:-10px;width:20px;height:20px\">",
         -10, 20, 20},
        {"margin-left:-8px after two letters",
         "aa<img id=t src=\"" + image + "\" style=\"margin-left:-8px;width:20px;height:20px\">",
         -1, 20, 20},
        // 5% of 400px is 20.
        {"margin-left:5%", "<img id=t src=\"" + image + "\" style=\"margin-left:5%;width:20px;height:20px\">",
         20, 20, 20},
        // The same margin after two letters. A text node's own advance is what
        // `advance_of_two_letters` measures, below, rather than a number typed
        // from another machine's font.
        {"after two letters",
         "aa<img id=t src=\"" + image + "\" style=\"margin-left:20px;width:20px;height:20px\">",
         -1, 20, 20},
        // A block-level image takes the same margin.
        {"display:block and a margin",
         "<img id=t src=\"" + image + "\" style=\"display:block;margin-left:20px;width:20px;height:20px\">",
         20, 20, 20},
        // A percentage width is a share of the containing block.
        {"width:50%", "<img id=t src=\"" + image + "\" style=\"width:50%;height:20px\">", 0, 200, 20},
        {"display:block and width:50%",
         "<img id=t src=\"" + image + "\" style=\"display:block;width:50%;height:20px\">", 0, 200, 20},
        // A `calc()` keeps both halves (the share and the length).
        {"width:calc(100px + 25%)",
         "<img id=t src=\"" + image + "\" style=\"width:calc(100px + 25%);height:20px\">", 0, 200, 20},
        // The `width` attribute: a share when it carries one.
        {"the attribute width=\"50%\"",
         "<img id=t src=\"" + image + "\" width=\"50%\" style=\"height:20px\">", 0, 200, 20},
        {"the attribute width=\"100\"",
         "<img id=t src=\"" + image + "\" width=\"100\" style=\"height:20px\">", 0, 100, 20},
        // The constraints clamp the size the box was given.
        {"max-width:50% of 300px", "<img id=t src=\"" + image + "\" style=\"width:300px;max-width:50%;height:20px\">", 0, 200, 20},
        {"max-width:100px", "<img id=t src=\"" + image + "\" style=\"width:300px;max-width:100px;height:20px\">", 0, 100, 20},
        {"min-width:100px", "<img id=t src=\"" + image + "\" style=\"width:20px;min-width:100px;height:20px\">", 0, 100, 20},
        // The intrinsic size, which nobody declared.
        {"the intrinsic size", "<img id=t src=\"" + image + "\">", 0, 4, 4},
        // The comparison the task file already had right: a padding and a
        // border are painted, and they are part of the box.
        {"padding and border", "<img id=t src=\"" + image + "\" style=\"width:20px;height:20px;padding-left:20px;border-left:20px solid #000\">", 0, 60, 20},
    };

    // Two letters' advance, measured rather than written down: the font is the
    // build's, and a number from another machine's face is not evidence. The
    // measuring box declares no margin, so its content edge is where the
    // letters ended.
    const float two_letters = [&] {
        auto doc = HtmlParser::parse(page("aa<img id=t src=\"" + image + "\" width=1 height=1>"));
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        return box_of(root, "t").x - box_of(root, "wrap").x;
    }();

    std::string failures;
    for (const Case& c : cases) {
        const std::string html = page(c.body);
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const Rect wrap = box_of(root, "wrap");
        const Rect box = box_of(root, "t");
        const float left = box.x - wrap.x;
        const bool after_two = std::string(c.what) == "after two letters";
        const bool negative_after_two = std::string(c.what) == "margin-left:-8px after two letters";
        const float want_left = after_two ? two_letters + 20.0f
                               : negative_after_two ? two_letters - 8.0f : c.left;
        if (std::abs(left - want_left) > 0.02f || std::abs(box.width - c.width) > 0.02f ||
            std::abs(box.height - c.height) > 0.02f) {
            failures += std::string(c.what) + ": " + std::to_string(left) + ", " +
                        std::to_string(box.width) + " x " + std::to_string(box.height) +
                        " != " + std::to_string(want_left) + ", " + std::to_string(c.width) +
                        " x " + std::to_string(c.height) + "\n";
        }
    }

    // A `display: block` image is *blockified* (CSS 2.1 §9.2.1.1): it does not
    // join the line, it stands between two lines, and the marker after it starts
    // a line of its own that is as wide as the image. The row here is the one a
    // trial page found: a 10px marker, then the image, then another marker, all
    // in a 200px row whose line-height and font-size are 0.
    //
    // Chromium 158 answers, relative to the row: marker (0,0) 10x10,
    // image (5,15) 40x30, marker (0,50) 10x10.
    {
        const std::string html =
            "<!doctype html><body style=\"margin:0\">"
            "<div id=row style=\"position:relative;width:200px;height:90px;"
            "line-height:0;font-size:0\">"
            "<span id=a style=\"display:inline-block;width:10px;height:10px\"></span>"
            "<img id=t src=\"" + image + "\" style=\"width:40px;height:30px;"
            "padding:3px;border:2px solid black;box-sizing:border-box;margin:5px;"
            "display:block\">"
            "<span id=b style=\"display:inline-block;width:10px;height:10px\"></span>"
            "</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const Rect row = box_of(root, "row");
        const Rect a = box_of(root, "a");
        const Rect t = box_of(root, "t");
        const Rect b = box_of(root, "b");
        struct Want { const char* what; float x, y, w, h; };
        const Want wants[] = {
            {"the marker before", 0, 0, 10, 10},
            {"the block image", 5, 15, 40, 30},
            {"the marker after", 0, 50, 10, 10},
        };
        const Rect got[] = {a, t, b};
        for (size_t i = 0; i < 3; ++i) {
            const float x = got[i].x - row.x, y = got[i].y - row.y;
            if (std::abs(x - wants[i].x) > 0.02f || std::abs(y - wants[i].y) > 0.02f ||
                std::abs(got[i].width - wants[i].w) > 0.02f ||
                std::abs(got[i].height - wants[i].h) > 0.02f) {
                failures += std::string(wants[i].what) + ": (" + std::to_string(x) + "," +
                            std::to_string(y) + ") " + std::to_string(got[i].width) + "x" +
                            std::to_string(got[i].height) + " != (" +
                            std::to_string(wants[i].x) + "," + std::to_string(wants[i].y) +
                            ") " + std::to_string(wants[i].w) + "x" +
                            std::to_string(wants[i].h) + "\n";
            }
        }
    }

    // The painted test: a 20x20 black image 20px in from the left and top must
    // put its ink at (20,20)-(39,39) and nothing before x=20. Before this
    // phase the ink began at 0 and the margin was drawn as nothing at all.
    {
        const std::string html = page(
            "<img src=\"" + image + "\" style=\"margin-left:20px;margin-top:20px;width:20px;height:20px\">");
        BitmapRenderer bmp = render_html(html, 120, 80);
        int min_x = 1000, min_y = 1000, max_x = -1, max_y = -1;
        for (int y = 0; y < 80; ++y) {
            for (int x = 0; x < 120; ++x) {
                const Color p = bmp.get_pixel(x, y);
                if (p.r < 80 && p.g < 80 && p.b < 80) {
                    min_x = std::min(min_x, x);
                    min_y = std::min(min_y, y);
                    max_x = std::max(max_x, x);
                    max_y = std::max(max_y, y);
                }
            }
        }
        if (min_x != 20 || min_y != 20 || max_x != 39 || max_y != 39) {
            failures += "the painted image is at (" + std::to_string(min_x) + "," +
                        std::to_string(min_y) + ")-(" + std::to_string(max_x) + "," +
                        std::to_string(max_y) + "), not (20,20)-(39,39)\n";
        }
    }

    if (!failures.empty()) {
        std::cerr << "Phase 1006 failures:\n" << failures;
    }
    assert(failures.empty());
}
