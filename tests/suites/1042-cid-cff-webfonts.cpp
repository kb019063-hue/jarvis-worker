// Phase 1042, finding 1042: CID-keyed CFF outlines reach the glyph pipeline.
// A CID-keyed OTTO face -- a Top DICT with ROS, no Private of its own, an
// FDArray of Font DICTs each carrying a Private DICT, an FDSelect naming
// each glyph's FD in format 0 or format 3 -- loads and rasterizes its own
// Type 2 charstrings through the same edge pipeline a name-keyed CFF feeds.
// The one-FD face, the name-keyed 995 face and the TrueType twin rasterize
// byte-identically, whichever FDSelect format names the glyphs; the two-FD
// face proves per-FD Private DICTs and Local Subrs (O's and S's whole
// outlines live in FD 1's subroutines); Ahem, CID-keyed, rasterizes the
// TrueType Ahem byte for byte across the printable ASCII range; a Font DICT
// FontMatrix override doubles the ink box; a self-calling FD subroutine
// renders nothing under the depth guard while its FD neighbours draw; and a
// six-file refusal corpus refuses the face instead of drawing from it.
TEST(cid_cff_webfonts_reach_the_glyph_pipeline) {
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
            std::cerr << "CID check " << checks << " failed at suite line " << line << "\n";
            assert(yes);
        }
    };

    litebird::TrueTypeFont cid, plain, twin, twofd, twofd0, matrix, ahem_cid, ahem_ttf;
    require(cid.load_memory(read("tests/font/1042-cid-curve.otf")), __LINE__);
    require(plain.load_memory(read("tests/font/995-curve.otf")), __LINE__);
    require(twin.load_memory(read("tests/font/995-curve.ttf")), __LINE__);
    require(twofd.load_memory(read("tests/font/1042-cid-two-fd.otf")), __LINE__);
    require(twofd0.load_memory(read("tests/font/1042-cid-two-fd-fd0.otf")), __LINE__);
    require(matrix.load_memory(read("tests/font/1042-cid-matrix.otf")), __LINE__);
    require(ahem_cid.load_memory(read("tests/font/1042-cid-ahem.otf")), __LINE__);
    require(ahem_ttf.load_memory(read("tests/font/652-ahem-decoded.ttf")), __LINE__);

    // -- The CID face is its name-keyed and TrueType twins, byte for byte. --
    // The same outlines, the same FontMatrix, the same rasterizer: whichever
    // FDSelect format names a glyph cannot change the answer.
    for (const int px : {20, 40}) {
        for (const char glyph : {'I', 'O', 'S'}) {
            const auto a = cid.rasterize_glyph(glyph, px);
            const auto b = plain.rasterize_glyph(glyph, px);
            const auto c = twin.rasterize_glyph(glyph, px);
            const auto d = twofd.rasterize_glyph(glyph, px);
            const auto e = twofd0.rasterize_glyph(glyph, px);
            require(a.width == b.width && a.height == b.height, __LINE__);
            require(a.bearing_x == b.bearing_x && a.bearing_y == b.bearing_y, __LINE__);
            require(a.coverage == b.coverage, __LINE__);
            require(b.coverage == c.coverage, __LINE__);
            require(a.coverage == d.coverage, __LINE__);
            require(d.coverage == e.coverage, __LINE__);
        }
    }

    // -- The two-FD face proves per-FD Private DICTs and Local Subrs. -------
    // O's and S's whole outlines live in FD 1's subroutines (called with the
    // bias-relative numbers -107 and -106); I draws from FD 0's charstring.
    // Their rasters are what the same outlines drew without a subroutine.
    require(twofd.glyph_index('I') == 2, __LINE__);
    require(twofd.glyph_index('O') == 3, __LINE__);
    require(twofd.glyph_index('S') == 4, __LINE__);

    // -- Ahem, CID-keyed, is the TrueType Ahem across printable ASCII. ------
    for (uint32_t cp = 33; cp < 127; ++cp) {
        require(ahem_cid.glyph_index(cp) == ahem_ttf.glyph_index(cp), __LINE__);
        const auto bt = ahem_ttf.rasterize_glyph(cp, 20);
        const auto bc = ahem_cid.rasterize_glyph(cp, 20);
        require(bt.coverage == bc.coverage, __LINE__);
    }

    // -- A Font DICT FontMatrix override doubles the face. -------------------
    // FD 0's FontMatrix is 0.002, twice the default 0.001, so the ink box is
    // twice the twin's in both axes at the same pixel size -- the graded
    // arithmetic, since fontTools 4.69.1 reads the operand but applies only
    // the Top DICT's matrix when drawing.
    {
        const auto bm = matrix.rasterize_glyph('I', 20);
        const auto bt = twin.rasterize_glyph('I', 20);
        require(bm.width == bt.width * 2, __LINE__);
        // The bitmap is the outward rounding of the ink box, and rounding
        // after doubling is not doubling after rounding: the height lands
        // within a pixel or two of twice the twin's, not on it.
        require(std::labs(bm.height - bt.height * 2) <= 2, __LINE__);
        require(bm.bearing_x == bt.bearing_x * 2, __LINE__);
        long ink_m = 0, ink_t = 0;
        for (const uint8_t v : bm.coverage) ink_m += v;
        for (const uint8_t v : bt.coverage) ink_t += v;
        require(ink_m > ink_t * 3, __LINE__); // 2x linear is ~4x area
    }

    // -- A self-calling FD subroutine stops at the depth guard. --------------
    // Glyph O calls FD 1's subr 0, whose body calls itself; the face loads --
    // its container and per-FD Private DICTs are honest -- and O draws
    // nothing while I and S, whose glyphs and subroutines are honest, draw.
    {
        litebird::TrueTypeFont bomb;
        require(bomb.load_memory(read("tests/font/1042-cid-subr-bomb.otf")), __LINE__);
        const auto bi = bomb.rasterize_glyph('I', 20);
        const auto bo = bomb.rasterize_glyph('O', 20);
        const auto bs = bomb.rasterize_glyph('S', 20);
        long ink_i = 0, ink_o = 0, ink_s = 0;
        for (const uint8_t v : bi.coverage) ink_i += v;
        for (const uint8_t v : bo.coverage) ink_o += v;
        for (const uint8_t v : bs.coverage) ink_s += v;
        require(ink_i > 0 && ink_s > 0, __LINE__);
        require(bo.coverage.empty() || ink_o == 0, __LINE__);
    }

    // -- WOFF and WOFF 2 containers of the CID face reconstruct it. ----------
    for (const char* wrapped : {"tests/font/1042-cid-curve.woff",
                                "tests/font/1042-cid-curve.woff2"}) {
        litebird::TrueTypeFont face;
        require(face.load_memory(read(wrapped)), __LINE__);
        const auto bw = face.rasterize_glyph('S', 20);
        const auto bc = cid.rasterize_glyph('S', 20);
        require(bw.coverage == bc.coverage, __LINE__);
    }

    // -- The refusal corpus refuses the face. --------------------------------
    // An FDSelect format byte nobody knows, a format 3 sentinel disagreeing
    // with numGlyphs, an FD the FDArray does not have, an emptied FDArray,
    // an FD Private DICT outside the table, and an FD Subrs INDEX outside
    // its Private DICT. The 995 refusal fixture -- ROS without FDArray or
    // FDSelect, malformed under TN 5176 -- refuses still.
    for (const char* bad : {"tests/font/1042-refuse-fdselect-format.otf",
                            "tests/font/1042-refuse-fdselect-sentinel.otf",
                            "tests/font/1042-refuse-fd-index.otf",
                            "tests/font/1042-refuse-fdarray.otf",
                            "tests/font/1042-refuse-fd-private.otf",
                            "tests/font/1042-refuse-fd-subrs.otf",
                            "tests/font/995-refuse-cid.otf"}) {
        litebird::TrueTypeFont face;
        require(!face.load_memory(read(bad)), __LINE__);
    }
    (void)checks;
}
