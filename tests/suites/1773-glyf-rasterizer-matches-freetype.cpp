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
//
// Phase 1774 (same task, same suite): the fractional entry points take the
// size in 26.6 units and a subpixel pen phase, the values Skia's FreeType
// scaler receives. The size conversion is Skia's `(int)(float32(size) *
// 64)`; the phase is the pen fraction quantized to quarters, round half
// up, applied as a translation of the scaled outline (FreeType's
// FT_Set_Transform). Chromium 131's canvas masks at 13.3333px and at
// quarter-pixel offsets equal FreeType's masks at 853/64px with those
// translations, measured for this phase; the goldens below are FreeType's.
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

    // Fractional size and pen phase (Phase 1774): the curve face's 'O' at
    // 853/64px -- the size Chromium requests for CSS 13.3333px -- translated
    // by a quarter and three-quarter pixel. FreeType's masks via
    // FT_Set_Transform, FT_LOAD_NO_HINTING.
    {
        const uint16_t gid = curve.glyph_index('O');
        assert(gid != 0);
        require_cov("O@853+16", curve.rasterize_glyph_index26(gid, 853, 16), 1, 10, 9, 11,
            {0,0,49,124,147,130,65,0,0,0,111,255,255,255,255,255,150,0,14,247,255,255,255,255,255,255,45,70,255,255,255,255,255,255,255,109,98,255,255,255,255,255,255,255,138,105,255,255,255,255,255,255,255,144,92,255,255,255,255,255,255,255,132,54,255,255,255,255,255,255,255,93,2,224,255,255,255,255,255,245,21,0,54,220,255,255,255,234,81,0,0,0,1,41,63,48,5,0,0});
        require_cov("O@853+48", curve.rasterize_glyph_index26(gid, 853, 48), 2, 10, 9, 11,
            {0,10,95,140,144,107,19,0,0,19,218,255,255,255,255,236,42,0,133,255,255,255,255,255,255,173,0,198,255,255,255,255,255,255,237,0,226,255,255,255,255,255,255,255,10,233,255,255,255,255,255,255,255,16,220,255,255,255,255,255,255,254,5,182,255,255,255,255,255,255,221,0,99,255,255,255,255,255,255,138,0,2,148,252,255,255,255,175,12,0,0,0,17,58,61,24,0,0,0});
        // The conversions themselves: Skia's truncating size scale and the
        // quarter-pixel phase split, ties rounding up, 64 wrapping cells.
        assert(litebird::FontRenderer::size26_from_px(13.3333f) == 853);
        assert(litebird::FontRenderer::size26_from_px(16.0f) == 1024);
        assert(litebird::FontRenderer::size26_from_px(13.5f) == 864);
        int64_t cell = -1;
        int phase = -1;
        litebird::FontRenderer::pen_cell_phase26(10.0f, cell, phase);
        assert(cell == 10 && phase == 0);
        litebird::FontRenderer::pen_cell_phase26(10.125f, cell, phase);
        assert(cell == 10 && phase == 16);
        litebird::FontRenderer::pen_cell_phase26(10.99f, cell, phase);
        assert(cell == 11 && phase == 0);
        litebird::FontRenderer::pen_cell_phase26(-0.3f, cell, phase);
        assert(cell == -1 && phase == 48);
    }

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
