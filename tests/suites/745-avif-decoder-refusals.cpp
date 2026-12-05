// Phase 745: what the AVIF decoder refuses rather than guessing at.
// A truncated container, a non-AVIF payload, and a tampered pixel stream
// must fail cleanly (nullptr or a full picture) — never crash, never a
// half-valid bitmap. Mirrors the make verify-avif refusal grade.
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

// solid_black_4x4 (4x4), the corpus fixture this suite mutilates.
static const char kAvifSolidBlack4x4[] =
    "0000001c667479706176696600000000617669666d6966316d696166000000ea6d657461000000000000002168646c72"
    "000000000000000070696374000000000000000000000000000000000e7069746d00000000000100000022696c6f6300"
    "00000044400001000100000000010e000100000000000000140000002369696e6600000000000100000015696e666502"
    "0000000001000061763031000000006a697072700000004b6970636f00000013636f6c726e636c780002000200068000"
    "00000c6176314381000c0000000014697370650000000000000004000000040000001070697869000000000308080800"
    "00001769706d610000000000000001000104818203840000001c6d64617412000a0518047d810832091000000007c824"
    "c662"
    ;

} // namespace

TEST(avif_decoder_refuses_truncated_and_non_avif_inputs) {
    using namespace litebird;
    auto avif = unhex(kAvifSolidBlack4x4);
    // A truncated container is refused, not decoded.
    auto cut = ImageDecoder::decode_bytes(avif.data(), avif.size() / 2, "image/avif");
    assert(cut == nullptr);
    // Not an AVIF at all stays the old answer.
    const uint8_t not_avif[] = {0, 1, 2, 3};
    assert(ImageDecoder::decode_bytes(not_avif, sizeof(not_avif), "image/avif") == nullptr);
    // A tampered pixel payload must never crash or return a half-valid bitmap.
    auto bad = unhex(kAvifSolidBlack4x4);
    if (bad.size() > 8) bad[bad.size() - 1] ^= 0xFF;
    auto img = ImageDecoder::decode_bytes(bad.data(), bad.size(), "image/avif");
    if (img != nullptr) { assert(img->width > 0 && img->height > 0); }
}
