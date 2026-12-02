// Phase 653: the paint's clock is frozen for the oracles. `current_frame()`
// reads LITEBIRD_ANIMATION_CLOCK_MS once as an *elapsed* value, so a render
// answers the same frame whenever it runs, and a suite can hold the paint to
// frame 0 without racing the wall clock.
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
