// Phase 995, finding 995: CFF outlines reach the glyph pipeline. An OTTO
// webfont face loads, selects glyphs through the same cmap, lays out advances
// through the same hmtx, and rasterizes its own Type 2 charstrings through
// the same edge pipeline a glyf face feeds — so the straight-line Ahem, whose
// charstrings carry the identical geometry fontTools' Qu2CuPen left them,
// rasterizes byte for byte what the TrueType face rasterizes, both as a plain
// .otf and wrapped in WOFF 1 and WOFF 2 containers fontTools wrote. The curve
// face is graded against the fontTools oracle (advances and outline bounds
// the CFF table itself answers when fontTools reads it back), the subroutine
// face proves callsubr, the bias and the Private-DICT-relative Subrs offset,
// the recursion bomb proves the interpreter's depth guard, and the refusal
// corpus proves a malformed CFF refuses the face instead of drawing from it.
TEST(cff_otto_webfonts_reach_the_glyph_pipeline) {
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
            std::cerr << "CFF check " << checks << " failed at suite line " << line << "\n";
            assert(yes);
        }
    };

    // -- The Ahem CFF face is the Ahem TrueType face, glyph for glyph. -------
    // Ahem's outlines are all straight lines, so the charstrings carry the
    // identical geometry and every rasterization must match exactly.
    litebird::TrueTypeFont ttf;
    require(ttf.load_memory(read("tests/font/652-ahem-decoded.ttf")), __LINE__);
    litebird::TrueTypeFont otf;
    require(otf.load_memory(read("tests/font/995-ahem.otf")), __LINE__);
    for (uint32_t cp = 32; cp < 127; ++cp) {
        require(otf.glyph_index(cp) == ttf.glyph_index(cp), __LINE__);
        require(otf.glyph_advance(cp, 20) == ttf.glyph_advance(cp, 20), __LINE__);
        const auto bt = ttf.rasterize_glyph(cp, 20);
        const auto bo = otf.rasterize_glyph(cp, 20);
        require(bt.width == bo.width && bt.height == bo.height, __LINE__);
        require(bt.bearing_x == bo.bearing_x && bt.bearing_y == bo.bearing_y, __LINE__);
        require(bt.advance == bo.advance, __LINE__);
        require(bt.coverage == bo.coverage, __LINE__);
    }
    // A glyph id a ligature could name rasterizes the same way too.
    {
        const uint16_t gid = ttf.glyph_index('X');
        const auto bt = ttf.rasterize_glyph_index(gid, 20);
        const auto bo = otf.rasterize_glyph_index(gid, 20);
        require(bt.coverage == bo.coverage && bt.coverage.size() == 400, __LINE__);
    }

    // -- WOFF 1 and WOFF 2 containers of the same OTTO reconstruct it. -------
    // fontTools' own writers packed these; the container decoders hand the
    // engine the same OTTO bytes and the face rasterizes exactly as the
    // unwrapped one does.
    for (const char* wrapped : {"tests/font/995-ahem.woff", "tests/font/995-ahem.woff2"}) {
        litebird::TrueTypeFont face;
        require(face.load_memory(read(wrapped)), __LINE__);
        for (uint32_t cp : {32u, 65u, 88u, 120u, 126u}) {
            const auto bt = ttf.rasterize_glyph(cp, 20);
            const auto bo = face.rasterize_glyph(cp, 20);
            require(bt.coverage == bo.coverage, __LINE__);
        }
    }

    // -- The curve face answers what the fontTools oracle read back. ---------
    // 995-cff-oracle.json is fontTools' own reading of the OTTO fixtures:
    // hmtx advances and outline bounds drawn from the CFF charstrings by
    // fontTools' charstring interpreter. The scanner knows the one shape the
    // generator writes.
    auto oracle_number = [](const std::string& text, const std::string& section,
                            const std::string& glyph, const std::string& field) {
        const std::size_t sec = text.find("\"" + section + "\": {");
        assert(sec != std::string::npos);
        const std::string key = "\"" + glyph + "\": {";
        const std::size_t at = text.find(key, sec);
        assert(at != std::string::npos);
        const std::size_t field_at = text.find("\"" + field + "\": ", at);
        assert(field_at != std::string::npos);
        const std::size_t value_at = field_at + field.size() + 4;
        return std::strtod(text.c_str() + value_at, nullptr);
    };
    std::ifstream oracle_file("tests/font/995-cff-oracle.json");
    assert(oracle_file);
    std::string oracle_text((std::istreambuf_iterator<char>(oracle_file)),
                            std::istreambuf_iterator<char>());
    litebird::TrueTypeFont curve;
    require(curve.load_memory(read("tests/font/995-curve.otf")), __LINE__);
    for (const char* glyph : {"I", "O", "S"}) {
        const std::string g = glyph;
        // advance: 20px on a 1000-upem face is advance * 0.02
        const double want_adv = oracle_number(oracle_text, "curve", g, "advance") * 0.02;
        const double got_adv = curve.glyph_advance(g[0], 20);
        require(std::fabs(got_adv - want_adv) < 0.01, __LINE__);
        // ink box against the outline bounds fontTools drew
        const double x0 = oracle_number(oracle_text, "curve", g, "xMin") * 0.02;
        const double y0 = oracle_number(oracle_text, "curve", g, "yMin") * 0.02;
        const double x1 = oracle_number(oracle_text, "curve", g, "xMax") * 0.02;
        const double y1 = oracle_number(oracle_text, "curve", g, "yMax") * 0.02;
        const auto bm = curve.rasterize_glyph(g[0], 20);
        require(bm.width > 0 && bm.height > 0, __LINE__);
        require(std::fabs(bm.bearing_x - x0) <= 1.0, __LINE__);
        require(std::fabs(bm.bearing_y - y1) <= 1.0, __LINE__);
        // The bitmap is the outward rounding of the ink box (floor of the
        // left edge, ceil of the right), so it can exceed the ink extent by
        // up to one pixel a side and never falls short of it by more than
        // the edge's own fraction.
        require(bm.width >= (x1 - x0) - 1.0 && bm.width <= (x1 - x0) + 2.0, __LINE__);
        require(bm.height >= (y1 - y0) - 1.0 && bm.height <= (y1 - y0) + 2.0, __LINE__);
    }
    // The same face as TrueType rasterizes the same ink: the rectangle
    // exactly, the converted curves to within the conversion's own error.
    litebird::TrueTypeFont curve_ttf;
    require(curve_ttf.load_memory(read("tests/font/995-curve.ttf")), __LINE__);
    {
        // A quadratic curve is exactly a cubic, and the fixtures elevate each
        // quad on its own, unrounded; the CFF renderer recognizes that cubic
        // form and recovers the quad control (its two candidates agree to
        // within a thousandth of a pixel). The twins' bitmap placement is
        // therefore identical. Their coverage bytes are not: since Phase
        // 1773 the glyf twin rasterizes through the FreeType-exact scan
        // converter while the CFF twin keeps the shared edge rasterizer, so
        // edge coverage differs by a few counts (porting the CFF cubic path
        // to the same converter is a follow-up). Geometry equality below is
        // the plumbing assertion; coverage equality across formats is not.
        for (const int px : {20, 40}) {
            for (const char glyph : {'I', 'O', 'S'}) {
                const auto bt2 = curve_ttf.rasterize_glyph(glyph, px);
                const auto bo2 = curve.rasterize_glyph(glyph, px);
                // The TrueType twin's bitmap box is the control hull (as
                // FreeType's preset computes it), the CFF twin's is the
                // curve extent: hull ⊇ extent, so dims grow and bearings
                // reach further, never the other way. Coverage sums must
                // still agree to the rasterizers' own disagreement (the
                // edge sampler against exact area, ~1% here); a broken
                // charstring outline would move them by far more.
                require(bt2.width >= bo2.width && bt2.height >= bo2.height, __LINE__);
                require(bt2.bearing_x <= bo2.bearing_x && bt2.bearing_y >= bo2.bearing_y, __LINE__);
                long sum_t = 0, sum_o = 0;
                for (std::size_t i = 0; i < bt2.coverage.size(); ++i) sum_t += bt2.coverage[i];
                for (std::size_t i = 0; i < bo2.coverage.size(); ++i) sum_o += bo2.coverage[i];
                require(sum_t > 0 && sum_o > 0, __LINE__);
                const long hi = sum_t > sum_o ? sum_t : sum_o;
                const long lo = sum_t > sum_o ? sum_o : sum_t;
                require(lo * 100 >= hi * 97, __LINE__);
            }
        }
    }

    // -- Subroutines: callsubr, the bias, and the Private-relative offset. ---
    // O's and S's whole outlines live in local subroutines 0 and 1, called
    // with bias-relative numbers (-107 and -106). Their rasterizations must
    // be what the same outlines drew without a subroutine at all.
    litebird::TrueTypeFont subrs;
    require(subrs.load_memory(read("tests/font/995-subrs.otf")), __LINE__);
    for (const char glyph : {'O', 'S'}) {
        const auto plain = curve.rasterize_glyph(glyph, 20);
        const auto via_subr = subrs.rasterize_glyph(glyph, 20);
        require(plain.width == via_subr.width && plain.height == via_subr.height, __LINE__);
        require(plain.coverage == via_subr.coverage, __LINE__);
    }

    // -- A subroutine that calls itself stops at the depth guard. ------------
    // The bomb face loads: its container is well formed and its Private DICT
    // is honest. Rendering glyph I runs the recursion into the interpreter's
    // frame cap and draws nothing rather than hanging or drawing.
    litebird::TrueTypeFont bomb;
    require(bomb.load_memory(read("tests/font/995-refuse-subr-bomb.otf")), __LINE__);
    {
        const auto bm = bomb.rasterize_glyph('I', 20);
        long ink = 0;
        for (std::size_t i = 0; i < bm.coverage.size(); ++i) ink += bm.coverage[i];
        require(bm.coverage.empty() || ink == 0, __LINE__);
    }

    // -- The refusal corpus refuses the face. --------------------------------
    for (const char* bad : {"tests/font/995-refuse-header.otf",       // CFF 2
                            "tests/font/995-refuse-charstrings.otf",  // empty CharStrings
                            "tests/font/995-refuse-truncated.otf",    // Private DICT cut off
                            "tests/font/995-refuse-cid.otf"}) {       // CID-keyed (ROS)
        litebird::TrueTypeFont face;
        require(!face.load_memory(read(bad)), __LINE__);
    }
    (void)checks;
}
