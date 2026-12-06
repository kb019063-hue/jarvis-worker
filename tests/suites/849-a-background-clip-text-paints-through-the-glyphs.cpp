// Phase 849: background-clip: text paints through the glyphs. The keyword
// parsed (the longhand and the validator both knew it) but the painter
// clipped the layer to the padding box like every other value. Now a `text`
// layer paints into an isolated group that is composited through the alpha
// of the box's own glyph runs — the text of the element and its in-flow
// descendants, rasterized exactly the way DrawTextCommand draws them — while
// the border-box/padding-box/content-box values keep their rect clips. The
// shorthand accepts `text` as the clip-only keyword it is (it never sets the
// origin), and the terminal renderer, which has no glyph mask, keeps the
// padding-box fallback.
//
// The pins are structural, not tied to glyph outlines: the corner of the
// padding box is painted by a padding-box layer and unpainted by a text one;
// the ink a text layer paints is a strict subset of the padding box's paint;
// a per-layer clip list paints one layer through the glyphs and the other
// through its rect.
TEST(a_background_clip_text_paints_through_the_glyphs) {
    using namespace litebird;

    auto render_html = [](const std::string& html, int w, int h) {
        auto doc = litebird::HtmlParser::parse(html);
        litebird::StyleResolver resolver = litebird::DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(w), static_cast<float>(h));
        auto root = litebird::LayoutTree::build(doc, resolver, static_cast<float>(w),
                                                static_cast<float>(h));
        assert(root);
        const litebird::DisplayList list = litebird::DisplayList::build(root);
        litebird::BitmapRenderer bmp(w, h);
        bmp.clear(litebird::Color::white());
        bmp.render(list);
        return bmp;
    };

    auto is_red_ink = [](const litebird::Color& c) {
        return c.a > 0 && c.r > 200 && c.g < 100 && c.b < 100;
    };
    auto count_red_ink = [&](const litebird::BitmapRenderer& bmp) {
        int n = 0;
        for (int y = 0; y < 100; ++y) {
            for (int x = 0; x < 200; ++x) {
                if (is_red_ink(bmp.get_pixel(x, y))) ++n;
            }
        }
        return n;
    };

    const std::string red_uri =
        "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQr/AAD/AAD/AAD/AAA=";
    const std::string blue_uri =
        "data:image/x-portable-pixmap;base64,UDYKMiAyCjI1NQoAAP8AAP8AAP8AAP8=";

    // ----------------------------------------------------------------
    // 1. The colour: `background-clip: text` paints the glyphs, and the
    //    padding box's corner stays unpainted; without the clip the whole
    //    padding box is red. Every ink pixel the text layer paints is a
    //    pixel the padding box painted too.
    // ----------------------------------------------------------------
    // `color:transparent` is the recipe the feature exists for: the glyphs
    // are the background's window, and an opaque text colour would cover the
    // background inside them the way it covers any background.
    const std::string page_head =
        "<!doctype html><style>body{margin:0;font-family:serif;font-size:40px}"
        "#t{width:180px;color:transparent;background-color:red;";
    // The subset reference is the box's own rect with no text on it: the
    // mask's ink must live inside the padding box the plain colour paints.
    auto padding_box = render_html(
        "<!doctype html><style>body{margin:0;font-family:serif;font-size:40px}"
        "#t{width:180px;height:50px;background-color:red;}</style><div id=t></div>", 200, 100);
    assert(padding_box.get_pixel(1, 1) == litebird::Color(255, 0, 0, 255));
    const int padding_ink = count_red_ink(padding_box);
    assert(padding_ink == 9000);

    auto text_clip = render_html(page_head + "background-clip:text}</style><div id=t>MM</div>", 200, 100);
    assert(text_clip.get_pixel(1, 1) == litebird::Color(255, 255, 255, 255));
    assert(text_clip.get_pixel(179, 99) == litebird::Color(255, 255, 255, 255));
    const int glyph_ink = count_red_ink(text_clip);
    assert(glyph_ink > 0);
    assert(glyph_ink < padding_ink);
    for (int y = 0; y < 100; ++y) {
        for (int x = 0; x < 200; ++x) {
            if (is_red_ink(text_clip.get_pixel(x, y))) {
                assert(x < 180 && y < 100);
                assert(padding_box.get_pixel(x, y) == litebird::Color(255, 0, 0, 255));
            } else {
                // Unpainted, or the antialiased edge of a glyph: red at the
                // coverage alpha over the white page (255, 255-m, 255-m).
                const litebird::Color c = text_clip.get_pixel(x, y);
                const bool white = c == litebird::Color(255, 255, 255, 255);
                const bool edge = c.r == 255 && c.g == c.b && c.g > 100 && c.a == 255;
                assert(white || edge);
            }
        }
    }

    // ----------------------------------------------------------------
    // 2. An image layer: the tile paints through the glyphs the same way.
    // ----------------------------------------------------------------
    auto image_text = render_html(
        "<!doctype html><style>body{margin:0;font-family:serif;font-size:40px}"
        "#t{width:180px;color:transparent;background-image:url(" + red_uri + ");"
        "background-clip:text}</style><div id=t>MM</div>", 200, 100);
    assert(image_text.get_pixel(1, 1) == litebird::Color(255, 255, 255, 255));
    assert(count_red_ink(image_text) > 0);

    // ----------------------------------------------------------------
    // 3. Per layer: the bottom layer's `border-box` entry paints its rect
    //    (blue under everything), the top layer's `text` entry paints only
    //    the glyphs over it. With one shared `text` entry both layers clip
    //    and the corner stays white — the list, not a single value.
    // ----------------------------------------------------------------
    auto per_layer = render_html(
        "<!doctype html><style>body{margin:0;font-family:serif;font-size:40px}"
        "#t{width:180px;color:transparent;background-image:url(" + red_uri + "),url(" + blue_uri + ");"
        "background-clip:text,border-box}"
        "</style><div id=t>MM</div>", 200, 100);
    int red_over_blue = 0;
    for (int y = 0; y < 100; ++y) {
        for (int x = 0; x < 180; ++x) {
            if (is_red_ink(per_layer.get_pixel(x, y))) ++red_over_blue;
        }
    }
    assert(red_over_blue > 0);

    auto both_text = render_html(
        "<!doctype html><style>body{margin:0;font-family:serif;font-size:40px}"
        "#t{width:180px;color:transparent;background-image:url(" + red_uri + "),url(" + blue_uri + ");"
        "background-clip:text}"
        "</style><div id=t>MM</div>", 200, 100);
    assert(both_text.get_pixel(1, 1) == litebird::Color(255, 255, 255, 255));
    assert(count_red_ink(both_text) > 0);

    // ----------------------------------------------------------------
    // 4. The shorthand: `text` is the piece's clip keyword (and never the
    //    origin — the origin stays the padding box), so the layer clips.
    // ----------------------------------------------------------------
    auto shorthand = render_html(
        "<!doctype html><style>body{margin:0;font-family:serif;font-size:40px}"
        "#t{width:180px;color:transparent;background:url(" + red_uri + ") text}"
        "</style><div id=t>MM</div>", 200, 100);
    assert(shorthand.get_pixel(1, 1) == litebird::Color(255, 255, 255, 255));
    assert(count_red_ink(shorthand) > 0);

    // ----------------------------------------------------------------
    // 5. A box with no text has an empty mask: nothing paints at all.
    // ----------------------------------------------------------------
    auto empty_box = render_html(
        "<!doctype html><style>body{margin:0}"
        "#t{width:180px;height:50px;background-color:red;background-clip:text}"
        "</style><div id=t></div>", 200, 100);
    for (int y = 0; y < 100; ++y) {
        for (int x = 0; x < 200; ++x) {
            assert(empty_box.get_pixel(x, y) == litebird::Color(255, 255, 255, 255));
        }
    }

    // ----------------------------------------------------------------
    // 6. The mask is the whole subtree's text: a wrapped line paints the
    //    glyphs of both lines, each in its own band of the box.
    // ----------------------------------------------------------------
    auto wrapped = render_html(
        "<!doctype html><style>body{margin:0;font-family:serif;font-size:40px}"
        "#t{width:120px;color:transparent;background-color:red;background-clip:text}"
        "</style><div id=t>MM MM MM MM</div>", 200, 200);
    int first_band = 0;
    int second_band = 0;
    for (int y = 0; y < 50; ++y) {
        for (int x = 0; x < 120; ++x) {
            if (is_red_ink(wrapped.get_pixel(x, y))) ++first_band;
        }
    }
    for (int y = 50; y < 100; ++y) {
        for (int x = 0; x < 120; ++x) {
            if (is_red_ink(wrapped.get_pixel(x, y))) ++second_band;
        }
    }
    assert(first_band > 0);
    assert(second_band > 0);
}
