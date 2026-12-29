// Phase 1640, finding 1640: Type 2 endchar/seac composes a base and an
// accent through the existing CFF transform and edge pipeline. The operands
// are StandardEncoding character codes, resolved through the font's charset;
// they are not glyph IDs. Custom charset formats 0, 1 and 2 and the
// predefined ISOAdobe charset are covered by fontTools-written fixtures.
// The width-bearing five-operand form draws the same outline as the
// four-operand form. StandardEncoding's unassigned slots name .notdef/SID 0,
// including code 255, and are checked with a visible .notdef component.
// Self, nested, missing-name, fractional-code and out-of-range seacs draw
// nothing rather than recursing or drawing a partial composite. CID-keyed and
// CFF2 seac remains outside this slice.
TEST(cff_seac_composes_base_and_accent) {
    auto read = [](const char* name) {
        std::ifstream f(name, std::ios::binary | std::ios::ate);
        assert(f);
        const auto size = f.tellg();
        assert(size > 0);
        std::vector<uint8_t> b(static_cast<std::size_t>(size));
        f.seekg(0);
        f.read(reinterpret_cast<char*>(b.data()), size);
        assert(f);
        return b;
    };
    std::size_t checks = 0;
    auto require = [&](bool yes, int line) {
        ++checks;
        if (!yes) {
            std::cerr << "seac check " << checks << " failed at suite line " << line << "\n";
            assert(yes);
        }
    };

    litebird::TrueTypeFont f0, f1, f2, fiso, negative;
    require(f0.load_memory(read("tests/font/1640-seac-format0.otf")), __LINE__);
    require(f1.load_memory(read("tests/font/1640-seac-format1.otf")), __LINE__);
    require(f2.load_memory(read("tests/font/1640-seac-format2.otf")), __LINE__);
    require(fiso.load_memory(read("tests/font/1640-seac-isoadobe.otf")), __LINE__);
    require(negative.load_memory(read("tests/font/1640-seac-negative.otf")), __LINE__);

    std::ifstream oracle_file("tests/font/1640-seac-oracle.json");
    assert(oracle_file);
    const std::string oracle_text((std::istreambuf_iterator<char>(oracle_file)),
                                  std::istreambuf_iterator<char>());
    auto oracle_number = [&](const std::string& section, const std::string& glyph,
                             const std::string& field) {
        const std::size_t sec = oracle_text.find("\"" + section + "\": {");
        assert(sec != std::string::npos);
        const std::string key = "\"" + glyph + "\": {";
        const std::size_t at = oracle_text.find(key, sec);
        assert(at != std::string::npos);
        const std::string field_key = "\"" + field + "\": ";
        const std::size_t field_at = oracle_text.find(field_key, at);
        assert(field_at != std::string::npos);
        const std::size_t value_at = field_at + field_key.size();
        return std::strtod(oracle_text.c_str() + value_at, nullptr);
    };
    auto check_oracle_bounds = [&](litebird::TrueTypeFont& face, uint32_t cp,
                                   const char* section, const char* glyph, int px) {
        const double scale = static_cast<double>(px) / 1000.0;
        const double x0 = oracle_number(section, glyph, "xMin");
        const double y0 = oracle_number(section, glyph, "yMin");
        const double x1 = oracle_number(section, glyph, "xMax");
        const double y1 = oracle_number(section, glyph, "yMax");
        const int want_x = static_cast<int>(std::floor(x0 * scale));
        const int want_w = static_cast<int>(std::ceil(x1 * scale)) - want_x;
        const int want_y = static_cast<int>(std::ceil(y1 * scale));
        const int want_h = want_y - static_cast<int>(std::floor(y0 * scale));
        const auto got = face.rasterize_glyph(cp, px);
        require(got.width == want_w && got.height == want_h, __LINE__);
        require(got.bearing_x == want_x && got.bearing_y == want_y, __LINE__);
        require(got.coverage.size() == static_cast<std::size_t>(want_w * want_h), __LINE__);
        long ink = 0;
        for (const uint8_t v : got.coverage) ink += v;
        require(ink > 0, __LINE__);
    };

    // Format 0 proves the code-to-name lookup and both endchar arities. e is
    // gid 1 here, so treating 101 as a glyph ID cannot accidentally pass.
    for (const int px : {20, 40}) {
        check_oracle_bounds(f0, 0xE9, "format0", "eacute", px);
        const auto plain = f0.rasterize_glyph(0xE9, px);
        const auto with_width = f0.rasterize_glyph(0xEA, px);
        require(plain.width == with_width.width && plain.height == with_width.height, __LINE__);
        require(plain.bearing_x == with_width.bearing_x &&
                plain.bearing_y == with_width.bearing_y, __LINE__);
        require(plain.coverage == with_width.coverage, __LINE__);
    }
    // The other charset encodings and the predefined charset have the same
    // independent fontTools bounds, with the accent outside the base so a
    // missing component cannot be hidden by the base's ink box.
    for (const int px : {20, 40}) {
        check_oracle_bounds(f1, 0xC0, "format1", "AB", px);
        check_oracle_bounds(f2, 0xC0, "format2", "AB", px);
        check_oracle_bounds(fiso, 0xE9, "isoadobe", "eacute", px);
    }

    // Negative controls: A is a valid B+C composition, proving this face
    // loads and can draw seac. AB nests a seac in A; e is self-referential;
    // the remaining controls have no resolvable, valid component.
    const auto valid_negative = negative.rasterize_glyph(0xE000, 20);
    require(valid_negative.width > 0 && valid_negative.height > 0 &&
            !valid_negative.coverage.empty(), __LINE__);
    for (const uint32_t cp : {0xE001u, 0xE002u, 0xE003u, 0xE004u, 0xE005u}) {
        const auto empty = negative.rasterize_glyph(cp, 20);
        require(empty.width == 0 && empty.height == 0 && empty.coverage.empty(), __LINE__);
    }

    // Appendix B maps the unassigned StandardEncoding slots to .notdef/SID 0,
    // including code 255. The visible .notdef in this face makes both lookups
    // observable; fontTools' oracle includes that component in these bounds.
    for (const int px : {20, 40}) {
        check_oracle_bounds(negative, 0xE006, "negative", "notdef1", px);
        check_oracle_bounds(negative, 0xE007, "negative", "notdef255", px);
    }
    require(negative.rasterize_glyph(0xE006, 20).coverage ==
            negative.rasterize_glyph(0xE007, 20).coverage, __LINE__);

    // Ordinary CFF, CID-keyed CFF and CFF2 faces still load through the same
    // entry point after the new charset state is added.
    litebird::TrueTypeFont ordinary, cid, cff2;
    require(ordinary.load_memory(read("tests/font/995-curve.otf")), __LINE__);
    require(cid.load_memory(read("tests/font/1042-cid-curve.otf")), __LINE__);
    require(cff2.load_memory(read("tests/font/1097-cff2-curve.otf")), __LINE__);
    require(!ordinary.rasterize_glyph('I', 20).coverage.empty(), __LINE__);
    require(!cid.rasterize_glyph('I', 20).coverage.empty(), __LINE__);
    require(!cff2.rasterize_glyph('I', 20).coverage.empty(), __LINE__);
    (void)checks;
}
