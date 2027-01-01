// Phase 1773, finding 517: the glyf rasterizer is FreeType's, byte for byte.
//
// Since Phase 1773 the TrueType outline path scales points with FT_MulFix /
// FT_DivFix arithmetic, applies component transforms and point matching the
// way FreeType's loader does, and scan-converts with a port of ftgrays'
// INT64 line walker, DDA conic flattening and cell sweep. At integer pixel
// sizes and integer pen positions the coverage bytes therefore equal
// FreeType 2.13.2's unhinted grayscale masks — the oracle Chromium 131's
// masks were calibrated against in finding 517 (180 of 180 identical).
// The expected bytes below are FreeType 2.13.2's masks for these fixture
// glyphs (generated with freetype-py, FT_LOAD_NO_HINTING, NORMAL render);
// dims and bearings are its preset bitmap's (control-hull box).
TEST(glyf_rasterizer_matches_freetype) {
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
    auto require_cov = [&](const char* what, const litebird::GlyphBitmap& g,
                           int left, int top, int w, int h,
                           const std::vector<uint8_t>& expected) {
        auto fail = [&](const char* msg, long detail) {
            std::fprintf(stderr, "1773 %s: %s (%ld)\n", what, msg, detail);
            assert(false);
        };
        if (g.bearing_x != left) fail("bearing_x", g.bearing_x);
        if (g.bearing_y != top) fail("bearing_y", g.bearing_y);
        if (g.width != w) fail("width", g.width);
        if (g.height != h) fail("height", g.height);
        if (g.coverage.size() != expected.size()) {
            fail("coverage size", static_cast<long>(g.coverage.size()));
        }
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (g.coverage[i] != expected[i]) {
                fail("coverage byte", static_cast<long>(i));
            }
        }
    };

    litebird::TrueTypeFont curve;
    assert(curve.load_memory(read("tests/font/995-curve.ttf")));

    // 'O' at 20px: nested contours, dense curve coverage.
    require_cov("O@20", curve.rasterize_glyph('O', 20), 2, 15, 12, 16,
        {0,0,0,17,71,94,94,71,17,0,0,0,0,14,160,252,255,255,255,255,251,159,13,0,2,195,255,255,255,255,255,255,255,255,195,1,81,255,255,255,255,255,255,255,255,255,255,80,163,255,255,255,255,255,255,255,255,255,255,162,210,255,255,255,255,255,255,255,255,255,255,208,239,255,255,255,255,255,255,255,255,255,255,238,250,255,255,255,255,255,255,255,255,255,255,249,250,255,255,255,255,255,255,255,255,255,255,250,239,255,255,255,255,255,255,255,255,255,255,238,210,255,255,255,255,255,255,255,255,255,255,208,163,255,255,255,255,255,255,255,255,255,255,162,82,255,255,255,255,255,255,255,255,255,255,80,2,195,255,255,255,255,255,255,255,255,195,2,0,14,161,252,255,255,255,255,252,161,14,0,0,0,0,18,73,96,95,72,17,0,0,0});

    // 'S' at 20px: open curve terminals, the control hull wider than the ink.
    require_cov("S@20", curve.rasterize_glyph('S', 20), 3, 14, 9, 15,
        {0,0,0,0,4,33,34,4,0,0,0,34,154,240,166,151,139,49,0,51,243,255,251,61,0,0,0,0,98,255,255,255,248,90,0,0,0,1,123,247,255,255,248,11,0,0,0,0,38,227,255,213,2,0,0,0,0,0,145,203,25,0,0,0,0,0,81,236,20,0,0,0,0,11,174,255,248,20,0,0,0,0,110,255,255,255,202,25,0,0,0,29,217,255,255,255,215,3,0,0,0,8,255,255,255,233,8,0,0,0,0,255,255,255,32,0,0,0,0,0,255,255,255,0,0,0,0,0,0,103,103,103,0,0,0});

    // 'I' at 20px: straight stems with fractional edges (the 104 corners are
    // the exact-area rows a sampler rounds differently).
    require_cov("I@20", curve.rasterize_glyph('I', 20), 3, 15, 4, 16,
        {104,104,104,104,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,104,104,104,104});

    // Ahem 'X' at 20px: the full-em rectangle, every byte 255.
    litebird::TrueTypeFont ahem;
    assert(ahem.load_memory(read("tests/font/652-ahem-decoded.ttf")));
    {
        const auto g = ahem.rasterize_glyph('X', 20);
        assert(g.bearing_x == 0 && g.bearing_y == 16 && g.width == 20 && g.height == 20);
        assert(g.coverage.size() == 400);
        for (uint8_t v : g.coverage) {
            assert(v == 255);
        }
    }
}
