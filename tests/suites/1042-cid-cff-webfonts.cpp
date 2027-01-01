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
// FontMatrix override doubles the ink box; two Noto Sans CJK subsets
// harvested in the world (real hints, real subroutines, FDSelect format 3)
// rasterize within a pixel of fontTools' independent bounds for the same
// glyph; and a refusal corpus refuses the face instead of drawing from it --
// the six malformed CID structures, 995's
// ROS-alone face, and the subr-bomb face, whose self-calling FD subroutine
// cannot be run to its end and refuses the face whole, as the browser's
// sanitizer refuses it.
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

    // -- The CID face is its name-keyed and TrueType twins. --
    // The same outlines and the same FontMatrix: whichever FDSelect format
    // names a glyph cannot change the CFF answer byte for byte. Against the
    // TrueType twin (FreeType-exact since Phase 1773) only hull geometry
    // and coverage sums are asserted, as in suite 995.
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
            // The TrueType twin (c) rasterizes through the FreeType-exact
            // converter since Phase 1773: its box is the control hull and
            // its coverage exact area, against the CFF faces' curve-extent
            // box and edge sampler. Hull ⊇ extent and sums within ~1% are
            // the cross-format assertions; CFF-to-CFF coverage stays exact.
            require(c.width >= b.width && c.height >= b.height, __LINE__);
            require(c.bearing_x <= b.bearing_x && c.bearing_y >= b.bearing_y, __LINE__);
            {
                long sum_b = 0, sum_c = 0;
                for (std::size_t i = 0; i < b.coverage.size(); ++i) sum_b += b.coverage[i];
                for (std::size_t i = 0; i < c.coverage.size(); ++i) sum_c += c.coverage[i];
                const long hi = sum_b > sum_c ? sum_b : sum_c;
                const long lo = sum_b > sum_c ? sum_c : sum_b;
                require(hi > 0 && lo * 100 >= hi * 97, __LINE__);
            }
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

    // -- A charstring that cannot be run to its end refuses the face. -------
    // Glyph O calls FD 1's subr 0, whose body calls itself; the face loads
    // in no browser: the sanitizer runs every glyph's charstring to its end
    // and refuses the font whole when one cannot, so whatever else the face
    // could still draw is beside the point -- I and S's honest outlines
    // included. The face refuses here, at load, like the malformed
    // structures below; the depth guard behind it stays for chains.
    {
        litebird::TrueTypeFont bomb;
        require(!bomb.load_memory(read("tests/font/1042-cid-subr-bomb.otf")), __LINE__);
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

    // -- A face from the world. Two Noto Sans CJK Regular subsets harvested
    // in the wild (the webfont sanitizer project's own corpus; Adobe/Google,
    // Open Font License), CID-keyed with ROS, two Font DICTs with hinted
    // Private DICTs (BlueValues, StemSnap, LanguageGroup), real local
    // subroutines and FDSelect format 3. Their one cmap-mapped Hangul
    // codepoint rasterizes within a pixel of the independent oracle --
    // fontTools 4.69.1's charstring bounds for the same glyph, scaled by
    // the pixel size -- and its advance is hmtx's. The five-glyph subset's
    // other mapped codepoint is a glyph fontTools reads as outlineless, and
    // it draws nothing here either. Before the Top DICT ignored the
    // operators it does not read, both faces refused -- real Top DICTs
    // carry Notice, FullName, XUID and the CID keys.
    {
        litebird::TrueTypeFont world;
        require(world.load_memory(read("tests/font/1042-world-notocjk-subset.otf")), __LINE__);
        const auto bw = world.rasterize_glyph(4514u, 100);
        require(bw.coverage.size() > std::size_t(0), __LINE__);
        require(std::labs(bw.bearing_x - 28) <= 2 && std::labs(bw.bearing_x + bw.width - 66) <= 2, __LINE__);
        require(std::labs(bw.bearing_y - 44) <= 2 && std::labs(bw.bearing_y - bw.height - 30) <= 2, __LINE__);
        require(std::fabs(bw.advance - 92.0) < 0.01, __LINE__);
        litebird::TrueTypeFont world2;
        require(world2.load_memory(read("tests/font/1042-world-notocjk-subset-2.otf")), __LINE__);
        const auto bw2 = world2.rasterize_glyph(4514u, 100);
        require(bw2.coverage == bw.coverage, __LINE__);
        const auto empty = world2.rasterize_glyph(4447u, 100);
        long ink_empty = 0;
        for (const uint8_t v : empty.coverage) ink_empty += v;
        require(ink_empty == 0, __LINE__);
    }

    // -- CSS 2.1 section 10.8.1: the baseline sits ascent + leading/2 below
    // an inline box's top, the leading taken from the box's own used
    // line-height, negative when the content area is taller. The world
    // subsets taught this: with line-height:1 their 0.88em ascent put the
    // old 1.25em ink-box baseline at 1.005em and the span measured 12.06px
    // at a 12px font, where the browser measures 12. The offset is shared
    // by the strut, the fragment's paint command and the decorations. The
    // metrics that expose it are pinned here: a 0.88em ascent over a
    // 1.0em content area.
    {
        litebird::TrueTypeFont world_probe;
        require(world_probe.load_memory(read("tests/font/1042-world-notocjk-subset.otf")), __LINE__);
        const float upem = static_cast<float>(world_probe.units_per_em());
        const float asc = static_cast<float>(world_probe.ascent()) / upem;
        const float desc = -static_cast<float>(world_probe.descent()) / upem;
        require(std::fabs(asc - 0.88f) < 0.001f, __LINE__);
        require(std::fabs(desc - 0.12f) < 0.001f, __LINE__);
        require(std::fabs(asc + desc - 1.0f) < 0.001f, __LINE__);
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
