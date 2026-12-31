// Phase 1536, finding 1536: Devanagari pre-base matras are reordered after
// normalization without losing the source-cluster mapping.
TEST(indic_two_part_matras_reorder_with_source_clusters) {
    std::vector<TestGlyphSpec> glyphs = {
        {0, 500, false, 0, 0, 0, 0},
        {0x0020, 200, false, 0, 0, 0, 0},
        {0x0915, 600, true, 0, 0, 500, 500}, // KA
        {0x0930, 610, true, 0, 0, 500, 500}, // RA
        {0x093F, 0, false, 0, 0, 0, 0},      // I, pre-base
        {0x094E, 0, false, 0, 0, 0, 0},      // Prishthamatra E, pre-base
        {0x093E, 0, false, 0, 0, 0, 0},      // AA, post-base
        {0x094D, 0, false, 0, 0, 0, 0},      // Virama
        {0x093C, 0, false, 0, 0, 0, 0},      // Nukta
        {0x200C, 0, false, 0, 0, 0, 0},      // ZWNJ
        {0x200D, 0, false, 0, 0, 0, 0},      // ZWJ
        {'A', 700, true, 0, 0, 500, 500},
    };
    TrueTypeFont font;
    assert(font.load_memory(build_synthetic_sfnt(1000, 800, -200, glyphs, {})));

    const uint16_t ka = font.glyph_index(0x0915);
    const uint16_t ra = font.glyph_index(0x0930);
    const uint16_t i_matra = font.glyph_index(0x093F);
    const uint16_t e_matra = font.glyph_index(0x094E);
    const uint16_t aa = font.glyph_index(0x093E);
    const uint16_t virama = font.glyph_index(0x094D);
    const uint16_t space = font.glyph_index(0x0020);
    const uint16_t latin_a = font.glyph_index('A');

    auto expect_on = [](const TrueTypeFont& face, std::vector<uint32_t> cps,
                        std::vector<uint16_t> expected_glyphs,
                        std::vector<uint32_t> expected_clusters) {
        const auto got = face.shape_glyphs(cps);
        assert(got.size() == expected_glyphs.size());
        assert(got.size() == expected_clusters.size());
        for (std::size_t k = 0; k < got.size(); ++k) {
            assert(got[k].glyph == expected_glyphs[k]);
            assert(got[k].cluster == expected_clusters[k]);
        }
    };
    auto expect = [&](std::vector<uint32_t> cps,
                      std::vector<uint16_t> expected_glyphs,
                      std::vector<uint32_t> expected_clusters) {
        expect_on(font, std::move(cps), std::move(expected_glyphs),
                  std::move(expected_clusters));
    };

    // U+093F and U+094E are visual left matras, not Unicode decompositions.
    expect({0x0915, 0x093F}, {i_matra, ka}, {0, 0});
    expect({0x0915, 0x094E}, {e_matra, ka}, {0, 0});

    // The final reorder puts the matra after the standalone halant, while
    // retaining the source cluster of the consonant that owns the matra.
    expect({0x0915, 0x094D, 0x0915, 0x093F},
           {ka, virama, i_matra, ka}, {0, 0, 2, 2});
    expect({0x0915, 0x094D, 0x0930, 0x093F},
           {ka, virama, i_matra, ra}, {0, 0, 2, 2});
    expect({0x0915, 0x094D, 0x0930, 0x094E},
           {ka, virama, e_matra, ra}, {0, 0, 2, 2});

    // A post-base matra is not moved, and a Latin run is untouched.
    expect({0x0915, 0x093E}, {ka, aa}, {0, 0});
    expect({'A'}, {latin_a}, {0});

    // With no GSUB script plan, HarfBuzz's old Indic fallback merges a
    // virama-terminated syllable through ZWNJ.  The following consonant starts
    // a new source cluster; the invisible joiner keeps its zero-advance slot.
    expect({0x0915, 0x094D, 0x200C, 0x0915},
           {ka, virama, space, ka}, {0, 0, 0, 3});

    // HarfBuzz applies ccmp before initial Indic reordering, but rlig after
    // final reordering.  Exercise both with the same two-component ligature.
    auto staged_glyphs = glyphs;
    staged_glyphs.push_back({0, 1000, true, 0, 0, 900, 700}); // conjunct
    const uint16_t conjunct = static_cast<uint16_t>(glyphs.size());
    SfntByteBuf ligature;
    const std::vector<uint8_t> coverage = build_cov_fmt1({ka});
    const uint16_t coverage_offset = 8u;
    const uint16_t set_offset = static_cast<uint16_t>(coverage_offset + coverage.size());
    ligature.u16(1);                 // LigatureSubst format 1
    ligature.u16(coverage_offset);
    ligature.u16(1);                 // one LigatureSet
    ligature.u16(set_offset);
    ligature.data.insert(ligature.data.end(), coverage.begin(), coverage.end());
    ligature.u16(1);                 // one ligature
    ligature.u16(4);                 // Ligature offset within the set
    ligature.u16(conjunct);
    ligature.u16(2);                 // KA + virama
    ligature.u16(virama);

    auto expect_staged = [&](const std::string& feature, std::vector<uint32_t> cps,
                             std::vector<uint16_t> expected_glyphs,
                             std::vector<uint32_t> expected_clusters) {
        const auto gsub = build_otl_table(
            {{"DFLT", {{feature, {0}}}}, {"deva", {{feature, {0}}}}},
            {{feature, 4, 0, -1, {ligature.data}}});
        TrueTypeFont staged;
        assert(staged.load_memory(build_synthetic_sfnt(
            1000, 800, -200, staged_glyphs, {{"GSUB", gsub}})));
        expect_on(staged, std::move(cps), std::move(expected_glyphs),
                  std::move(expected_clusters));
    };

    expect_staged("ccmp", {0x0915, 0x094D, 0x0930, 0x093F},
                  {i_matra, conjunct, ra}, {0, 0, 0});
    expect_staged("rlig", {0x0915, 0x094D, 0x0930, 0x093F},
                  {conjunct, i_matra, ra}, {0, 2, 2});
    // Early ccmp consumes the halant, so the old fallback does not merge
    // ZWNJ into cluster 0.  Deferred rlig leaves it in place and does merge.
    expect_staged("ccmp", {0x0915, 0x094D, 0x200C, 0x0915},
                  {conjunct, space, ka}, {0, 2, 3});
    expect_staged("rlig", {0x0915, 0x094D, 0x200C, 0x0915},
                  {conjunct, space, ka}, {0, 0, 3});
}
