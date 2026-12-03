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

TEST(background_image_sizes) {
    using namespace litebird;
    const std::string uri = data_uri();
    // `100% 100%`: one tile stretched over the 4x4 box; each source px takes
    // a 2x2 block (nearest: sx = x * 2 / 4).
    auto bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:4px;height:4px;background-image:url(" + uri + ");"
        "background-size:100% 100%;background-repeat:no-repeat}</style><div id=t></div>", 40, 40);
    assert(bmp.get_pixel(0, 0) == kRed);
    assert(bmp.get_pixel(2, 0) == kGreen);
    assert(bmp.get_pixel(0, 2) == kBlue);
    assert(bmp.get_pixel(2, 2) == kWhite);

    // `cover` on 8x4: the larger ratio is 4, the tile is 8x8, and the area
    // clips its bottom half — the blue/white rows never show. The nearest
    // mapping is sx = x * 2 / 8: the source's right column starts at x=4.
    bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:8px;height:4px;background-image:url(" + uri + ");"
        "background-size:cover}</style><div id=t></div>", 40, 40);
    assert(bmp.get_pixel(1, 1) == kRed);
    assert(bmp.get_pixel(4, 1) == kGreen);
    assert(bmp.get_pixel(1, 3) == kRed);
    assert(bmp.get_pixel(4, 3) == kGreen);
    assert(bmp.get_pixel(6, 0) == kGreen);

    // `contain` on 8x4: the smaller ratio is 2, the tile is 4x4, `repeat`
    // fills the rest of the row and the y offset (position 0%) leaves the
    // single row at the top.
    bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:8px;height:4px;background-color:#00008b;"
        "background-image:url(" + uri + ");background-size:contain}</style><div id=t></div>", 40, 40);
    assert(bmp.get_pixel(1, 1) == kRed);
    assert(bmp.get_pixel(3, 3) == kWhite);
    // The second tile, at x=4: the pattern again.
    assert(bmp.get_pixel(4, 0) == kRed);
    assert(bmp.get_pixel(7, 1) == kGreen);
    // Below the single tile row: the color behind.
    assert(bmp.get_pixel(0, 2) == kBlue);
}
