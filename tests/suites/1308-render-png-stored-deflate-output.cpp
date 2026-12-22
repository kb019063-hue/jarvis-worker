// Phase 1308, finding 1308: an 800 by 600 PNG carries 1,920,600 raw
// scanline bytes through stored DEFLATE, before the PNG chunks are counted.
TEST(render_png_pins_the_800_by_600_stored_deflate_size) {
    using namespace litebird;

    constexpr int kWidth = 800;
    constexpr int kHeight = 600;
    ImageData image;
    image.width = kWidth;
    image.height = kHeight;
    image.pixels.assign(static_cast<std::size_t>(kWidth) * kHeight, 0xFFFFFFFFu);

    const auto png = ImageDecoder::encode_png(image);
    assert(!png.empty());

    // Each row starts with a filter byte and then has four bytes per pixel.
    const std::size_t raw_size =
        (1u + static_cast<std::size_t>(kWidth) * 4u) * static_cast<std::size_t>(kHeight);
    const std::size_t stored_blocks = (raw_size + 65534u) / 65535u;
    const std::size_t expected_zlib_size = raw_size + 5u * stored_blocks + 6u;

    // The PNG signature and IHDR occupy 33 bytes. The IDAT length and type
    // follow, and the zlib stream begins at byte 41.
    assert(png.size() >= 45u);
    assert(png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G');
    assert(png[16] == 0 && png[17] == 0 && png[18] == 0x03 && png[19] == 0x20);
    assert(png[20] == 0 && png[21] == 0 && png[22] == 0x02 && png[23] == 0x58);
    assert(png[37] == 'I' && png[38] == 'D' && png[39] == 'A' && png[40] == 'T');
    const std::size_t idat_size = (static_cast<std::size_t>(png[33]) << 24) |
                                  (static_cast<std::size_t>(png[34]) << 16) |
                                  (static_cast<std::size_t>(png[35]) << 8) |
                                  static_cast<std::size_t>(png[36]);
    assert(idat_size == expected_zlib_size);
    assert(png[41] == 0x78 && png[42] == 0x01);
    assert(png[43] == 0x00); // first non-final, stored DEFLATE block

    // The PNG has 57 bytes outside IDAT: signature, IHDR, IDAT framing and
    // CRC, and IEND. Pin the present 1,920,813-byte render output as well.
    assert(raw_size == 1'920'600u);
    assert(stored_blocks == 30u);
    assert(png.size() == 1'920'813u);
}
