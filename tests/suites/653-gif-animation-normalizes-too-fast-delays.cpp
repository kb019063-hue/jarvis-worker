// Phase 653: a stored delay of 20 ms or less plays at 100 ms. The stream
// stores hundredths of a second, so "as fast as possible" (0) and one
// hundredth (10 ms) both land under the ceiling, and every browser paints
// such frames at 100 ms rather than strobing.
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
