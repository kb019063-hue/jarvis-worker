// Phase 1021, finding 1021: the `background` shorthand with `inherit` as its
// whole value. Before this the shorthand was refused, so the child kept the
// initial value of every layer and painted none of the parent's background.
// The longhands `background-image`, `-position`, `-size`, `-repeat`,
// `-attachment` refused `inherit` the same way.
//
// Each `inherit` page is checked against the same page with the parent's
// values written out in the child: every pixel must be identical. The
// `initial` control must differ somewhere, so the test can fail. The
// `background-color` longhand is not in the longhand page: it keeps its
// existing behaviour (see the finding). A summary of `details`, whose parent
// for inheritance is a slot, takes the initial value.
TEST(background_shorthand_inherit_takes_the_parents_layers) {
    using namespace litebird;

    // The 2x2 PPM fixture of Phase 662: red green / blue white.
    const std::string uri = "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQr/AAAA/wAAAP////8=";
    const std::string parent_values =
        "background-color:#00008b;background-image:url(" + uri + ");background-repeat:no-repeat;"
        "background-position:10px 5px;background-size:20px 20px;"
        "background-origin:content-box;background-clip:content-box";
    constexpr int kW = 60;
    constexpr int kH = 60;

    auto render = [&](const std::string& html) {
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

    // The parent with the values; the child with `body` in its inline style.
    auto inline_page = [&](const std::string& body) {
        return render("<!doctype html><style>body{margin:0}</style><div style=\"" + parent_values +
                      ";padding:6px;width:40px;height:40px\"><div style=\"padding:8px;width:20px;"
                      "height:20px;" + body + "\"></div></div>");
    };
    // The same, with the child's rule in a sheet.
    auto sheet_page = [&](const std::string& body) {
        return render("<!doctype html><style>body{margin:0}#p{" + parent_values +
                      ";padding:6px;width:40px;height:40px}#p div{padding:8px;width:20px;height:20px;" +
                      body + "}</style><div id=p><div></div></div>");
    };

    const BitmapRenderer written = inline_page(parent_values);
    assert(same(inline_page("background:inherit"), written));
    assert(same(sheet_page("background:inherit"), sheet_page(parent_values)));
    assert(!same(inline_page("background:initial"), written));
    assert(!same(sheet_page("background:initial"), sheet_page(parent_values)));

    // The longhands, each `inherit`, against the parent's values written out.
    const std::string longhands =
        "background-image:inherit;background-repeat:inherit;background-attachment:inherit;"
        "background-position:inherit;background-size:inherit;background-origin:inherit;"
        "background-clip:inherit";
    const std::string written_longhands =
        "background-image:url(" + uri + ");background-repeat:no-repeat;background-attachment:scroll;"
        "background-position:10px 5px;background-size:20px 20px;background-origin:content-box;"
        "background-clip:content-box;background-color:#00008b";
    assert(same(inline_page(longhands + ";background-color:#00008b"), inline_page(written_longhands)));

    // A summary of `details` is assigned to a slot of the details' shadow tree,
    // and the slot has no background: its inherited value is the initial one,
    // so `inherit` paints what `initial` paints.
    auto details_page = [&](const std::string& body) {
        return render("<!doctype html><style>body{margin:0}</style><details open style=\"" +
                      parent_values + ";padding:6px;width:40px\"><summary style=\"" + body +
                      ";padding:4px\">x</summary>y</details>");
    };
    assert(same(details_page("background:inherit"), details_page("background:initial")));

    // A child of a `display: contents` element takes that element's computed
    // background, which here is none: the grandparent's is not inherited.
    // A child of `marquee` or `object` is assigned to a slot the browser
    // makes itself, and takes the initial value. A `display: contents` element
    // with a background of its own gives it to its child.
    auto contents_page = [&](const std::string& mid_style, const std::string& body) {
        return render("<!doctype html><style>body{margin:0}</style><div style=\"" + parent_values +
                      ";padding:6px;width:40px;height:40px\"><div style=\"display:contents;" + mid_style +
                      "\"><div style=\"padding:8px;width:20px;height:20px;" + body + "\"></div></div></div>");
    };
    assert(same(contents_page("", "background:inherit"), contents_page("", "background:initial")));
    assert(same(contents_page("background:rgb(0,128,0)", "background:inherit"),
                contents_page("background:rgb(0,128,0)", "background:rgb(0,128,0)")));
    auto boxed_page = [&](const std::string& tag, const std::string& body) {
        return render("<!doctype html><style>body{margin:0}</style><" + tag + " style=\"" + parent_values +
                      ";padding:6px;width:40px;height:40px\"><div style=\"padding:8px;width:20px;height:20px;" +
                      body + "\">x</div></" + tag + ">");
    };
    assert(same(boxed_page("marquee", "background:inherit"), boxed_page("marquee", "background:initial")));
    assert(same(boxed_page("object", "background:inherit"), boxed_page("object", "background:initial")));
}
