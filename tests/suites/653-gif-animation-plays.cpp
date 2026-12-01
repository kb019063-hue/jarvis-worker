// Phase 653, finding 653: an animated GIF plays — the viewer shows the frame
// the moment asks for.
//
// The GIF decoder could always composite every frame (disposal included), and
// the render path answered `decode_bytes` — frame 0, for ever. A looping
// banner painted its first frame and stayed there: the stream's whole second
// half was decoded and thrown away at paint time. What was missing was the
// playback itself — a clock the paint reads (`AnimatedImage::current_frame()`,
// a pure function of the elapsed time), the browser's delay normalization (a
// stored delay of 20 ms or less plays at 100 ms; the stream cannot say
// "faster than a hundredth of a second" usefully, and every browser paints
// such frames at 100 ms rather than strobing), and a repaint that happens
// when the frame changes and not only when script or input moves something.
//
// The clock is `steady_clock` when live, and `LITEBIRD_ANIMATION_CLOCK_MS` —
// an absolute *elapsed* value, read once — when frozen, so an oracle renders a
// chosen instant deterministically (tools/conformance/verify_gif_animation.py
// does, against tests/media/gif/corpus.json). Loop semantics, independently
// written here from the stream's fields: a NETSCAPE loop of 0 wraps forever;
// a loop of N plays N times after the first showing (N + 1 plays in all); no
// extension plays once; the last frame is held after the end — an image that
// finished animating does not go blank.
//
// The animation lives on the element (Element::Rare — almost no <img> has
// one), not on the LayoutBox: boxes are rebuilt on every relayout, and a
// box-carried animation would restart the clock each time. The box reads it
// through its node at paint time; the document cache (one AnimatedImage per
// resolved URL — a data URI is its own key) keeps two <img> of one source in
// phase and makes a rebuild find the clock it started.

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

std::vector<uint8_t> unhex(const char* hex) {
    std::vector<uint8_t> out;
    const size_t n = std::strlen(hex);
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

// Fixtures of tests/media/gif/corpus.json (made by
// tools/conformance/make_gif_corpus.py), embedded as bytes: the unit suites
// read no files. Each is a 4x2 canvas on the palette red(0) green(1) blue(2)
// white(3).
static const char kTwoFramesInfiniteLoop[] =
    "47494638396104000200810000ff000000ff000000ffffff"
    "ff21ff0b4e45545343415045322e30030100000021f90404"
    "050000002c0000000004000200000203846f050021f90404"
    "050000002c00000000040002000002038c6f05003b";

static const char kNoExtensionOnePlay[] =
    "47494638396104000200810000ff000000ff000000ffffff"
    "ff21f90404050000002c0000000004000200000203846f05"
    "0021f90404050000002c0000000004000200000203946f05"
    "003b";

static const char kFastDelayNormalized[] =
    "47494638396104000200810000ff000000ff000000ffffff"
    "ff21ff0b4e45545343415045322e30030100000021f90404"
    "010000002c0000000004000200000203846f050021f90404"
    "010000002c00000000040002000002038c6f05003b";

static const char kRestoreToBackground[] =
    "47494638396104000200810000ff000000ff000000ffffff"
    "ff21ff0b4e45545343415045322e30030100000021f90408"
    "050000002c0000000004000200000203846f050021f90400"
    "050000002c00000000020002000002028c53003b";

// The same fixtures as base64, for pages whose <img> carries a data URI.
static const char kTwoFramesInfiniteLoopB64[] =
    "R0lGODlhBAACAIEAAP8AAAD/AAAA/////yH/C05FVFNDQVBFMi4wAwEAAAAh+QQEBQAAACwAAAAABAACAAACA4RvBQAh+QQEBQAAACwAAAAABAACAAACA4xvBQA7";
static const char kNoExtensionOnePlayB64[] =
    "R0lGODlhBAACAIEAAP8AAAD/AAAA/////yH5BAQFAAAALAAAAAAEAAIAAAIDhG8FACH5BAQFAAAALAAAAAAEAAIAAAIDlG8FADs=";

constexpr uint32_t kRed = 0xFFFF0000;
constexpr uint32_t kGreen = 0xFF00FF00;
constexpr uint32_t kBlue = 0xFF0000FF;
constexpr uint32_t kTransparent = 0x00000000;

} // namespace

// The paint sites answer `current_frame()`, which freezes its clock from the
// environment on first use. Freeze it at elapsed 0 for the whole process, so
// every `current_frame()` a suite paints answers frame 0 deterministically.
TEST(gif_animation_freezes_the_paint_clock_for_the_process) {
    using namespace litebird;
    setenv("LITEBIRD_ANIMATION_CLOCK_MS", "0", 1);
    auto bytes = unhex(kTwoFramesInfiniteLoop);
    auto animation = ImageDecoder::decode_animation(bytes.data(), bytes.size(), "image/gif");
    assert(animation);
    // With elapsed frozen at 0, the paint answer is frame 0's pixels.
    assert(animation->current_frame()->get_pixel(0, 0) == kRed);
    assert(animation->current_frame()->get_pixel(3, 1) == kRed);
}

TEST(gif_decoder_answers_every_composited_frame) {
    using namespace litebird;
    auto bytes = unhex(kTwoFramesInfiniteLoop);
    GifDecodeResult decoded = GifDecoder::decode_frames(bytes.data(), bytes.size());
    assert(decoded.ok());
    assert(decoded.width == 4 && decoded.height == 2);
    assert(decoded.frames.size() == 2);
    assert(decoded.loop_count == 0);
    assert(decoded.has_loop_extension);
    // Delays are the raw stream values: 5 hundredths of a second is 50 ms.
    assert(decoded.frames[0].delay_ms == 50);
    assert(decoded.frames[1].delay_ms == 50);
    // Frame 0 is all red; frame 1 is all green; both are full canvases.
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 4; ++x) {
            assert(decoded.frames[0].image->get_pixel(x, y) == kRed);
            assert(decoded.frames[1].image->get_pixel(x, y) == kGreen);
        }
    }
    assert(decoded.frames[0].width == 4 && decoded.frames[0].height == 2);

    // Restore-to-background: frame 1 only paints its own rectangle, and the
    // rectangle frame 0 disposed to the background stays transparent.
    auto restore = unhex(kRestoreToBackground);
    GifDecodeResult disposed = GifDecoder::decode_frames(restore.data(), restore.size());
    assert(disposed.ok());
    assert(disposed.frames.size() == 2);
    assert(disposed.frames[0].disposal == GifDisposal::RestoreToBackground);
    assert(disposed.frames[1].left == 0 && disposed.frames[1].top == 0);
    assert(disposed.frames[1].width == 2 && disposed.frames[1].height == 2);
    for (int x = 0; x < 2; ++x) {
        assert(disposed.frames[1].image->get_pixel(x, 0) == kGreen);
        assert(disposed.frames[1].image->get_pixel(x, 1) == kGreen);
    }
    for (int x = 2; x < 4; ++x) {
        assert(disposed.frames[1].image->get_pixel(x, 0) == kTransparent);
        assert(disposed.frames[1].image->get_pixel(x, 1) == kTransparent);
    }
}

TEST(gif_animation_normalizes_too_fast_delays) {
    using namespace litebird;
    // The stream's delays, as the decoder keeps them.
    assert(normalized_frame_delay_ms(0) == 100);
    assert(normalized_frame_delay_ms(10) == 100);
    assert(normalized_frame_delay_ms(20) == 100);
    assert(normalized_frame_delay_ms(21) == 21);
    assert(normalized_frame_delay_ms(50) == 50);
    assert(normalized_frame_delay_ms(100) == 100);

    // The 10 ms fixture plays at 100 ms a frame; the 50 ms one is kept as is.
    auto fast = unhex(kFastDelayNormalized);
    auto animation = ImageDecoder::decode_animation(fast.data(), fast.size(), "image/gif");
    assert(animation);
    assert(animation->delays_ms.size() == 2);
    assert(animation->delays_ms[0] == 100 && animation->delays_ms[1] == 100);
    auto normal_bytes = unhex(kTwoFramesInfiniteLoop);
    auto normal = ImageDecoder::decode_animation(normal_bytes.data(), normal_bytes.size(), "image/gif");
    assert(normal);
    assert(normal->delays_ms[0] == 50 && normal->delays_ms[1] == 50);

    // And the playback answers differently because of it: on the normalized
    // (200 ms) clock, elapsed 100 has just entered frame 1 and elapsed 250 is
    // back inside frame 0's half — on a raw 20 ms loop, 100 would be frame 0
    // again and 250 frame 1. The instants tell the two clocks apart.
    assert(animation->frame_index_at(0) == 0);
    assert(animation->frame_index_at(100) == 1);
    assert(animation->frame_index_at(150) == 1);
    assert(animation->frame_index_at(250) == 0);
}

TEST(gif_animation_loop_semantics) {
    using namespace litebird;
    // Infinite loop (NETSCAPE loop 0), 50 ms + 50 ms: it wraps, and wraps
    // again far out.
    auto bytes = unhex(kTwoFramesInfiniteLoop);
    auto looping = ImageDecoder::decode_animation(bytes.data(), bytes.size(), "image/gif");
    assert(looping);
    assert(looping->has_loop_extension && looping->loop_count == 0);
    assert(looping->frame_index_at(0) == 0);
    assert(looping->frame_index_at(49) == 0);
    assert(looping->frame_index_at(50) == 1);
    assert(looping->frame_index_at(99) == 1);
    assert(looping->frame_index_at(100) == 0);
    assert(looping->frame_index_at(1234) == 0);  // 1234 % 100 = 34
    assert(looping->frame_index_at(12345) == 0); // 12345 % 100 = 45
    assert(looping->frame_index_at(12355) == 1); // 12355 % 100 = 55

    // No extension: plays once, holds the last frame. An image that finished
    // animating does not go blank.
    auto once = unhex(kNoExtensionOnePlay);
    auto single = ImageDecoder::decode_animation(once.data(), once.size(), "image/gif");
    assert(single);
    assert(!single->has_loop_extension);
    assert(single->frame_index_at(0) == 0);
    assert(single->frame_index_at(50) == 1);
    assert(single->frame_index_at(100) == 1);
    assert(single->frame_index_at(9999) == 1);
    assert(single->frame_index_at(-1) == 0); // a clock that has not started

    // NETSCAPE loop 1 plays twice (the first showing plus one repeat) and
    // then holds: the 100 ms + 100 ms fixture wraps at 400 ms and stays.
    GifDecodeResult twice = GifDecoder::decode_frames(bytes.data(), bytes.size());
    (void)twice;
    auto replay = std::make_shared<AnimatedImage>();
    replay->frames.push_back(std::make_shared<ImageData>());
    replay->frames.push_back(std::make_shared<ImageData>());
    replay->delays_ms = {100, 100};
    replay->loop_count = 1;
    replay->has_loop_extension = true;
    assert(replay->total_duration_ms() == 200);
    assert(replay->frame_index_at(0) == 0);
    assert(replay->frame_index_at(150) == 1);
    assert(replay->frame_index_at(200) == 0); // the repeat begins
    assert(replay->frame_index_at(300) == 1);
    assert(replay->frame_index_at(400) == 1); // played twice; held
    assert(replay->frame_index_at(5000) == 1);
}

TEST(gif_animation_rejects_what_does_not_animate) {
    using namespace litebird;
    // A single-frame GIF is a still image: decode_animation answers nothing,
    // and the caller keeps painting decode_bytes' one frame.
    const uint8_t still[] = {
        'G', 'I', 'F', '8', '9', 'a', 4, 0, 2, 0, 0x80, 0, 0,
        0xFF, 0, 0, 0, 0xFF, 0,                       // red, green
        0x21, 0xF9, 0x04, 0x04, 5, 0, 0, 0, 0,        // 50 ms, disposal 1
        0x2C, 0, 0, 0, 0, 4, 0, 2, 0, 0,              // full 4x2
        2, 3, 0x84, 0x6F, 0x05, 0,                    // LZW: eight 0 indices
        0x3B,
    };
    assert(!ImageDecoder::decode_animation(still, sizeof(still), "image/gif"));
    // A non-GIF answers nothing too: today only a GIF animates. (The bytes
    // past the signature, so the refusal is about the stream, not the name.)
    auto not_gif = unhex(kTwoFramesInfiniteLoop);
    assert(!ImageDecoder::decode_animation(not_gif.data() + 6, not_gif.size() - 6, "image/gif"));
}

TEST(gif_animation_lives_on_the_element_and_shares_through_the_document) {
    using namespace litebird;
    // Freeze first: the paint below must answer frame 0 whatever the wall
    // clock says. (The clock is read once per process; the suite above armed
    // it, and this keeps the guarantee even if this suite runs alone.)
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
    // The animation is the element's, in Rare: the box carries none.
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
