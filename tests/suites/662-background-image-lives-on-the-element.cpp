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

TEST(background_image_lives_on_the_element_and_shares) {
    using namespace litebird;
    const std::string uri = data_uri();
    auto doc = HtmlParser::parse(
        "<!doctype html><style>body{margin:0}\n"
        "#a{width:4px;height:4px;background-image:url(" + uri + ")}\n"
        "#b{width:4px;height:4px;background-image:url(" + uri + ")}</style>"
        "<div id=a></div><div id=b></div>");
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 40.0f, 40.0f);
    auto root = LayoutTree::build(doc, resolver, 40.0f, 40.0f);
    assert(root);
    auto element_a = doc->get_element_by_id("a");
    auto element_b = doc->get_element_by_id("b");
    assert(element_a && element_b);
    auto image_a = element_a->background_images().empty() ? nullptr : element_a->background_images().front();
    assert(image_a && image_a->is_valid());
    assert(image_a->width == 2 && image_a->height == 2);
    // The source pixels, as the PPM wrote them (0xAARRGGBB).
    assert(image_a->get_pixel(0, 0) == 0xFFFF0000);
    assert(image_a->get_pixel(1, 0) == 0xFF00FF00);
    assert(image_a->get_pixel(1, 1) == 0xFFFFFFFF);
    // One URL, one decode: both elements share the document cache's answer.
    assert(!element_b->background_images().empty() && element_b->background_images().front() == image_a);

    // The pixels really land: both divs paint the same first tile (block
    // divs stack, so #b's begins where #a's 4px box ended).
    const DisplayList list = DisplayList::build(root);
    BitmapRenderer bmp(40, 40);
    bmp.clear(Color::white());
    bmp.render(list);
    assert(bmp.get_pixel(0, 0) == kRed);
    assert(bmp.get_pixel(1, 1) == kWhite);
    assert(bmp.get_pixel(0, 4) == kRed);
    assert(bmp.get_pixel(1, 5) == kWhite);

    // A rebuild re-finds the cached image, not a new decode.
    auto rebuilt = LayoutTree::build(doc, resolver, 40.0f, 40.0f);
    assert(rebuilt);
    assert(!doc->get_element_by_id("a")->background_images().empty() &&
           doc->get_element_by_id("a")->background_images().front() == image_a);

    // The cache is the document's subresource cache: clearing it empties it.
    bool in_cache = false;
    doc->find_cached_image(uri, in_cache);
    assert(in_cache);
    doc->clear_subresource_caches();
    doc->find_cached_image(uri, in_cache);
    assert(!in_cache);
}
