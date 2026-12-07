// Phase 904, finding 904: `-webkit-background-clip` is the compatibility name
// pages have written for years, and every browser reads it as `background-clip`
// -- one property, not two. Here the prefixed declaration was dropped as an
// unknown name, so the box filled and the `color: transparent` that always goes
// with the recipe left a solid rectangle where a headline should be.
//
// The pins: the prefixed page and the plain page are the same picture to the
// pixel; the clipped page paints the glyphs and not the box's corner; the
// prefixed and plain declarations compete in one property, later one winning;
// a value the grammar refuses is dropped whichever name carries it; and the
// script API writes, reads and serialises it as `background-clip`.
TEST(webkit_background_clip_is_the_same_property_as_background_clip) {
    using namespace litebird;

    auto render = [](const std::string& declarations, int w, int h) {
        const std::string html =
            "<!doctype html><body style=\"margin:0;font-size:40px;font-weight:bold\">"
            "<div style=\"width:700px;height:50px;" + declarations + "\">BBBB</div></body>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, static_cast<float>(w),
                                                               static_cast<float>(h));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(w), static_cast<float>(h));
        assert(root);
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(w, h);
        bmp.clear(Color::white());
        bmp.render(list);
        return bmp;
    };

    auto is_red = [](const Color& c) {
        return c.a > 0 && c.r > 180 && c.g < 60 && c.b < 60;
    };
    auto red_ink = [&](const BitmapRenderer& bmp) {
        int n = 0;
        for (int y = 0; y < 60; ++y) {
            for (int x = 0; x < 760; ++x) {
                if (is_red(bmp.get_pixel(x, y))) ++n;
            }
        }
        return n;
    };

    // 1. The recipe the feature exists for. Without a clip the 700x50 box is
    //    painted whole; with `text` only the glyphs are, and the corner -- which
    //    the padding box painted -- is bare. The prefixed page is that same
    //    picture: before this phase it was the first one, box and all.
    const BitmapRenderer box = render("background:rgb(200,0,0);color:transparent", 800, 600);
    const BitmapRenderer plain =
        render("background:rgb(200,0,0);background-clip:text;color:transparent", 800, 600);
    const BitmapRenderer prefixed =
        render("background:rgb(200,0,0);-webkit-background-clip:text;color:transparent", 800, 600);

    assert(red_ink(box) == 700 * 50);
    assert(is_red(box.get_pixel(2, 2)));
    assert(!is_red(plain.get_pixel(2, 2)));
    assert(!is_red(prefixed.get_pixel(2, 2)));
    assert(red_ink(plain) > 0);
    assert(red_ink(plain) < red_ink(box) / 10);
    assert(red_ink(prefixed) == red_ink(plain));

    for (int y = 0; y < 600; ++y) {
        for (int x = 0; x < 800; ++x) {
            const Color a = plain.get_pixel(x, y);
            const Color b = prefixed.get_pixel(x, y);
            assert(a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a);
        }
    }

    // 2. One property, so the two names compete in the cascade: the one written
    //    later wins in either direction. Two independent properties would leave
    //    each at its own value and the painted result would not follow the order.
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#sheet{background:rgb(0,0,255);-webkit-background-clip:text}"
              "#later-plain{background-clip:padding-box;-webkit-background-clip:text}"
              "#later-prefixed{-webkit-background-clip:text;background-clip:padding-box}"
              "#refused{-webkit-background-clip:nonsense}"
              "</style></head><body>"
              "<div id=sheet>s</div>"
              "<div id=inline style=\"background:red;-webkit-background-clip:text\">i</div>"
              "<div id=later-plain>a</div><div id=later-prefixed>b</div>"
              "<div id=refused>c</div><div id=bare>o</div>"
              "</body></html>");
    JsInterpreter& js = page.js;

    assert(js.eval("getComputedStyle(document.getElementById('sheet')).backgroundClip").to_string() ==
           "text");
    assert(js.eval("getComputedStyle(document.getElementById('inline')).backgroundClip").to_string() ==
           "text");
    assert(js.eval("getComputedStyle(document.getElementById('later-plain')).backgroundClip")
               .to_string() == "text");
    assert(js.eval("getComputedStyle(document.getElementById('later-prefixed')).backgroundClip")
               .to_string() == "padding-box");
    // The grammar is `background-clip`'s whichever name brought the value: a
    // keyword it does not know leaves the initial value in place.
    assert(js.eval("getComputedStyle(document.getElementById('refused')).backgroundClip")
               .to_string() == "border-box");

    // 3. The declaration API reads and writes the canonical property. A prefixed
    //    write is stored as `background-clip`, serialised once, and answers the
    //    computed style like any other declaration.
    assert(js.eval("var bare=document.getElementById('bare');"
                   "bare.style.setProperty('-webkit-background-clip','content-box');"
                   "bare.style.getPropertyValue('background-clip')").to_string() == "content-box");
    assert(js.eval("bare.style.getPropertyValue('-webkit-background-clip')").to_string() ==
           "content-box");
    assert(js.eval("bare.style.webkitBackgroundClip").to_string() == "content-box");
    assert(js.eval("bare.style.webkitBackgroundClip='text';bare.style.cssText").to_string() ==
           "background-clip: text;");
    assert(js.eval("getComputedStyle(bare).backgroundClip").to_string() == "text");
}
