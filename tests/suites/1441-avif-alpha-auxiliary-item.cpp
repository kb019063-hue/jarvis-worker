// Phase 1441: an AVIF's alpha auxiliary item reaches the pixels.
//
// The fixture is `alpha_checker_16x16` of tests/media/avif/corpus.json,
// embedded as bytes: the unit suites read no files. Its container is a real
// libavif two-item file — the primary `av01` item carries the colour, and a
// second `av01` item carries the alpha as a monochrome AV1 still whose `auxC`
// names the alpha URN and whose `iref` box of type `auxl` points at the
// primary. The suite grades the compositing the alpha path must do, and the
// refusals a tampered alpha must meet, against the same rules the
// verify-avif oracle grades the corpus with.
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

// alpha_checker_16x16: 16x16, an opaque top-left and bottom-right quadrant
// over transparent top-right and bottom-left ones; the colour is a gentle
// gradient (40 + 9x, 30 + 7y, 90 + 5x + 3y). The two-item container: item 1
// is the colour, item 2 the alpha (urn:mpeg:mpegB:cicp:systems:auxiliary:
// alpha, referenced from the auxl iref box). Byte offsets the mutations use:
//   191     the alpha item's infe item_type ("av01")
//   222     the auxl reference's from_id (2)
//   336     the auxC box's 32-bit size word
//   390     the last byte of the auxC URN ("...alpha")
//   131-135 the alpha item's iloc extent length
static const char kAlphaChecker16x16[] =
    "00000020667479706176696600000000617669666d6966316d6961664d413142000001866d657461000000000000002168646c7200000000"
    "0000000070696374000000000000000000000000000000000e7069746d0000000000010000002c696c6f6300000000440000020001000000"
    "01000001ae0000003a000200000001000001e80000007a0000004269696e660000000000020000001a696e66650200000000010000617630"
    "31436f6c6f72000000001a696e6665020000000002000061763031416c706861000000001a69726566000000000000000e6175786c000200"
    "010001000000c3697072700000009d6970636f00000014697370650000000000000010000000100000001070697869000000000308080800"
    "00000c6176314381000c0000000013636f6c726e636c780001000d0006800000000e706978690000000001080000000c6176314381001c00"
    "00000038617578430000000075726e3a6d7065673a6d706567423a636963703a73797374656d733a617578696c696172793a616c70686100"
    "0000001e69706d6100000000000000020001040102830400020401058607000000bc6d64617412000a06180cffd81080322e10c000004000"
    "efeae72a8958147f2c31e583da543e869722cc863f8c808ccd87f31b2f47214e68a3f3735cf55bc012000a05180cffd854326f10c0000100"
    "07a8537895d3ad780e3e8bde49c3dbbaf06e7119ea4318f9ed685fbcf20e46d06be32551c60f3dd8497695879e0b02757e87c7cc0eec4e17"
    "6a82326199454f0ca597b808a49e46d7f10d91d71a5a92cef8a3aeccbae40c1e7cf4720a1d1dc4bb1482056268d7b0695cd8"
    ;

// The colour stream is lossy, so the composited RGB may miss the gradient by
// the corpus tolerance (max_channel_diff 8); the alpha plane it composited
// from is a lossy monochrome AV1 too, so far corners can sit a step off 255.
void expect_rgba(const litebird::ImageData& img, int x, int y,
                 int r, int g, int b, uint8_t a, int rgb_slack) {
    // ImageData::pixels is one 0xAARRGGBB word per pixel.
    const uint32_t px = img.pixels[static_cast<size_t>(y) * img.width + x];
    assert(std::abs(int((px >> 16) & 0xFF) - r) <= rgb_slack);
    assert(std::abs(int((px >> 8) & 0xFF) - g) <= rgb_slack);
    assert(std::abs(int(px & 0xFF) - b) <= rgb_slack);
    assert(int((px >> 24) & 0xFF) == int(a));
}

void expect_alpha(const litebird::ImageData& img, int x, int y, uint8_t a) {
    const uint32_t px = img.pixels[static_cast<size_t>(y) * img.width + x];
    assert(int((px >> 24) & 0xFF) == int(a));
}

std::vector<uint8_t> with_byte(const std::vector<uint8_t>& data, size_t off, uint8_t value) {
    std::vector<uint8_t> out = data;
    out[off] = value;
    return out;
}

std::vector<uint8_t> with_be32(const std::vector<uint8_t>& data, size_t off, uint32_t value) {
    std::vector<uint8_t> out = data;
    out[off + 0] = static_cast<uint8_t>(value >> 24);
    out[off + 1] = static_cast<uint8_t>(value >> 16);
    out[off + 2] = static_cast<uint8_t>(value >> 8);
    out[off + 3] = static_cast<uint8_t>(value);
    return out;
}

} // namespace

TEST(the_alpha_auxiliary_item_reaches_the_pixels_and_the_tampered_ones_are_refused) {
    using namespace litebird;
    const auto avif = unhex(kAlphaChecker16x16);

    // The alpha composites its luma into the picture: the opaque quadrants
    // carry the gradient with an alpha of 255; the transparent ones carry a
    // zero alpha. The RGB is graded only where alpha is 255 — the colour
    // stream is lossy, and a transparent pixel's colour is whatever the
    // lossy stream says it is. The alpha itself is exact: the same bytes
    // graded against the libheif reference scored max_diff 6 overall with
    // the alpha channel matching it sample for sample.
    const auto img = ImageDecoder::decode_bytes(avif.data(), avif.size(), "image/avif");
    assert(img != nullptr);
    assert(img->width == 16 && img->height == 16);
    expect_rgba(*img, 0, 0, 40, 30, 90, 255, 8);
    expect_rgba(*img, 8, 8, 112, 86, 154, 255, 8);
    expect_alpha(*img, 8, 0, 0);
    expect_alpha(*img, 0, 8, 0);

    // Both alpha states really occur, and the alpha stream's lossy steps at
    // the quadrant edges stay within a step or two of the intended 0 and 255
    // (the engine's answer matches the libheif reference's alpha exactly).
    size_t transparent = 0, opaque = 0;
    for (const uint32_t px : img->pixels) {
        const uint8_t a = uint8_t(px >> 24);
        if (a <= 2) transparent += 1;
        if (a >= 253) opaque += 1;
    }
    assert(transparent == 128 && opaque == 128);

    // The URN's last byte moves "…alpha" to "…alphb": a well-formed auxC of
    // some other auxiliary kind. The file then has no alpha at all — the
    // decode succeeds, and every pixel is opaque.
    const auto other_urn = with_byte(avif, 390, 'b');
    const auto img_other_urn = ImageDecoder::decode_bytes(other_urn.data(), other_urn.size(), "image/avif");
    assert(img_other_urn != nullptr);
    assert(img_other_urn->width == 16 && img_other_urn->height == 16);
    for (const uint32_t px : img_other_urn->pixels)
        assert((px >> 24) == 0xFF);

    // The auxC size word shrinks from 56 to 3: less than its version word. A
    // malformed auxC is refused rather than read as "no auxiliary type".
    const auto cut_auxc = with_be32(avif, 336, 3);
    assert(ImageDecoder::decode_bytes(cut_auxc.data(), cut_auxc.size(), "image/avif") == nullptr);

    // The auxl reference's from_id moves 2 -> 3: an item the file has not.
    // Nothing alpha is reachable, the decode succeeds, the pixels are opaque.
    const auto severed_ref = with_byte(avif, 222, 3);
    const auto img_severed = ImageDecoder::decode_bytes(severed_ref.data(), severed_ref.size(), "image/avif");
    assert(img_severed != nullptr);
    for (const uint32_t px : img_severed->pixels)
        assert((px >> 24) == 0xFF);

    // The alpha item's infe item_type moves "av01" -> "xv01": an auxiliary
    // image the engine has no decoder for is unsupported, not skipped.
    const auto not_av01 = with_byte(avif, 191, 'x');
    assert(ImageDecoder::decode_bytes(not_av01.data(), not_av01.size(), "image/avif") == nullptr);

    // The alpha item's iloc extent length drops to 0: the item is referenced
    // and typed but holds no bytes, which is malformed.
    const auto nowhere = with_be32(avif, 131, 0);
    assert(ImageDecoder::decode_bytes(nowhere.data(), nowhere.size(), "image/avif") == nullptr);
}
