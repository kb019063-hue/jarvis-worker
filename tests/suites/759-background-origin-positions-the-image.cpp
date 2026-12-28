// Phase 759, finding 759: background-origin is read, and it is the box a
// background image is positioned and sized against. The property was parsed
// and reflected to script, and the painter always used the padding box, so a
// `content-box` or `border-box` origin put the image in the wrong place.
// Reference page: background-origin-002 and its siblings in
// tests/wpt-reftests/css-backgrounds.
//
// The fixture is the 2x2 PPM of Phase 662 (red green / blue white), drawn at
// its natural 2px size with `background-position: 0 0` and no repetition, so
// the red pixel is the image's top-left corner.

namespace {

const char* const kQuadrantsPpmB64 = "UDYKMiAyCjI1NQr/AAAA/wAAAP////8=";

std::string quadrants_uri() {
    return std::string("data:image/x-portable-pixmap;base64,") + kQuadrantsPpmB64;
}

} // namespace

TEST(background_origin_positions_the_image_in_its_box) {
    using namespace litebird;

    // A box of 10px content with 4px of border and 4px of padding, at the page's
    // origin: the border box is (0,0)-(18,18), the padding box (4,4)-(14,14), and
    // the content box (8,8)-(10,10). The border is transparent, so the image
    // shows through it where the clip allows.
    auto render = [](const std::string& box_style) {
        const std::string html =
            "<body style=\"margin:0;background:#ffffff\">"
            "<div id=b style=\"width:10px;height:10px;border:4px solid transparent;padding:4px;"
            "background-image:url(" + quadrants_uri() + ");background-repeat:no-repeat;" + box_style +
            "\"></div></body>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 40.0f, 40.0f);
        auto root = LayoutTree::build(doc, resolver, 40.0f, 40.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(40, 40);
        bmp.clear(Color::white());
        bmp.render(list);
        return bmp;
    };
    const Color red{255, 0, 0, 255};
    const Color white{255, 255, 255, 255};

    // 1. The initial value is the padding box: the red corner is at (4,4), inside the border.
    {
        auto bmp = render("");
        assert(bmp.get_pixel(4, 4) == red);
        assert(bmp.get_pixel(0, 0) == white);
    }

    // 2. border-box: the image starts at the outer corner, under the border.
    {
        auto bmp = render("background-origin:border-box");
        assert(bmp.get_pixel(0, 0) == red);
        assert(bmp.get_pixel(4, 4) != red);
    }

    // 3. content-box: the image starts at the content corner, 8px in.
    {
        auto bmp = render("background-origin:content-box");
        assert(bmp.get_pixel(8, 8) == red);
        assert(bmp.get_pixel(4, 4) == white);
    }

    // 4. The shorthand sets the origin, and resets it: a later `background`
    //    with no box keyword is the padding box again.
    {
        auto bmp = render("background-origin:content-box;background:url(" + quadrants_uri() +
                          ") no-repeat");
        assert(bmp.get_pixel(4, 4) == red);
    }

    // 5. A box keyword in the shorthand is the origin (and the clip, when alone).
    {
        auto bmp = render("background:url(" + quadrants_uri() + ") content-box no-repeat");
        assert(bmp.get_pixel(8, 8) == red);
    }
}
