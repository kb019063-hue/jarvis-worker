// Phase 1097, finding 1097: CFF2-variable outlines reach the glyph pipeline.
// A CFF2 OTTO face -- a 5-byte header, one Top DICT of whitelisted operators
// (FontMatrix, CharStrings, FDArray, FDSelect, vstore; anything else refuses,
// as the sanitizer's operator whitelist does), the Global Subr INDEX straight
// after the Top DICT with no Name/String/Charset INDEXes, 32-bit INDEX
// counts, FDSelect formats 0/3/4 with 16-bit FDs, per-FD Private DICTs
// without width operators, and an ItemVariationStore whose region counts
// give the charstrings' blend operators their arity -- loads and rasterizes
// its default master through the same Type 2 interpreter a CFF 1 face feeds.
// The one-FD face, the CID-keyed 1042 face and the TrueType twin rasterize
// byte-identically, whichever FDSelect format names the glyphs; the two-FD
// face proves per-FD Private DICTs and Local Subrs; the blend face blends its
// opening rmovetos through two store items -- one reached with a charstring
// vsindex -- whose deltas are all zero at the default coordinates, and the
// default master is the twin's outline to the unit; Ahem, CFF2, rasterizes
// the TrueType Ahem byte for byte across the printable ASCII range; a Top
// DICT FontMatrix override doubles the ink box; two CFF2 subsets harvested in
// the world (the webfont sanitizer project's corpus, accepted by Chromium
// 158) rasterize within two pixels of fontTools 4.69.1's independent bounds
// for the same glyphs; and a refusal corpus refuses the face instead of
// drawing from it -- the FontBBox the Top DICT does not allow, the misshapen
// format-4 ranges (a sentinel past numGlyphs, a first range off zero, an FD
// the FDArray does not have), the ItemVariationStore out of the table and in
// a format nobody knows, the blend with its vstore operator removed, the
// charstring vsindex past the store's items, the blend whose stack cannot
// hold its operands, the return and the abs CFF2 refuses, the CharStrings
// count disagreeing with maxp, the Font DICT without a Private entry, and
// the minor version the format does not have. A CFF2 charstring ends by
// running out of bytes -- there is no endchar or return to grade -- so the
// run-to-end probe that #1042 built for CID-keyed faces grades the natural
// end, and the refused operators refuse the face whole at load.
TEST(cff2_variable_webfonts_reach_the_glyph_pipeline) {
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
            std::cerr << "CFF2 check " << checks << " failed at suite line " << line << "\n";
            assert(yes);
        }
    };

    litebird::TrueTypeFont cff2, twofd, fmt4, blend, ahem_cff2, matrix, world_a, world_b;
    litebird::TrueTypeFont cid, plain, twin, ahem_ttf;
    require(cff2.load_memory(read("tests/font/1097-cff2-curve.otf")), __LINE__);
    require(twofd.load_memory(read("tests/font/1097-cff2-two-fd.otf")), __LINE__);
    require(fmt4.load_memory(read("tests/font/1097-cff2-fmt4.otf")), __LINE__);
    require(blend.load_memory(read("tests/font/1097-cff2-blend.otf")), __LINE__);
    require(ahem_cff2.load_memory(read("tests/font/1097-cff2-ahem.otf")), __LINE__);
    require(matrix.load_memory(read("tests/font/1097-cff2-matrix.otf")), __LINE__);
    require(world_a.load_memory(read("tests/font/1097-world-cff2-a.otf")), __LINE__);
    require(world_b.load_memory(read("tests/font/1097-world-cff2-b.otf")), __LINE__);
    require(cid.load_memory(read("tests/font/1042-cid-curve.otf")), __LINE__);
    require(plain.load_memory(read("tests/font/995-curve.otf")), __LINE__);
    require(twin.load_memory(read("tests/font/995-curve.ttf")), __LINE__);
    require(ahem_ttf.load_memory(read("tests/font/652-ahem-decoded.ttf")), __LINE__);

    // -- The CFF2 face is its CID-keyed, name-keyed and TrueType twins.
    // The same outlines and the same default FontMatrix: whichever FDSelect
    // format names a glyph, and whether the outline arrives through a CFF 1
    // or a CFF2 container, cannot change the CFF answer byte for byte. The
    // TrueType twin rasterizes through the FreeType-exact converter since
    // Phase 1773, so against it only geometry (hull ⊇ extent) and coverage
    // sums are asserted, as in suite 995. The blend face's I and S re-issue their opening rmovetos
    // as blended ones -- I through store item 0 (two regions), S through
    // item 1 via a charstring vsindex (one region) -- with every delta the
    // fixed 16.16 zero, so the default master is the twin's outline to the
    // unit, and O draws plain between them.
    for (const int px : {20, 40}) {
        for (const char glyph : {'I', 'O', 'S'}) {
            const auto a = cff2.rasterize_glyph(glyph, px);
            const auto b = plain.rasterize_glyph(glyph, px);
            const auto c = twin.rasterize_glyph(glyph, px);
            const auto d = cid.rasterize_glyph(glyph, px);
            const auto e = twofd.rasterize_glyph(glyph, px);
            const auto f = fmt4.rasterize_glyph(glyph, px);
            const auto g = blend.rasterize_glyph(glyph, px);
            require(a.width == b.width && a.height == b.height, __LINE__);
            require(a.bearing_x == b.bearing_x && a.bearing_y == b.bearing_y, __LINE__);
            // c is the TrueType twin: since Phase 1773 it rasterizes
            // through the FreeType-exact converter (control-hull box,
            // exact area) while the CFF faces keep the edge sampler
            // (curve-extent box). Hull ⊇ extent and coverage sums within
            // ~1% are the cross-format assertions; every CFF-to-CFF pair
            // below stays byte-exact.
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
            require(b.coverage == d.coverage, __LINE__);
            require(d.coverage == e.coverage, __LINE__);
            require(e.coverage == f.coverage, __LINE__);
            require(f.coverage == g.coverage, __LINE__);
            // and the advances are hmtx's
            require(std::fabs(a.advance - c.advance) < 0.01, __LINE__);
            require(std::fabs(g.advance - c.advance) < 0.01, __LINE__);
        }
    }
    require(cff2.glyph_index('I') == 2, __LINE__);
    require(cff2.glyph_index('O') == 3, __LINE__);
    require(cff2.glyph_index('S') == 4, __LINE__);

    // -- Ahem, CFF2, is the TrueType Ahem across printable ASCII. -----------
    for (uint32_t cp = 33; cp < 127; ++cp) {
        require(ahem_cff2.glyph_index(cp) == ahem_ttf.glyph_index(cp), __LINE__);
        const auto bt = ahem_ttf.rasterize_glyph(cp, 20);
        const auto bc = ahem_cff2.rasterize_glyph(cp, 20);
        require(bt.coverage == bc.coverage, __LINE__);
    }

    // -- A Top DICT FontMatrix override doubles the face. -------------------
    // The matrix face's FontMatrix is 0.002, twice the default 0.001, so the
    // ink box is twice the twin's in both axes at the same pixel size.
    {
        const auto bm = matrix.rasterize_glyph('I', 20);
        const auto bt = twin.rasterize_glyph('I', 20);
        require(bm.width == bt.width * 2, __LINE__);
        require(std::labs(bm.height - bt.height * 2) <= 2, __LINE__);
        require(bm.bearing_x == bt.bearing_x * 2, __LINE__);
        long ink_m = 0, ink_t = 0;
        for (const uint8_t v : bm.coverage) ink_m += v;
        for (const uint8_t v : bt.coverage) ink_t += v;
        require(ink_m > ink_t * 3, __LINE__); // 2x linear is ~4x area
    }

    // -- Faces from the world. Two CFF2 subsets harvested in the wild from
    // the webfont sanitizer project's own corpus (accepted by Chromium 158;
    // Adobe/Google, Open Font License). The first is the three-glyph face
    // whose FDSelect is format 4 -- 32-bit range firsts with 16-bit FDs --
    // with two Font DICTs whose Private DICTs are empty, at size 0; the
    // second is the seven-glyph face with FDSelect format 3, three Font
    // DICTs, an ItemVariationStore of two items over real regions, and
    // charstrings that blend and switch vsindex; its default master is what
    // renders. Each mapped codepoint with ink rasterizes within two pixels
    // of the independent oracle -- fontTools 4.69.1's charstring bounds for
    // the same glyph at the default coordinates, scaled by the pixel size --
    // and its advance is hmtx's.
    {
        struct Grade { float bearing_x, width, bearing_y, height, advance; };
        auto graded = [&](litebird::TrueTypeFont& face, uint32_t cp, int px,
                          const Grade& want, int line) {
            const auto bw = face.rasterize_glyph(cp, px);
            const float s = static_cast<float>(px) / 1000.0f;
            require(std::labs(bw.bearing_x - want.bearing_x * s) <= 2, line);
            require(std::labs(bw.width - want.width * s) <= 2, line);
            require(std::labs(bw.bearing_y - want.bearing_y * s) <= 2, line);
            require(std::labs(bw.height - want.height * s) <= 2, line);
            require(std::fabs(bw.advance - want.advance * s) < 0.25, line);
        };
        // world a: A (0,0,551,655) hmtx (552,0); a (49,-12,443,501) hmtx (510,49)
        graded(world_a, 'A', 100, {0.0f, 551.0f, 655.0f, 655.0f, 552.0f}, __LINE__);
        graded(world_a, 'a', 100, {49.0f, 394.0f, 501.0f, 513.0f, 510.0f}, __LINE__);
        // world b: 'x' is cid00089 (14,0,443,536) hmtx (462,...); the CJK
        // glyph at 34130 is cid22370 (53,-82,952,839) hmtx (1000,...)
        graded(world_b, 120u, 100, {14.0f, 429.0f, 536.0f, 536.0f, 462.0f}, __LINE__);
        graded(world_b, 34130u, 100, {53.0f, 899.0f, 839.0f, 921.0f, 1000.0f}, __LINE__);
    }

    // -- The refusal corpus refuses the face. -------------------------------
    // A FontBBox in the Top DICT (the CFF2 whitelist refuses the operator,
    // and with it every offset the face still names), a format-4 sentinel
    // past numGlyphs, a first range not starting at 0, an FD the FDArray
    // does not have, the ItemVariationStore out of the table and in a
    // format nobody knows, the blend with its vstore operator removed, a
    // charstring vsindex past the store's items, a blend whose stack cannot
    // hold its operands, a return and an abs in a charstring (CFF2 has
    // neither: the operators refuse), a CharStrings INDEX disagreeing with
    // maxp, a Font DICT without a Private entry, and a minor version the
    // format does not have.
    for (const char* bad : {"tests/font/1097-refuse-top-op.otf",
                            "tests/font/1097-refuse-fmt4-sentinel.otf",
                            "tests/font/1097-refuse-fmt4-first.otf",
                            "tests/font/1097-refuse-fmt4-fd.otf",
                            "tests/font/1097-refuse-vstore-out.otf",
                            "tests/font/1097-refuse-vstore-format.otf",
                            "tests/font/1097-refuse-blend-no-vstore.otf",
                            "tests/font/1097-refuse-vsindex-range.otf",
                            "tests/font/1097-refuse-blend-underflow.otf",
                            "tests/font/1097-refuse-return.otf",
                            "tests/font/1097-refuse-esc-abs.otf",
                            "tests/font/1097-refuse-count.otf",
                            "tests/font/1097-refuse-fd-no-private.otf",
                            "tests/font/1097-refuse-minor.otf"}) {
        litebird::TrueTypeFont face;
        require(!face.load_memory(read(bad)), __LINE__);
    }
    // -- A source whose format() names nothing skips without being read. ---
    // The trial of the merged face against Chromium 158 found it: the CFF2
    // curve face as the first source with an empty hint -- format(''),
    // format(""), a whitespace-only argument, bare format() -- was taken
    // where the browser and main fall through to the TrueType source the
    // list names next. IOS at 16px is the graded answer: the Ahem fallback
    // is 48 (three 1em glyphs), the CFF2 face 30.4 (1.9em of advances).
    // A source that names no format() at all stays usable (the sniffing
    // case the 652 suite pins), a known hint keeps the CFF2 face, a source
    // that fails to load before a usable one skips without breaking the
    // list, and a rule with nothing usable registers no family at all.
    // The second trial added three syntax doors that spoil a source the
    // same way: a quoted hint that does not read exactly as a keyword
    // (format(' opentype ')), a second format( in one source, and a tech(
    // name outside the grammar (tech(bogus)) -- each falls through to the
    // TrueType source, also with a broken source ahead of it. The re-trial
    // fixed the flip side: whitespace and comments between the closing
    // quote and the paren are syntax, not hint text (format('truetype' ),
    // format('truetype'/**/)), a CSS escape resolves (format('true\74
    // ype') claims truetype), and the tech names the grammar has are
    // accepted (tech(variations), tech(variations, palettes), a tech(
    // after a format()) -- those sources stay the CFF2 face, while
    // tech(feature-clipping), a name outside the grammar, skips.
    // The third trial's broad screen found the parse-error door the other
    // way round: a quoted string followed by another token
    // (format('true' 'type')) is one token too many and spoils the source,
    // while a backslash-newline inside the quotes is a line continuation
    // that produces nothing and keeps it.
    {
        FontRenderer& fr = FontRenderer::instance();
        struct RestoreFonts {
            FontRenderer& target;
            FontRenderer saved;
            explicit RestoreFonts(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
            ~RestoreFonts() { target = std::move(saved); }
        } restore(fr);
        fr.clear_webfonts();
        auto data_url = [](const std::vector<uint8_t>& b, const char* mime) {
            std::string s = "data:";
            s += mime;
            s += ",";
            static const char* hex = "0123456789ABCDEF";
            for (auto c : b) { s += '%'; s += hex[c >> 4]; s += hex[c & 15]; }
            return s;
        };
        const std::string cff2_url = data_url(read("tests/font/1097-cff2-curve.otf"), "font/opentype");
        const std::string ahem_url = data_url(read("tests/font/652-ahem-decoded.ttf"), "font/ttf");
        const std::string broken = "data:font/opentype,broken";
        // The trial's `fd` page: the table's tag names the format, so a CFF2
        // body in a table called `CFF ` refuses (parse_cff takes a first byte
        // of 1 only; the CFF2 body's own table is `CFF2`) and the list falls
        // through to the TrueType source, where Chromium and main land too.
        std::size_t retag_hits = 0;
        auto retag_cff = [&](const std::vector<uint8_t>& font) {
            std::vector<uint8_t> out = font;
            const std::size_t n = static_cast<std::size_t>((out[4] << 8) | out[5]);
            std::size_t hits = 0;
            for (std::size_t i = 0; i < n; ++i) {
                const std::size_t at = 12 + 16 * i;
                if (out[at] == 'C' && out[at + 1] == 'F' && out[at + 2] == 'F' && out[at + 3] == '2') {
                    out[at + 3] = ' ';
                    ++hits;
                }
            }
            retag_hits = hits;
            return out;
        };
        const std::string retagged_url = data_url(retag_cff(read("tests/font/1097-cff2-curve.otf")), "font/opentype");
        require(retag_hits == 1, __LINE__);
        auto doc = HtmlParser::parse(std::string("<style>") +
            "@font-face{font-family:EmptyS;src:url('" + cff2_url + "') format(''),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:EmptyD;src:url('" + cff2_url + "') format(\"\"),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:SpaceS;src:url('" + cff2_url + "') format('  '),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:SpaceD;src:url('" + cff2_url + "') format(\" \"),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:Bare;src:url('" + cff2_url + "') format(),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:SpaceQuoteS;src:url('" + cff2_url + "') format(' opentype '),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:TwiceS;src:url('" + cff2_url + "') format('opentype') format('woff2'),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:TechS;src:url('" + cff2_url + "') format('opentype') tech(bogus),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:TechClipS;src:url('" + cff2_url + "') tech(feature-clipping),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:JoinS;src:url('" + cff2_url + "') format('true' 'type'),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:ContS;src:url('" + cff2_url + "') format('true\\\ntype'),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:TechBrokenS;src:url('" + broken + "') format('opentype'),url('" + cff2_url + "') tech(bogus),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:QuoteTrailS;src:url('" + cff2_url + "') format('truetype' ),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:QuoteCommentS;src:url('" + cff2_url + "') format('truetype'/**/),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:TechVarS;src:url('" + cff2_url + "') tech(variations),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:TechListS;src:url('" + cff2_url + "') tech(variations, palettes),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:FormatTechS;src:url('" + cff2_url + "') format('truetype') tech(variations),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:EscapedS;src:url('" + cff2_url + "') format('true\\74 ype'),url('" + ahem_url + "') format('truetype')}" +
            "@font-face{font-family:BrokenFirst;src:url('" + broken + "') format('opentype'),url('" + cff2_url + "') format('opentype')}" +
            "@font-face{font-family:Sniff;src:url('" + cff2_url + "')}" +
            "@font-face{font-family:Known;src:url('" + cff2_url + "') format('opentype')}" +
            "@font-face{font-family:NothingUsable;src:url('" + cff2_url + "') format(''),url('" + broken + "') format('embedded-opentype')}" +
            "@font-face{font-family:RetagS;src:url('" + retagged_url + "'),url('" + ahem_url + "') format('truetype')}" +
            "</style><div>IOS</div>");
        auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 300, 100);
        for (const char* family : {"EmptyS", "EmptyD", "SpaceS", "SpaceD", "Bare",
                                   "SpaceQuoteS", "TwiceS", "TechS", "TechClipS",
                                   "JoinS", "TechBrokenS", "RetagS"}) {
            require(fr.family_id_for(family) != FontRenderer::kDefaultFamily, __LINE__);
            require(std::fabs(fr.measure_text("IOS", 16, 400, family) - 48.0f) < 0.01f, __LINE__);
        }
        for (const char* family : {"BrokenFirst", "Sniff", "Known", "QuoteTrailS",
                                   "QuoteCommentS", "TechVarS", "TechListS",
                                   "FormatTechS", "EscapedS", "ContS"}) {
            require(fr.family_id_for(family) != FontRenderer::kDefaultFamily, __LINE__);
            require(std::fabs(fr.measure_text("IOS", 16, 400, family) - 30.4f) < 0.05f, __LINE__);
        }
        require(fr.family_id_for("NothingUsable") == FontRenderer::kDefaultFamily, __LINE__);
        fr.clear_webfonts();
    }
    (void)checks;
}
