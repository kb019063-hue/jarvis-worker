// Phase 653: the composited decode the playback stands on. Delays stay raw
// (the normalizer is AnimatedImage's), disposal is reported per frame, a
// smaller frame is composited over what its predecessor left, and a
// restore-to-background rectangle comes back transparent.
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
