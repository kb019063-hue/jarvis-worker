// Phase 653: what does not animate answers no animation, and the caller
// keeps painting the still answer it always painted.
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

TEST(gif_animation_rejects_what_does_not_animate) {
    using namespace litebird;
    // A single-frame GIF is a still image: decode_animation answers nothing.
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
