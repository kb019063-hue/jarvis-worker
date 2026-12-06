// Phase 662, finding 662: a `url()` background image paints — tiles of the
// decoded bitmap, sized and positioned by `background-size` and
// `background-position`, repeated per `background-repeat`, clipped to the
// background area (rounded corners included), under the borders and over the
// background color.
//
// `background-image: url(...)` was parsed since the gradients landed —
// `has_background_image` was set, the gradient cleared — and painted by
// nothing: the painter asked only for `background_gradient`, so every bitmap
// background on the web was white. The parser keeps the URL now
// (`ComputedStyle::background_image_url`) and reads the three longhands;
// layout loads the bytes through the element (a data URI is its own bytes and
// its own cache key; anything else shares the document image cache with `<img>`
// of the same URL) into the element's Rare slot, which survives a relayout the
// way Phase 653's animation does; the painter emits tiles under one
// `PushClipCommand` carrying the box's border radius.
//
// The fixture is a 2x2 PPM image in a data URI — `ImageDecoder` decodes P6
// without a library, and the assertions hold the pixels to the byte:
//
//     red  green
//     blue white
//
// The tile maths the assertions follow (CSS Backgrounds 3): `auto` size is
// the natural size; a percentage position offsets by that share of the free
// space (area minus tile); `cover` scales to the larger ratio, `contain` to
// the smaller; `repeat` tiles from the positioned tile backwards and forwards
// in each repeated axis; the area clips what falls outside it.

namespace {

const char* const kQuadrantsPpmB64 =
    "UDYKMiAyCjI1NQr/AAAA/wAAAP////8=";  // P6 2 2 255: red green / blue white

std::string data_uri() {
    return std::string("data:image/x-portable-pixmap;base64,") + kQuadrantsPpmB64;
}

litebird::BitmapRenderer render_html(const std::string& html, int w, int h) {
    auto doc = litebird::HtmlParser::parse(html);
    litebird::StyleResolver resolver = litebird::DocumentStyles::build_resolver(
        *doc, nullptr, static_cast<float>(w), static_cast<float>(h));
    auto root = litebird::LayoutTree::build(doc, resolver, static_cast<float>(w), static_cast<float>(h));
    assert(root);
    const litebird::DisplayList list = litebird::DisplayList::build(root);
    litebird::BitmapRenderer bmp(w, h);
    bmp.clear(litebird::Color::white());
    bmp.render(list);
    return bmp;
}

const litebird::Color kRed{255, 0, 0, 255};
const litebird::Color kGreen{0, 255, 0, 255};
const litebird::Color kBlue{0, 0, 255, 255};
const litebird::Color kWhite{255, 255, 255, 255};
const litebird::Color kPage = kWhite;
const litebird::Color kBehind{0, 0, 139, 255};  // darkblue: a color behind the tiles

} // namespace

TEST(background_shorthand_paints_color_image_and_repeat) {
    using namespace litebird;
    const std::string uri = data_uri();
    // The shorthand's expander splits the value into the longhands; until
    // Phase 662 it *dropped* the repeat keyword, so `no-repeat` tiled.
    auto bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:8px;height:8px;background:#00008b url(" + uri + ") no-repeat}</style>"
        "<div id=t></div>", 40, 40);
    assert(bmp.get_pixel(0, 0) == kRed);     // the tile at 0% 0%
    assert(bmp.get_pixel(1, 1) == kWhite);
    assert(bmp.get_pixel(4, 4) == kBehind);  // no tiling past the first tile
    assert(bmp.get_pixel(7, 7) == kBehind);

    // `cover` inside the shorthand reaches `background-size` (an 8x8 area on
    // a 2x2 image scales by 4; sx = x * 2 / 8, so (4,4) is source (1,1)).
    bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:8px;height:8px;background:url(" + uri + ") cover}</style>"
        "<div id=t></div>", 40, 40);
    // Cover 8x8 from 2x2 is now bilinearly filtered; corners stay near pure.
    assert(bmp.get_pixel(0, 0) == kRed);
    {
        Color m = bmp.get_pixel(4, 1);
        assert(m.r < 160 && m.g > 90);
        Color n = bmp.get_pixel(4, 4);
        assert(n.r > 120 && n.g > 120 && n.b > 120);
        Color o = bmp.get_pixel(7, 7);
        assert(o.r > 200 && o.g > 200 && o.b > 200);
    }

    // The position pair in the shorthand: Phase 662 dropped it and the tile
    // stood at 0% 0% wherever the grammar put it; Phase 826 reads it, and
    // the 2x2 tile centers at (3, 3) of the 8px box.
    bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:8px;height:8px;background:url(" + uri + ") no-repeat 50% 50%}</style>"
        "<div id=t></div>", 40, 40);
    assert(bmp.get_pixel(0, 0) == kPage);  // off the tile now
    assert(bmp.get_pixel(3, 3) == kRed);   // the tile's red quadrant, centered
    assert(bmp.get_pixel(4, 4) == kWhite);  // its white quadrant
}
