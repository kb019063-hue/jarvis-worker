// Phase 942, finding 942: `background-origin` and `background-clip` take the
// parent's value with `inherit`. The parser refused the keyword, so a child
// that said `background-clip: inherit` kept the initial value and painted its
// background over its border, and `background-origin: inherit` positioned the
// image in the padding box whatever its parent said (the reftest pairs
// background-clip-006 and background-origin-008 name this).
//
// Each `inherit` page is checked against the same page with the parent's
// value written out in the child: every pixel must be identical. A control
// page, with `initial` in the child, must differ somewhere, so that the test
// can fail.
TEST(background_clip_and_origin_inherit_the_parents_value) {
    using namespace litebird;

    // The 2x2 PPM fixture of Phase 662: red green / blue white.
    const std::string uri = "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQr/AAAA/wAAAP////8=";
    constexpr int kW = 60;
    constexpr int kH = 60;

    auto render = [&](const std::string& body) {
        const std::string html =
            "<!doctype html><style>body{margin:0}</style>" + body;
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(Color::white());
        bmp.render(list);
        return bmp;
    };
    auto same = [&](const BitmapRenderer& a, const BitmapRenderer& b) {
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (!(a.get_pixel(x, y) == b.get_pixel(x, y))) return false;
        return true;
    };

    // background-clip: the child has a transparent dotted border, so the clip
    // decides whether the parent's blue shows through its border area.
    auto clip_page = [&](const std::string& child_clip) {
        return render(
            "<div style=\"background-color:#00008b;background-clip:content-box;"
            "padding:6px;width:40px;height:40px\">"
            "<div style=\"background-color:red;border:6px dotted transparent;"
            "width:30px;height:30px;background-clip:" + child_clip + "\"></div></div>");
    };
    const BitmapRenderer clip_inherit = clip_page("inherit");
    const BitmapRenderer clip_written = clip_page("content-box");
    const BitmapRenderer clip_initial = clip_page("initial");
    assert(same(clip_inherit, clip_written));
    assert(!same(clip_inherit, clip_initial));

    // background-origin: the parent's content box is the origin for the
    // child's one-tile image; the padding box, the initial value, is not.
    auto origin_page = [&](const std::string& child_origin) {
        return render(
            "<div style=\"background-origin:content-box;padding:10px;width:30px;height:30px\">"
            "<div style=\"background-image:url(" + uri + ");background-repeat:no-repeat;"
            "padding:8px;width:30px;height:30px;background-origin:" + child_origin + "\"></div></div>");
    };
    const BitmapRenderer origin_inherit = origin_page("inherit");
    const BitmapRenderer origin_written = origin_page("content-box");
    const BitmapRenderer origin_initial = origin_page("initial");
    assert(same(origin_inherit, origin_written));
    assert(!same(origin_inherit, origin_initial));

    // `inherit` on an element with no parent style to read keeps its value,
    // and a child of a parent that says nothing takes the initial value, as
    // `initial` does: the root's own origin and clip are their initial values.
    const BitmapRenderer root_inherit = render(
        "<div style=\"background-color:#00008b;width:20px;height:20px;"
        "background-clip:inherit;background-origin:inherit\"></div>");
    const BitmapRenderer root_initial = render(
        "<div style=\"background-color:#00008b;width:20px;height:20px\"></div>");
    assert(same(root_inherit, root_initial));
}
