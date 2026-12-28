// Phase 653: the loop conventions, written from the stream's fields. A
// NETSCAPE loop of 0 wraps for ever; N plays N + 1 times; no extension plays
// once; the last frame is held after the end — an image that finished
// animating does not go blank — and a negative elapsed answers frame 0.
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

constexpr uint32_t kRed = 0xFFFF0000;
constexpr uint32_t kGreen = 0xFF00FF00;
constexpr uint32_t kBlue = 0xFF0000FF;
constexpr uint32_t kTransparent = 0x00000000;

} // namespace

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

    // No extension: plays once, holds the last frame.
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
    // then holds: a 100 ms + 100 ms stream wraps at 400 ms and stays.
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
