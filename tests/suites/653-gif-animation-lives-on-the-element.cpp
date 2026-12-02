// Phase 653: where the animation lives and what that buys. The animation is
// the element's (Element::Rare — almost no <img> has one), not the box's:
// boxes are rebuilt on every relayout, and a box-carried animation would
// restart its clock each time. The document cache keeps one AnimatedImage per
// resolved URL — a data URI is its own immutable key — so two <img> of one
// source animate in phase, a rebuild finds the clock it started, and clearing
// the subresource caches empties it.
namespace {

std::vector<uint8_t> unhex(const char* hex) {
    const size_t n = std::strlen(hex);
    std::vector<uint8_t> out;
    out.reserve(n / 2);
    for (size_t i = 0; i + 1 < n; i += 2) {
        auto value = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            return c - 'A' + 10;
        };
        out.push_back(static_cast<uint8_t>((value(hex[i]) << 4) | value(hex[i + 1])));
    }
    return out;
}

static const char kTwoFramesInfiniteLoopB64[] =
    "R0lGODlhBAACAIEAAP8AAAD/AAAA/////yH/C05FVFNDQVBFMi4wAwEAAAAh+QQEBQAAACwAAAAABAACAAACA4RvBQAh+QQEBQAAACwAAAAABAACAAACA4xvBQA7";
static const char kNoExtensionOnePlayB64[] =
    "R0lGODlhBAACAIEAAP8AAAD/AAAA/////yH5BAQFAAAALAAAAAAEAAIAAAIDhG8FACH5BAQFAAAALAAAAAAEAAIAAAIDlG8FADs=";

constexpr uint32_t kRed = 0xFFFF0000;

} // namespace

TEST(gif_animation_lives_on_the_element_and_shares_through_the_document) {
    using namespace litebird;
    // Freeze first: the paint below must answer frame 0 whatever the wall
    // clock says. (The clock is read once per process; the suite that armed
    // it may not have run — this keeps the guarantee either way.)
    setenv("LITEBIRD_ANIMATION_CLOCK_MS", "0", 1);

    const std::string uri = std::string("data:image/gif;base64,") + kTwoFramesInfiniteLoopB64;
    auto doc = HtmlParser::parse(
        "<!doctype html><style>body{margin:0}</style>"
        "<img id=a src=\"" + uri + "\"><img id=b src=\"" + uri + "\">");
    StyleResolver resolver;
    auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
    assert(root);

    auto element_a = doc->get_element_by_id("a");
    auto element_b = doc->get_element_by_id("b");
    assert(element_a && element_b);
    // The animation is the element's; both elements of one source share it.
    auto animation_a = element_a->image_animation();
    auto animation_b = element_b->image_animation();
    assert(animation_a);
    assert(animation_b);
    assert(animation_a == animation_b); // one source, one clock, in phase

    auto find_box = [](const auto& self, const std::shared_ptr<LayoutBox>& box,
                       Element* wanted) -> std::shared_ptr<LayoutBox> {
        if (!box) return nullptr;
        if (box->node.get() == wanted) return box;
        for (const auto& child : box->children) {
            if (auto found = self(self, child, wanted)) return found;
        }
        return nullptr;
    };
    auto box_a = find_box(find_box, root, element_a.get());
    auto box_b = find_box(find_box, root, element_b.get());
    assert(box_a && box_b);
    // The box's still answer is frame 0 (decode_bytes), and the paint reads
    // the element's animation through the node — the box carries no animation
    // itself, so a relayout cannot restart the clock.
    assert(box_a->image && box_a->image->get_pixel(0, 0) == kRed);

    const DisplayList list = DisplayList::build(root);
    std::vector<uint32_t> painted;
    for (const auto& cmd : list.commands()) {
        std::visit([&](auto&& a) {
            using T = std::decay_t<decltype(a)>;
            if constexpr (std::is_same_v<T, DrawImageCommand>) {
                painted.push_back(a.image ? a.image->get_pixel(0, 0) : 0x1);
            }
        }, cmd);
    }
    assert(painted.size() >= 2);
    assert(painted[0] == kRed); // the frozen clock's frame 0
    assert(painted[1] == kRed);

    // A rebuild finds the same AnimatedImage: the clock does not restart.
    auto rebuilt = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
    assert(rebuilt);
    assert(doc->get_element_by_id("a")->image_animation() == animation_a);

    // A different source gets its own animation.
    auto doc2 = HtmlParser::parse(
        (std::string("<!doctype html><img id=x src=\"data:image/gif;base64,") +
         kNoExtensionOnePlayB64 + "\">").c_str());
    auto root2 = LayoutTree::build(doc2, resolver, 800.0f, 600.0f);
    assert(root2);
    auto animation_x = doc2->get_element_by_id("x")->image_animation();
    assert(animation_x);
    assert(animation_x != animation_a);

    // The document cache is subresource state: clearing it empties it.
    doc->clear_subresource_caches();
    bool in_cache = true;
    (void)doc->find_cached_animation(uri, in_cache);
    assert(!in_cache);
}
