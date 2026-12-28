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

TEST(background_image_none_gradients_and_silent_loads) {
    using namespace litebird;
    const std::string uri = data_uri();
    // `none` after a url() in the same rule: the later declaration wins.
    auto bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:4px;height:4px;background-image:url(" + uri + ");"
        "background-image:none}</style><div id=t></div>", 40, 40);
    assert(bmp.get_pixel(0, 0) == kPage);

    // The linear gradient path is untouched (a solid gradient, the way the
    // gradient suite asserts its pixels: the interpolation runs over the px
    // centres, so a two-stop ramp has no exactly-pure row).
    bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:4px;height:4px;background-image:linear-gradient(#00008b,#00008b)}"
        "</style><div id=t></div>", 40, 40);
    assert(bmp.get_pixel(0, 0) == kBehind);
    assert(bmp.get_pixel(3, 3) == kBehind);

    // A url() the loader cannot decode paints nothing and takes nothing
    // down: the box keeps its background color.
    bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:4px;height:4px;background-color:#00008b;"
        "background-image:url(data:image/x-portable-pixmap;base64,bm90LWEtcHBt)}"
        "</style><div id=t></div>", 40, 40);
    assert(bmp.get_pixel(0, 0) == kBehind);

    // Rounded corners clip the tiles: with a 4px radius on an 8x8 box the
    // corner px (0.5, 0.5) is fully outside the corner arc, and a px two in
    // from the edge is fully inside.
    bmp = render_html(
        "<!doctype html><style>body{margin:0}\n"
        "#t{width:8px;height:8px;border-radius:4px;"
        "background-image:url(" + uri + ")}</style><div id=t></div>", 40, 40);
    assert(bmp.get_pixel(0, 0) == kPage);  // outside the rounded clip
    assert(bmp.get_pixel(2, 1) == kBlue);  // inside it
}
