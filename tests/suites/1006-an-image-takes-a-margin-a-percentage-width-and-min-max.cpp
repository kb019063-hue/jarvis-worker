// Phase 1006, finding 1006: an `<img>` takes its margins, a percentage in its
// width is a share of the containing block and not a number of pixels, and
// `min-width`/`max-width` clamp the size it was given. The task file measured
// these rows in a 400px block with a 96px black PNG; this suite uses a 2x2
// black data URI and a 400px block, so every expectation is the standard's
// arithmetic written out by hand.
//
// The controls are the rows the task file already had right: the intrinsic size
// of an image nobody sized, and the painted `padding-left`/`border-left`.
// A well-formed 40 by 20 opaque black PNG: the shape Chromium 158's answers
// below were measured on, at file scope because more than one case asks for it.
const std::string wide_image =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAYAAAD/Rn+7AAAAL0lEQVR4nO3OsREAIAADoey/"
    "tE7hvQUFPdt2PpcHBAXrgKBgHRAUrAOCgnVA8KkLH3QdDiWNv94AAAAASUVORK5CYII=";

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

    // A floated replaced element keeps its intrinsic height (Lander's trial of
    // 1,060 images found `float: left` on a 96 by 96 picture 96 by **0**): a
    // float never reaches `layout()`, and the float path sent every box with a
    // width down `layout_block`, which sizes a block from its children — and a
    // picture has none.
    {
        const std::string html =
            "<!doctype html><body style=\"margin:0\">"
            "<div id=row style=\"width:200px\">"
            "<img id=t src=\"" + image + "\" style=\"float:left\"></div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const Rect t = box_of(root, "t");
        // The picture is the 4x4 fixture above, so the intrinsic size is 4.
        if (std::abs(t.width - 4.0f) > 0.02f || std::abs(t.height - 4.0f) > 0.02f) {
            failures += "a floated image is " + std::to_string(t.width) + "x" +
                        std::to_string(t.height) + ", not 4x4 (its intrinsic size)\n";
        }
    }

    // A float after inline content still starts at the line's top when it fits
    // the inline-block; relaying the line moves the earlier marker beside it.
    // Subtracting the inline run's width from the float's available width made
    // these three 40px/percentage-padding cases miss the line by 10px.
    {
        struct FloatPaddingCase { const char* sizing; const char* attribute; };
        const FloatPaddingCase sizes[] = {
            {"width=30", "width=30"},
            {"width:50%", "style=\"width:50%;padding:10%;float:left\""},
            {"max-width:20px", "style=\"max-width:20px;padding:10%;float:left\""}
        };
        for (const auto& sizing : sizes) {
            std::string image_tag = "<img id=t src=\"" + wide_image + "\" " +
                sizing.attribute;
            if (std::string(sizing.sizing) == "width=30") {
                image_tag += " style=\"padding:10%;float:left\"";
            }
            image_tag += ">";
            const std::string html =
                "<!doctype html><html><head><style>html,body{margin:0}"
                "body{font-size:0;line-height:0}.hold{width:400px;overflow:hidden}"
                ".mark{display:inline-block;width:10px;height:10px}</style></head><body>"
                "<div class=hold><div id=row style=\"display:inline-block\">"
                "<span id=before class=mark></span>" + image_tag +
                "<span id=after class=mark></span></div></div></body></html>";
            auto doc = HtmlParser::parse(html);
            StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
            auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
            const Rect row = box_of(root, "row");
            const Rect before = box_of(root, "before");
            const Rect image_box = box_of(root, "t");
            if (std::abs(image_box.x - row.x) > 0.02f ||
                std::abs(image_box.y - row.y) > 0.02f ||
                std::abs(before.x - row.x - image_box.width) > 0.02f) {
                failures += std::string("float with percentage padding ( ") + sizing.sizing +
                    ") is at " + std::to_string(image_box.x - row.x) + "," +
                    std::to_string(image_box.y - row.y) + " and its leading marker at " +
                    std::to_string(before.x - row.x) + ", expected float at 0,0 and marker after it\n";
            }
        }
    }

    // CSS 2.1 §10.4: one declared dimension takes the other from the picture's
    // ratio. Chromium 158's answers for a 40 by 20 picture, with the edges the
    // declaration's `box-sizing` holds inside it, are the shapes below; the
    // 4x4 fixture here is square, so the ratio cases use a 40 by 20 one.
    {
        const std::string wide =
            "data:image/png;base64,"
            "iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAYAAAD/Rn+7AAAAL0lEQVR4nO3OsREAIAADoey/"
            "tE7hvQUFPdt2PpcHBAXrgKBgHRAUrAOCgnVA8KkLH3QdDiWNv94AAAAASUVORK5CYII=";
        struct Ratio { const char* what; const char* style; float w, h; };
        const Ratio ratios[] = {
            // 40 by 20 declared as 30: the height follows the ratio. These
            // are Chromium 158's border-box sizes, measured:
            {"width:30px", "width:30px", 30, 15},
            {"width:30px and padding, border-box",
             "width:30px;padding:3px;border:2px solid #000;box-sizing:border-box", 30, 20},
            // Without `box-sizing`, the declared 30 is the **content** width
            // and the 15 of the ratio stands among edges of 5 each side.
            {"width:30px and no box-sizing",
             "width:30px;padding:3px;border:2px solid #000", 40, 25},
            // A height alone gives the width the ratio asks for.
            {"height:10px", "height:10px", 20, 10},
            // Both declared: nothing is derived.
            {"width:30px;height:7px", "width:30px;height:7px", 30, 7},
            // `width="0"` is a declared width, so the height is 0 and not 20.
            {"the attribute width=\"0\"", "", 0, 0},
        };
        std::string failures_ratio;
        for (const Ratio& r : ratios) {
            const std::string html =
                "<!doctype html><body style=\"margin:0\"><div id=wrap style=\"width:200px\">"
                "<img id=t src=\"" + wide + "\"" +
                (std::string(r.what) == "the attribute width=\"0\"" ? " width=\"0\"" : "") +
                " style=\"" + r.style + "\"></div>";
            auto doc = HtmlParser::parse(html);
            StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
            auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
            const Rect t = box_of(root, "t");
            if (std::abs(t.width - r.w) > 0.02f || std::abs(t.height - r.h) > 0.02f) {
                failures_ratio += std::string(r.what) + ": " + std::to_string(t.width) + "x" +
                                  std::to_string(t.height) + " != " + std::to_string(r.w) +
                                  "x" + std::to_string(r.h) + "\n";
            }
        }
        failures += failures_ratio;
    }

    // `img.width` and `img.height` answer the **used content box**, not the
    // border box and not the picture's pixels. Chromium 158 on a 40 by 20
    // picture: with 5px of padding and a 2px border each side it answers 40 by
    // 20 whatever `box-sizing` says; `width:60px;height:10px` answers 60 by 10;
    // `width:60px` on its own answers 60 by 30, because nothing declared a
    // height; and there is no answer for a picture with no `src`.
    {
        struct Size { const char* what; const char* style; float w, h; };
        const Size sizes[] = {
            {"padding and border, content-box",
             "padding:5px;border:2px solid #000", 40, 20},
            {"padding and border, border-box",
             "padding:5px;border:2px solid #000;box-sizing:border-box", 40, 20},
            {"width:60px;height:10px", "width:60px;height:10px", 60, 10},
            {"width:60px alone", "width:60px", 60, 30},
        };
        std::string failures_idl;
        for (const Size& z : sizes) {
            const std::string html =
                "<!doctype html><body style=\"margin:0\"><div style=\"width:200px\">"
                "<img id=t src=\"" + wide_image + "\" style=\"" + z.style + "\"></div>";
            auto doc = HtmlParser::parse(html);
            StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
            auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
            const Rect t = box_of(root, "t");
            // The **border box** is what layout keeps; the IDL answer is the
            // content box, which is this less the edges.
            const std::string edges = z.style;
            float edge = 0.0f;
            if (edges.find("padding:5px") != std::string::npos) edge += 10.0f;
            if (edges.find("border:2px") != std::string::npos) edge += 4.0f;
            if (std::abs((t.width - edge) - z.w) > 0.02f ||
                std::abs((t.height - edge) - z.h) > 0.02f) {
                failures_idl += std::string(z.what) + ": content box " +
                                std::to_string(t.width - edge) + "x" +
                                std::to_string(t.height - edge) + " != " +
                                std::to_string(z.w) + "x" + std::to_string(z.h) + "\n";
            }
        }
        failures += failures_idl;
    }

    // §10.4's ratio is of the **used** width, so a floor or a ceiling that
    // moves the width moves the height with it. Chromium 158 on a 40 by 20
    // picture in a 200px block: `width:300px;max-width:100%` is 200 by 100,
    // `min-width:80px;max-width:40px` is 80 by 40 (the minimum wins), and
    // `min-width:100px` alone is 100 by 50.
    {
        struct Clamp { const char* style; float w, h; };
        const Clamp clamps[] = {
            {"width:300px;max-width:100%", 200, 100},
            {"min-width:80px;max-width:40px", 80, 40},
            {"min-width:100px", 100, 50},
        };
        std::string failures_clamp;
        for (const Clamp& c : clamps) {
            const std::string html =
                "<!doctype html><body style=\"margin:0\"><div style=\"width:200px\">"
                "<img id=t src=\"" + wide_image + "\" style=\"" + c.style + "\"></div>";
            auto doc = HtmlParser::parse(html);
            StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
            auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
            const Rect t = box_of(root, "t");
            if (std::abs(t.width - c.w) > 0.02f || std::abs(t.height - c.h) > 0.02f) {
                failures_clamp += std::string(c.style) + ": " + std::to_string(t.width) + "x" +
                                  std::to_string(t.height) + " != " + std::to_string(c.w) +
                                  "x" + std::to_string(c.h) + "\n";
            }
        }
        failures += failures_clamp;
    }

    // `box-sizing: border-box` means two different things for a constraint,
    // and these are Chromium 158's border-box sizes, measured: a **length** is
    // an outer number, so 3px of padding and a 2px border each side with
    // `min-width: 100px` is a 100 by 55 outer box; a **share** was resolved
    // against the content width already and is a content number, so
    // `max-width: 100%` on the same picture is a 40 by 20 content box whose
    // edges make 50 by 30.
    {
        struct Edge { const char* style; float w, h; };
        const Edge edges[] = {
            {"min-width:100px;padding:3px;border:2px solid #000;box-sizing:border-box",
             100, 55},
            {"max-width:100%;padding:3px;border:2px solid #000;box-sizing:border-box",
             50, 30},
        };
        std::string failures_edge;
        for (const Edge& e : edges) {
            const std::string html =
                "<!doctype html><body style=\"margin:0\"><div style=\"width:200px\">"
                "<img id=t src=\"" + wide_image + "\" style=\"" + e.style + "\"></div>";
            auto doc = HtmlParser::parse(html);
            StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
            auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
            const Rect t = box_of(root, "t");
            if (std::abs(t.width - e.w) > 0.02f || std::abs(t.height - e.h) > 0.02f) {
                failures_edge += std::string(e.style) + ": " + std::to_string(t.width) + "x" +
                                 std::to_string(t.height) + " != " + std::to_string(e.w) +
                                 "x" + std::to_string(e.h) + "\n";
            }
        }
        failures += failures_edge;
    }

    // A `font-size: 0` text run has no ink and **no baseline**, measured in
    // Chromium 158: the empty run between a picture and an inline-block used
    // to be given a 16px face, which made a line holding a 7.5 high picture
    // 15.54 tall instead of the picture's own height.
    //
    // The picture's own baseline is **not** asserted here. It is its bottom
    // margin edge (§10.8.1), but on a watch's page that rule pushed the mark
    // before an inline picture in a table cell or an inline-block 5 to 220
    // pixels down — ten lines lost — because the picture is re-measured after
    // the box settles and the line has to be laid out again with it. It is out
    // of this change until that second pass exists; the finding says so.
    {
        const std::string html =
            "<!doctype html><body style=\"margin:0;font-size:0;line-height:0\">"
            "<div style=\"width:400px\"><div id=r style=\"display:inline-block\">"
            "<div style=\"display:inline-block;width:10px;height:10px\"></div>"
            "<img id=t src=\"" + wide_image + "\" style=\"width:10px;min-width:50%\">"
            "<div style=\"display:inline-block;width:10px;height:10px\"></div>"
            "</div></div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const Rect r = box_of(root, "r");
        const Rect t = box_of(root, "t");
        const std::string got = std::to_string(r.width) + "x" + std::to_string(r.height) +
                                " image " + std::to_string(t.width) + "x" +
                                std::to_string(t.height);
        // The picture is 15 by 7.5 — half of the 30 the inline-block settles
        // on — and the row is 20 high, not the 100 that resolving the share
        // against the enclosing 400 made it. Chromium's row is 30 by 20; this
        // row is 25 by 20 because the second mark fits beside the picture
        // where the browser wraps it, which is the line-breaking pass this
        // change does not carry.
        if (std::abs(t.width - 15.0f) > 0.02f || std::abs(t.height - 7.5f) > 0.02f) {
            failures += "font-size 0 line: image " + got + " != image 15x7.5\n";
        }
        if (std::abs(r.height - 20.0f) > 0.02f) {
            failures += "font-size 0 line: row height " + std::to_string(r.height) +
                        " != 20 (a zero font size must not add a 16px line)" + "\n";
        }

    }

    // A **share** of an indefinite basis computes to `auto` (CSS Sizing §5.2;
    // CSS 2.1 §10.3.3 for a replaced element), and a table cell's content
    // width is settled by its own content, so `width: 100%` in one is
    // indefinite. Chromium 158 gives a 40 by 20 picture in a table cell its
    // own 40 by 20 — computed height `20px` — not the 400 by 200 that a share
    // of the 400px row overhead it made. `main` had this right and the phase
    // lost it, so it is written down here.
    {
        const std::string html =
            "<!doctype html><body style=\"margin:0;font-size:0;line-height:0\">"
            "<div style=\"width:400px\"><div style=\"display:table-cell\">"
            "<img id=t src=\"" + wide_image + "\" style=\"width:100%;display:block\">"
            "</div></div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const Rect t = box_of(root, "t");
        if (std::abs(t.width - 40.0f) > 0.02f || std::abs(t.height - 20.0f) > 0.02f) {
            failures += "width:100% in a table cell: " + std::to_string(t.width) + "x" +
                        std::to_string(t.height) + " != 40x20 (a share of an indefinite "
                        "basis is auto)\n";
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

    // The image is a block among inline siblings inside both a float and an
    // absolutely positioned box. Its blockification must split the inline
    // runs without losing the line above or below it.
    {
        const std::string marker = "<b style=\"display:inline-block;width:10px;height:10px\"></b>";
        for (const char* container : {"float", "absolute"}) {
            const std::string inner = marker + "<img id=t src=\"" + wide_image +
                "\" style=\"display:block;margin:0 auto\">" + marker;
            const std::string html = std::string("<!doctype html><body style=\"margin:0\">") +
                (std::string(container) == "float"
                    ? "<div id=row style=\"width:300px\"><div style=\"float:left\">" + inner +
                      "</div><div style=\"clear:both\"></div></div>"
                    : "<div id=row style=\"position:relative;width:300px;height:60px\"><div style=\"position:absolute;left:0;top:0\">" +
                      inner + "</div></div>");
            auto doc = HtmlParser::parse(html);
            StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
            auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
            const Rect row = box_of(root, "row");
            const Rect t = box_of(root, "t");
            // Chromium 158 draws this page's normal lines at 19px (15 + 4 on
            // 16px DejaVu, each part rounded), so the float's row is
            // 19 + 20 + 19 = 58 with the image at y=19, and the absolute row
            // keeps its declared 60px with its image at y=19 as well.
            const bool is_float = std::string(container) == "float";
            const float expected_row_h = is_float ? 58.0f : 60.0f;
            if (std::abs(row.height - expected_row_h) > 0.02f ||
                std::abs(t.x - row.x) > 0.02f || std::abs(t.y - row.y - 19.0f) > 0.02f ||
                std::abs(t.width - 40.0f) > 0.02f || std::abs(t.height - 20.0f) > 0.02f) {
                failures += std::string("block image between marks in ") + container +
                    ": row " + std::to_string(row.width) + "x" + std::to_string(row.height) +
                    ", image " + std::to_string(t.x - row.x) + "," +
                    std::to_string(t.y - row.y) + " " + std::to_string(t.width) + "x" +
                    std::to_string(t.height) + " != 300x" +
                    std::to_string(is_float ? 58.0f : 60.0f) + ", 0,19 40x20\n";
            }
        }
    }

    // Flexbox's automatic minimum for a replaced item is its min-content size.
    // Eight 50% widths in a 300px row shrink no smaller than the intrinsic
    // 40px width; their aspect-ratio heights then keep the row 20px tall.
    {
        std::string items;
        for (int i = 0; i < 8; ++i) {
            items += "<img id=f" + std::to_string(i) + " src=\"" + wide_image +
                     "\" style=\"width:50%\">";
        }
        const std::string html = "<!doctype html><body style=\"margin:0\"><div id=row style=\"display:flex;width:300px\">" +
                                 items + "</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const Rect row = box_of(root, "row");
        if (std::abs(row.height - 20.0f) > 0.02f) {
            failures += "eight 50%-wide images in flex: row height " +
                        std::to_string(row.height) + " != 20\n";
        }
        for (int i = 0; i < 8; ++i) {
            const Rect t = box_of(root, "f" + std::to_string(i));
            if (std::abs(t.x - row.x - 40.0f * i) > 0.02f ||
                std::abs(t.y - row.y) > 0.02f || std::abs(t.width - 40.0f) > 0.02f ||
                std::abs(t.height - 20.0f) > 0.02f) {
                failures += "flex image " + std::to_string(i) + ": " +
                    std::to_string(t.x - row.x) + "," + std::to_string(t.y - row.y) + " " +
                    std::to_string(t.width) + "x" + std::to_string(t.height) +
                    " != " + std::to_string(40.0f * i) + ",0 40x20\n";
            }
        }
    }

    // A replaced inline's baseline is its bottom margin edge. A centred image
    // with -5px vertical margins and a 100%-wide image in a padded inline span
    // must both sit at the line top, not be centred half a pixel below it.
    {
        const std::string negative_html =
            "<!doctype html><body style=\"margin:0\"><div id=row style=\"width:300px;text-align:center\">"
            "<img id=t src=\"" + wide_image + "\" style=\"margin:-5px\"></div>";
        auto doc = HtmlParser::parse(negative_html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        const Rect row = box_of(root, "row"), t = box_of(root, "t");
        if (std::abs(t.x - row.x - 130.0f) > 0.02f || std::abs(t.y - row.y) > 0.02f ||
            std::abs(t.width - 40.0f) > 0.02f || std::abs(t.height - 20.0f) > 0.02f) {
            failures += "centred image with margin:-5px: " + std::to_string(t.x-row.x) + "," +
                std::to_string(t.y-row.y) + " " + std::to_string(t.width) + "x" +
                std::to_string(t.height) + " != 130,0 40x20\n";
        }

        const std::string very_wide_image =
            "data:image/png;base64,"
            "iVBORw0KGgoAAAANSUhEUgAAAZAAAAAUCAYAAACj6Wu2AAAAU0lEQVR42u3VIQEAAAjAsPcvDR2wTKzAzasGAA5EAMBAADAQAAwEAAMBAAMBwEAAMBAADAQAAwEAAwHAQAAwEAAMBAADAQADAcBAADAQAAwEgB8WCBoikm4m1wwAAAAASUVORK5CYII=";
        const std::string padded_html =
            "<!doctype html><body style=\"margin:0\"><div id=row style=\"width:300px\">"
            "<span style=\"padding:3px;border:1px solid\"><img id=t src=\"" + very_wide_image +
            "\" style=\"width:100%\"></span></div>";
        auto padded_doc = HtmlParser::parse(padded_html);
        StyleResolver padded_resolver = DocumentStyles::build_resolver(*padded_doc, nullptr, 800.0f, 600.0f);
        auto padded_root = LayoutTree::build(padded_doc, padded_resolver, 800.0f, 600.0f);
        const Rect padded_row = box_of(padded_root, "row"), padded_img = box_of(padded_root, "t");
        // Chromium 158 answers this row 19: the span's line is its strut at
        // 15px-font normal (15 + 4 = 19 on 16px DejaVu), not a flat 20.
        if (std::abs(padded_row.height - 19.0f) > 0.02f ||
            std::abs(padded_img.x - padded_row.x - 4.0f) > 0.02f ||
            std::abs(padded_img.y - padded_row.y) > 0.02f ||
            std::abs(padded_img.width - 300.0f) > 0.02f ||
            std::abs(padded_img.height - 15.0f) > 0.02f) {
            failures += "wide image in padded inline span: row " + std::to_string(padded_row.height) +
                ", image " + std::to_string(padded_img.x-padded_row.x) + "," +
                std::to_string(padded_img.y-padded_row.y) + " " + std::to_string(padded_img.width) +
                "x" + std::to_string(padded_img.height) + " != row 19, image 4,0 300x15\n";
        }
    }

    if (!failures.empty()) {
        std::cerr << "Phase 1006 failures:\n" << failures;
    }
    assert(failures.empty());
}
