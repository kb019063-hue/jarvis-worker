// The horizontal sidebearing can differ from the glyf header's xMin. At an
// integer displacement the mask must keep every byte and move with the metric.
TEST(truetype_glyphs_honor_hmtx_left_sidebearings) {
    std::ifstream file("tests/font/652-ahem-decoded.ttf", std::ios::binary | std::ios::ate);
    assert(file);
    auto length = file.tellg();
    assert(length > 0);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(length));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), length);
    assert(file);
    auto u16 = [](const std::vector<uint8_t>& b, std::size_t p) -> uint16_t {
        assert(p + 2 <= b.size());
        return (static_cast<uint16_t>(b[p]) << 8) | b[p + 1];
    };
    auto u32 = [](const std::vector<uint8_t>& b, std::size_t p) -> uint32_t {
        assert(p + 4 <= b.size());
        return (static_cast<uint32_t>(b[p]) << 24) | (static_cast<uint32_t>(b[p + 1]) << 16) |
               (static_cast<uint32_t>(b[p + 2]) << 8) | b[p + 3];
    };
    auto table = [&](const char* tag) -> std::size_t {
        const auto n = u16(bytes, 4);
        for (uint16_t i = 0; i < n; ++i) {
            const std::size_t p = 12u + 16u * i;
            assert(p + 16 <= bytes.size());
            if (std::equal(tag, tag + 4, bytes.begin() + p)) return u32(bytes, p + 8);
        }
        assert(false);
        return 0;
    };
    const auto hmtx = table("hmtx"), hhea = table("hhea"), head = table("head");
    const auto upem = u16(bytes, head + 18);
    assert(upem % 8 == 0);
    litebird::TrueTypeFont base;
    assert(base.load_memory(bytes));
    const auto gid = base.glyph_index('X');
    const auto long_metrics = u16(bytes, hhea + 34);
    assert(gid != 0);
    const std::size_t metric = gid < long_metrics ? hmtx + 4u * gid + 2u
        : hmtx + 4u * long_metrics + 2u * (gid - long_metrics);
    const auto original = static_cast<int16_t>(u16(bytes, metric));
    const auto baseline = base.rasterize_glyph_index(gid, 16);
    assert(baseline.width > 0 && baseline.height > 0);
    assert(gid < long_metrics && gid > 0);
    const auto num_glyphs = u16(bytes, table("maxp") + 4);
    // Test both long metrics and the compact trailing bearing array. Repack
    // the existing table in place and make X the first trailing glyph.
    for (bool trailing : {false, true}) {
        auto packed = bytes;
        std::size_t selected = metric;
        if (trailing) {
            const uint16_t count = gid;
            const uint16_t advance = u16(bytes, hmtx + 4u * gid);
            packed[hhea + 34] = count >> 8;
            packed[hhea + 35] = count & 255;
            packed[hmtx + 4u * (count - 1)] = advance >> 8;
            packed[hmtx + 4u * (count - 1) + 1] = advance & 255;
            for (uint16_t g = count; g < num_glyphs; ++g) {
                const auto old = g < long_metrics ? hmtx + 4u * g + 2u
                    : hmtx + 4u * long_metrics + 2u * (g - long_metrics);
                const auto dest = hmtx + 4u * count + 2u * (g - count);
                const auto lsb = u16(bytes, old);
                packed[dest] = lsb >> 8;
                packed[dest + 1] = lsb & 255;
            }
            selected = hmtx + 4u * count;
        }
        for (const int direction : {-1, 1}) {
            auto modified = packed;
            const int16_t lsb = static_cast<int16_t>(original + direction * static_cast<int>(upem / 8));
            modified[selected] = static_cast<uint16_t>(lsb) >> 8;
            modified[selected + 1] = static_cast<uint16_t>(lsb) & 255;
            litebird::TrueTypeFont face;
            assert(face.load_memory(std::move(modified)));
            const auto actual = face.rasterize_glyph_index(gid, 16);
            assert(actual.bearing_x == baseline.bearing_x + 2 * direction);
            assert(actual.bearing_y == baseline.bearing_y);
            assert(actual.width == baseline.width && actual.height == baseline.height);
            assert(actual.coverage == baseline.coverage);
            assert(actual.advance == baseline.advance);
        }
    }
}
