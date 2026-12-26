// Phase 1035, finding 1035: default-ignorable code points, script splitting,
// Khmer `liga` policy, ZWNJ/ZWJ `IgnoreMarks` + Arabic joining semantics, and
// pre-bidi inline word measurement / unmatched isolate & embed protection.

TEST(a_ligature_across_a_default_ignorable) {
    using namespace litebird;

    auto read_bytes = [](const std::string& path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        assert(f);
        const auto n = f.tellg();
        assert(n > 0);
        std::vector<uint8_t> buf(static_cast<std::size_t>(n));
        f.seekg(0);
        f.read(reinterpret_cast<char*>(buf.data()), n);
        assert(f);
        return buf;
    };

    auto encode_utf8 = [](uint32_t cp) {
        std::string out;
        if (cp <= 0x7Fu) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FFu) {
            out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else if (cp <= 0xFFFFu) {
            out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else {
            out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
        return out;
    };

    auto& fr = FontRenderer::instance();
    struct Restore {
        FontRenderer& target;
        FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    fr.set_fallbacks({});

    // ---- 1. Exact Row-97 table and extended default-ignorable coverage on
    //         tests/font/977-{space,unmapped-space,no-space}.ttf -------------
    const auto space_font_bytes = read_bytes("tests/font/977-space.ttf");
    const auto unmapped_font_bytes = read_bytes("tests/font/977-unmapped-space.ttf");
    const auto no_space_font_bytes = read_bytes("tests/font/977-no-space.ttf");

    TrueTypeFont space_font, unmapped_font, no_space_font;
    assert(space_font.load_memory(space_font_bytes));
    assert(unmapped_font.load_memory(unmapped_font_bytes));
    assert(no_space_font.load_memory(no_space_font_bytes));

    const uint16_t space_lig_gid = space_font.shape_glyphs({'A', 'B'}, true, false).at(0).glyph;
    const uint16_t space_a_gid = space_font.glyph_index('A');
    const uint16_t space_b_gid = space_font.glyph_index('B');
    const uint16_t unm_lig_gid = unmapped_font.shape_glyphs({'A', 'B'}, true, false).at(0).glyph;
    const uint16_t nosp_lig_gid = no_space_font.shape_glyphs({'A', 'B'}, true, false).at(0).glyph;
    assert(space_lig_gid != 0 && space_lig_gid != space_a_gid);

    // 17 existing ligating + 4 newly fixed ligating code points from Row 97:
    const std::vector<uint32_t> ligates_between_ab = {
        0x00ADu, 0x034Fu, 0x200Bu, 0x200Du, 0x200Eu, 0x202Au, 0x2060u, 0x2061u, 0x2066u,
        0x2069u, 0xFE00u, 0xFE0Eu, 0xFEFFu, 0x1D173u, 0xE0001u, 0xE0100u, 0xE01EFu,
        // Four previously blocked:
        0x202Cu, 0x2064u, 0x206Au, 0x206Fu,
        // Additional default-ignorable representatives across the Unicode 17 set:
        0x202Bu, 0x202Du, 0x2062u, 0x2063u, 0x2067u, 0x2068u, 0x206Bu, 0x206Eu, 0x1D17Au,
    };

    // 3 existing non-ligating + 7 newly fixed non-ligating + U+180F and Cn/Tag ranges:
    const std::vector<uint32_t> blocks_between_ab = {
        0x061Cu, 0x17B5u, 0x200Cu,
        // Seven previously ligated (plus U+180F and remaining Mongolia/Tag/Cn witnesses):
        0x17B4u, 0x180Bu, 0x180Eu, 0x2065u, 0xFFF0u, 0xFFF8u, 0xE0020u,
        0x180Cu, 0x180Du, 0x180Fu, 0xFFF4u, 0xE0041u, 0xE007Fu,
        0xE0000u, 0xE0002u, 0xE001Fu, 0xE0080u, 0xE00FFu, 0xE01F0u, 0xE0FFFu,
    };

    for (uint32_t cp : ligates_between_ab) {
        const auto s1 = space_font.shape_glyphs({'A', cp, 'B'}, true, false);
        assert(s1.size() == 2 && s1[0].glyph == space_lig_gid && s1[0].x_advance == 1600 &&
               s1[1].x_advance == 0);

        const auto s2 = unmapped_font.shape_glyphs({'A', cp, 'B'}, true, false);
        assert(s2.size() == 2 && s2[0].glyph == unm_lig_gid && s2[0].x_advance == 1600 &&
               s2[1].x_advance == 0);

        const auto s3 = no_space_font.shape_glyphs({'A', cp, 'B'}, true, false);
        assert(s3.size() == 1 && s3[0].glyph == nosp_lig_gid && s3[0].x_advance == 1600);
    }

    for (uint32_t cp : blocks_between_ab) {
        const auto s1 = space_font.shape_glyphs({'A', cp, 'B'}, true, false);
        assert(s1.size() == 3 && s1[0].glyph == space_a_gid && s1[2].glyph == space_b_gid);
        const int32_t adv1 = s1[0].x_advance + s1[1].x_advance + s1[2].x_advance;
        assert(adv1 == 2200);

        const auto s2 = unmapped_font.shape_glyphs({'A', cp, 'B'}, true, false);
        assert(s2.size() == 3);
        const int32_t adv2 = s2[0].x_advance + s2[1].x_advance + s2[2].x_advance;
        assert(adv2 == 2200);

        const auto s3 = no_space_font.shape_glyphs({'A', cp, 'B'}, true, false);
        assert(s3.size() == 2 && s3[0].x_advance + s3[1].x_advance == 2200);
    }

    // ---- 2. Public `FontRenderer::shape_text` and DOM layout width checks
    //         for all 31 Row-97 table entries + U+180F/U+200F/U+202E --------
    fr.clear_webfonts();
    fr.register_webfont("row97", {[&] { return space_font_bytes; }});

    auto layout_tag_width = [&](const std::string& tag,
                                const std::string& family,
                                const std::string& extra_attrs,
                                const std::string& inner_utf8) {
        const std::string html =
            "<!doctype html><html><body style=\"margin:0\">"
            "<" + tag + " id=\"t\" " + extra_attrs +
            " style=\"display:inline-block;font-family:" + family +
            ";font-size:20px;white-space:pre\">" +
            inner_utf8 + "</" + tag + "></body></html>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        std::shared_ptr<LayoutBox> target;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b) return;
                if (b->node && b->node->is_element() &&
                    b->node->as_element()->get_attribute("id") == "t") {
                    target = b;
                    return;
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        assert(target);
        return target;
    };
    auto layout_inline_block_width = [&](const std::string& family,
                                         const std::string& extra_attrs,
                                         const std::string& inner_utf8) {
        return layout_tag_width("div", family, extra_attrs, inner_utf8);
    };

    for (uint32_t cp : ligates_between_ab) {
        const std::string text = "A" + encode_utf8(cp) + "B";
        const float w = fr.measure_text(text, 20.0f, 400, "row97", false, true);
        assert(std::fabs(w - 32.0f) < 0.01f);
        const auto box = layout_inline_block_width("row97", "", text);
        assert(std::fabs(box->dimensions.content.width - 32.0f) < 0.01f);
    }
    for (uint32_t cp : blocks_between_ab) {
        const std::string text = "A" + encode_utf8(cp) + "B";
        const float w = fr.measure_text(text, 20.0f, 400, "row97", false, true);
        assert(std::fabs(w - 44.0f) < 0.01f);
        const auto box = layout_inline_block_width("row97", "", text);
        assert(std::fabs(box->dimensions.content.width - 44.0f) < 0.01f);
    }

    // `U+200F` and `U+202E` split an LTR word into multiple bidi runs;
    // pre-bidi `collect_items` width must reflect the split runs (`44px`) so
    // `apply_bidi_to_line` does not squash the glyphs back to `32px`.
    for (uint32_t cp : {0x200Fu, 0x202Eu}) {
        const auto box = layout_inline_block_width("row97", "", "A" + encode_utf8(cp) + "B");
        assert(std::fabs(box->dimensions.content.width - 44.0f) < 0.01f);
        assert(!box->line_boxes.empty());
        float frag_sum = 0.0f;
        for (const auto& frag : box->line_boxes[0].fragments) frag_sum += frag.rect.width;
        assert(std::fabs(frag_sum - 44.0f) < 0.01f);
    }

    // RTL isolate / unmatched PDI cases matching Chromium 158:
    assert(std::fabs(layout_inline_block_width("row97", "dir=\"rtl\"", "A" + encode_utf8(0x2069u) + "B")
                         ->dimensions.content.width - 32.0f) < 0.01f);
    for (uint32_t cp : {0x2066u, 0x2067u, 0x2068u}) {
        assert(std::fabs(layout_inline_block_width("row97", "dir=\"rtl\"", "A" + encode_utf8(cp) + "B")
                             ->dimensions.content.width - 44.0f) < 0.01f);
    }

    // ---- 3. Synthetic SFNTs: Khmer `liga` vs `rlig`, ZWNJ `IgnoreMarks`,
    //         Arabic ZWJ joining, and Mongolian `IgnoreMarks` ----------------
    auto build_lig_subtable = [](uint16_t first_gid, const std::vector<uint16_t>& rest_gids,
                                 uint16_t lig_gid) {
        SfntByteBuf st;
        const std::vector<uint8_t> cov = build_cov_fmt1({first_gid});
        const uint16_t cov_off = 8u;
        const uint16_t set_off = static_cast<uint16_t>(cov_off + cov.size());
        st.u16(1);       // substFormat
        st.u16(cov_off); // coverageOffset
        st.u16(1);       // ligSetCount
        st.u16(set_off); // ligSetOffsets[0]
        st.data.insert(st.data.end(), cov.begin(), cov.end());
        // LigatureSet: ligCount=1, ligOffset=4
        st.u16(1);
        st.u16(4);
        // Ligature: ligGlyph, compCount, compGID[...]
        st.u16(lig_gid);
        st.u16(static_cast<uint16_t>(1u + rest_gids.size()));
        for (uint16_t g : rest_gids) st.u16(g);
        return st.data;
    };

    {
        // Khmer font with BOTH `liga` (khmr + DFLT + latn) and `rlig` (khmr):
        // U+1780 + U+1781 must NOT apply `liga` when `17B4`/`17B5` is present
        // or absent under `khmr`, MUST apply `rlig` across `17B4`/`17B5`, and
        // `A` + `B` under `latn` keeps `liga` enabled.
        // Glyph IDs:
        //  0: .notdef, 1: space, 2: 'A', 3: 'B', 4: 'A_B',
        //  5: U+1780, 6: U+1781, 7: khm_liga, 8: khm_rlig, 9: U+17B4, 10: U+17B5
        const std::vector<TestGlyphSpec> glyphs = {
            {0, 500, false, 0, 0, 0, 0},
            {' ', 0, false, 0, 0, 0, 0},
            {'A', 1100, true, 0, 0, 900, 700},
            {'B', 1100, true, 0, 0, 900, 700},
            {0, 1600, true, 0, 0, 1400, 700},     // 4: lat_lig
            {0x1780u, 1100, true, 0, 0, 900, 700}, // 5: KA
            {0x1781u, 1100, true, 0, 0, 900, 700}, // 6: KHA
            {0, 1600, true, 0, 0, 1400, 700},      // 7: khm_liga
            {0, 1400, true, 0, 0, 1200, 700},      // 8: khm_rlig
            {0x17B4u, 0, false, 0, 0, 0, 0},       // 9
            {0x17B5u, 0, false, 0, 0, 0, 0},       // 10
        };
        const std::vector<uint8_t> gsub_liga_only = build_otl_table(
            {
                {"DFLT", {{"liga", {0, 1}}}},
                {"khmr", {{"liga", {1}}}},
                {"latn", {{"liga", {0}}}},
            },
            {
                {"liga", 4, 0, -1, {build_lig_subtable(2, {3}, 4)}},
                {"liga", 4, 0, -1, {build_lig_subtable(5, {6}, 7)}},
            });
        TrueTypeFont kh_liga_font;
        assert(kh_liga_font.load_memory(
            build_synthetic_sfnt(1000, 800, -200, glyphs, {{"GSUB", gsub_liga_only}})));

        const auto lat_ab = kh_liga_font.shape_glyphs({'A', 'B'}, true, false);
        assert(lat_ab.size() == 1 && lat_ab[0].glyph == 4);
        const auto khm_plain = kh_liga_font.shape_glyphs({0x1780u, 0x1781u}, true, false);
        assert(khm_plain.size() == 2 && khm_plain[0].glyph == 5 && khm_plain[1].glyph == 6);
        const auto khm_17b4 =
            kh_liga_font.shape_glyphs({0x1780u, 0x17B4u, 0x1781u}, true, false);
        assert(khm_17b4.size() == 3 && khm_17b4[0].glyph == 5 && khm_17b4[2].glyph == 6);
        assert(khm_17b4[0].cluster == 0 && khm_17b4[1].cluster == 0 && khm_17b4[2].cluster == 2);

        // Now add `rlig` on `khmr`: `rlig` DOES fire across `17B4` and `17B5`.
        const std::vector<uint8_t> gsub_rlig = build_otl_table(
            {{"khmr", {{"rlig", {0}}}}},
            {{"rlig", 4, 0, -1, {build_lig_subtable(5, {6}, 8)}}});
        TrueTypeFont kh_rlig_font;
        assert(kh_rlig_font.load_memory(
            build_synthetic_sfnt(1000, 800, -200, glyphs, {{"GSUB", gsub_rlig}})));
        for (uint32_t cp : {0x17B4u, 0x17B5u}) {
            const auto res = kh_rlig_font.shape_glyphs({0x1780u, cp, 0x1781u}, true, false);
            assert(res.size() == 2 && res[0].glyph == 8 && res[0].x_advance == 1400 &&
                   res[1].x_advance == 0);
        }
    }

    {
        // Font with `IgnoreMarks` (`LookupFlag = 0x0008`), mapped `GDEF` Mark
        // classes for `200C`, `200D`, `FE00`, `180B`, and `180F`, plus `Latn`,
        // `Arab`, and `Mong` `liga`:
        //  - `ZWNJ` (`200C`) STILL blocks `liga` in `Latn`, `Arab`, and `Mong`.
        //  - `ZWJ` (`200D`) ligates in `Latn` and when mapped `GDEF Mark` +
        //    `IgnoreMarks` in `Arab`, while unmapped `200D` blocks in `Arab`.
        //  - Mapped `GDEF Mark` `FE00` ligates in `Latn` under `IgnoreMarks`;
        //    `180B`/`180F` split Latin script runs (`size == 3`), and ligate in
        //    `Mong` (`0x1820..0x1821`) when `GDEF Mark` + `IgnoreMarks`.
        //  - Same glyph set with `LookupFlag = 0` keeps `180B`, `180F`, `FE00`,
        //    `200C` unligated and unmapped/flag-0 `Arab` `ZWJ` unligated.
        const std::vector<TestGlyphSpec> glyphs = {
            {0, 500, false, 0, 0, 0, 0},
            {' ', 0, false, 0, 0, 0, 0},
            {'A', 1100, true, 0, 0, 900, 700},     // 2
            {'B', 1100, true, 0, 0, 900, 700},     // 3
            {0, 1600, true, 0, 0, 1400, 700},      // 4: A_B
            {0x0628u, 1100, true, 0, 0, 900, 700}, // 5: BEH
            {0x062Au, 1100, true, 0, 0, 900, 700}, // 6: TEH
            {0, 1600, true, 0, 0, 1400, 700},      // 7: BEH_TEH
            {0x1820u, 1100, true, 0, 0, 900, 700}, // 8: MONG A
            {0x1821u, 1100, true, 0, 0, 900, 700}, // 9: MONG E
            {0, 1600, true, 0, 0, 1400, 700},      // 10: MONG_LIG
            {0x200Cu, 0, false, 0, 0, 0, 0},       // 11: mapped ZWNJ (GDEF Mark)
            {0x200Du, 0, false, 0, 0, 0, 0},       // 12: mapped ZWJ (GDEF Mark)
            {0x180Fu, 0, false, 0, 0, 0, 0},       // 13: mapped MVS (GDEF Mark)
            {0x180Bu, 0, false, 0, 0, 0, 0},       // 14: mapped FVS1 (GDEF Mark)
            {0xFE00u, 0, false, 0, 0, 0, 0},       // 15: mapped VS1 (GDEF Mark)
        };
        SfntByteBuf gdef;
        gdef.u32(0x00010000u);
        gdef.u16(12);
        gdef.u16(0);
        gdef.u16(0);
        gdef.u16(0);
        const auto gcd = build_classdef_fmt2({{1, 10, 1}, {11, 15, 3}});
        gdef.data.insert(gdef.data.end(), gcd.begin(), gcd.end());

        const std::vector<uint8_t> gsub_im = build_otl_table(
            {
                {"arab", {{"liga", {1}}}},
                {"latn", {{"liga", {0}}}},
                {"mong", {{"liga", {2}}}},
            },
            {
                {"liga", 4, 8, -1, {build_lig_subtable(2, {3}, 4)}},
                {"liga", 4, 8, -1, {build_lig_subtable(5, {6}, 7)}},
                {"liga", 4, 8, -1, {build_lig_subtable(8, {9}, 10)}},
            });
        TrueTypeFont im_font;
        assert(im_font.load_memory(
            build_synthetic_sfnt(1000, 800, -200, glyphs, {{"GSUB", gsub_im}, {"GDEF", gdef.data}})));

        // ZWNJ never ignored by IgnoreMarks:
        assert(im_font.shape_glyphs({'A', 0x200Cu, 'B'}, true, false).size() == 3);
        assert(im_font.shape_glyphs({0x0628u, 0x200Cu, 0x062Au}, true, true).size() == 3);
        assert(im_font.shape_glyphs({0x1820u, 0x200Cu, 0x1821u}, true, false).size() == 3);
        // Mapped GDEF Mark FE00 / ZWJ ligate in Latin under IgnoreMarks;
        // 180B / 180F split Latin (`size == 3`) and ligate in Mongolian:
        assert(im_font.shape_glyphs({'A', 0xFE00u, 'B'}, true, false)[0].glyph == 4);
        assert(im_font.shape_glyphs({'A', 0x200Du, 'B'}, true, false)[0].glyph == 4);
        assert(im_font.shape_glyphs({'A', 0x180Bu, 'B'}, true, false).size() == 3);
        assert(im_font.shape_glyphs({'A', 0x180Fu, 'B'}, true, false).size() == 3);
        assert(im_font.shape_glyphs({0x1820u, 0x180Bu, 0x1821u}, true, false)[0].glyph == 10);
        assert(im_font.shape_glyphs({0x1820u, 0x180Fu, 0x1821u}, true, false)[0].glyph == 10);
        const auto ara_map_im_zwj =
            im_font.shape_glyphs({0x0628u, 0x200Du, 0x062Au}, true, true);
        assert(ara_map_im_zwj.size() == 2 &&
               (ara_map_im_zwj[0].glyph == 7 || ara_map_im_zwj[1].glyph == 7));

        // Now remove `200D` from cmap (`unmapped` ZWJ) + LookupFlag=0 variant:
        std::vector<TestGlyphSpec> unm_glyphs = glyphs;
        unm_glyphs[12].codepoint = 0;
        TrueTypeFont unm_im_font;
        assert(unm_im_font.load_memory(build_synthetic_sfnt(
            1000, 800, -200, unm_glyphs, {{"GSUB", gsub_im}, {"GDEF", gdef.data}})));
        // Unmapped Arabic ZWJ blocks ligature even with IgnoreMarks (matches Blink/HB):
        assert(unm_im_font.shape_glyphs({0x0628u, 0x200Du, 0x062Au}, true, true).size() == 3);
        // Unmapped Latin ZWJ still ligates:
        assert(unm_im_font.shape_glyphs({'A', 0x200Du, 'B'}, true, false)[0].glyph == 4);

        const std::vector<uint8_t> gsub_f0 = build_otl_table(
            {
                {"arab", {{"liga", {1}}}},
                {"latn", {{"liga", {0}}}},
                {"mong", {{"liga", {2}}}},
            },
            {
                {"liga", 4, 0, -1, {build_lig_subtable(2, {3}, 4)}},
                {"liga", 4, 0, -1, {build_lig_subtable(5, {6}, 7)}},
                {"liga", 4, 0, -1, {build_lig_subtable(8, {9}, 10)}},
            });
        const std::vector<uint8_t> f0_bytes =
            build_synthetic_sfnt(1000, 800, -200, glyphs, {{"GSUB", gsub_f0}, {"GDEF", gdef.data}});
        TrueTypeFont f0_font;
        assert(f0_font.load_memory(f0_bytes));
        assert(f0_font.shape_glyphs({0x0628u, 0x200Du, 0x062Au}, true, true).size() == 3);
        assert(f0_font.shape_glyphs({'A', 0x200Du, 'B'}, true, false)[0].glyph == 4);
        assert(f0_font.shape_glyphs({'A', 0xFE00u, 'B'}, true, false)[0].glyph == 4);
        assert(f0_font.shape_glyphs({0x1820u, 0x180Bu, 0x1821u}, true, false).size() == 3);
        assert(f0_font.shape_glyphs({0x1820u, 0x180Fu, 0x1821u}, true, false).size() == 3);

        // RTL Arabic DOM layout with same-parity embeddings/isolates vs unmatched PDI/LRO/LRM:
        fr.clear_webfonts();
        fr.register_webfont("aralig", {[&] { return f0_bytes; }});
        for (uint32_t cp : {0x202Au, 0x202Bu, 0x202Cu, 0x202Eu, 0x2064u, 0x2066u, 0x2067u, 0x2068u,
                            0x2069u, 0x206Au, 0x206Fu}) {
            const std::string ara = encode_utf8(0x0628u) + encode_utf8(cp) + encode_utf8(0x062Au);
            assert(std::fabs(layout_inline_block_width("aralig", "dir=\"rtl\"", ara)
                                 ->dimensions.content.width - 32.0f) < 0.01f);
        }
        for (uint32_t cp : {0x200Eu, 0x202Du}) {
            const std::string ara = encode_utf8(0x0628u) + encode_utf8(cp) + encode_utf8(0x062Au);
            assert(std::fabs(layout_inline_block_width("aralig", "dir=\"rtl\"", ara)
                                 ->dimensions.content.width - 44.0f) < 0.01f);
        }
        // `<bdo dir="rtl">` (`unicode-bidi: isolate-override`) Arabic with unmatched
        // PDF (`202C`), unmatched PDI (`2069`), and same-dir RLO (`202E`):
        for (uint32_t cp : {0x202Cu, 0x2069u, 0x202Eu}) {
            const std::string ara = encode_utf8(0x0628u) + encode_utf8(cp) + encode_utf8(0x062Au);
            assert(std::fabs(layout_tag_width("bdo", "aralig", "dir=\"rtl\"", ara)
                                 ->dimensions.content.width - 32.0f) < 0.01f);
        }
        // Non-Default_Ignorable unassigned `0x0378` and Shorthand Format Control
        // `0x1BCA0` remain unhidden `.notdef` glyphs (not replaced by space):
        for (uint32_t cp : {0x0378u, 0x1BCA0u}) {
            const auto out = f0_font.shape_glyphs({'A', cp, 'B'}, true, false);
            assert(out.size() == 3 && out[1].glyph == 0 && out[1].x_advance == 500);
        }
    }

    // ---- 4. Mongolian `180B..180F` clusters stay attached to the base;
    //         non-ignorable cross-script mark `'A' + U+0483` stays distinct ----
    {
        const std::vector<TestGlyphSpec> mon_glyphs = {
            {0, 500, false, 0, 0, 0, 0},
            {' ', 0, false, 0, 0, 0, 0},
            {'A', 800, true, 0, 0, 700, 700},
            {'X', 800, true, 0, 0, 700, 700},
            {0x0483u, 0, false, 0, 0, 0, 0},
            {0x1820u, 800, true, 0, 0, 700, 700},
            {0x1821u, 800, true, 0, 0, 700, 700},
        };
        TrueTypeFont mon_font;
        assert(mon_font.load_memory(build_synthetic_sfnt(1000, 800, -200, mon_glyphs, {})));
        for (uint32_t vs : {0x180Bu, 0x180Cu, 0x180Du, 0x180Fu}) {
            const auto out = mon_font.shape_glyphs({0x1820u, vs, 0x1821u}, true, false);
            assert(out.size() == 3 && out[0].cluster == 0 && out[1].cluster == 0 &&
                   out[2].cluster == 2);
        }
        const auto cyr = mon_font.shape_glyphs({'A', 0x0483u, 'X'}, true, false);
        assert(cyr.size() == 3 && cyr[0].cluster == 0 && cyr[1].cluster == 1 &&
               cyr[2].cluster == 2);
    }

    // ---- 5. `font-variant-ligatures` & `font-feature-settings` cascade, `all: inherit`,
    //         `@supports`, `getComputedStyle`, DisplayList, generated content, painting,
    //         and mandatory Arabic joining preservation ----------------------
    {
        // Build an Arabic + Latin SFNT containing BOTH `init`/`medi`/`fina`
        // contextual joining AND `liga` (`A+B` -> `4`, `BEH+TEH` -> `7`) plus `rlig` (`BEH+ALEF` -> `12`).
        const std::vector<TestGlyphSpec> fvl_glyphs = {
            {0, 500, false, 0, 0, 0, 0},
            {' ', 0, false, 0, 0, 0, 0},
            {'A', 1100, true, 0, 0, 900, 700},     // 2: 22px
            {'B', 1100, true, 0, 0, 900, 700},     // 3: 22px
            {0, 1600, true, 0, 0, 1400, 700},      // 4: A_B = 32px
            {0x0628u, 1200, true, 0, 0, 900, 700}, // 5: BEH isol = 24px
            {0x062Au, 1200, true, 0, 0, 900, 700}, // 6: TEH isol = 24px
            {0, 1600, true, 0, 0, 1400, 700},      // 7: BEH_TEH = 32px
            {0, 800, true, 0, 0, 700, 500},        // 8: BEH init = 16px
            {0, 800, true, 0, 0, 700, 500},        // 9: TEH fina = 16px
            {0x0627u, 600, true, 0, 0, 500, 700},  // 10: ALEF = 12px
            {0, 1100, true, 0, 0, 900, 700},       // 11: ALEF fina = 22px
            {0, 1000, true, 0, 0, 800, 700},       // 12: BEH_ALEF rlig = 20px
        };
        auto build_single_sub = [](uint16_t from_gid, uint16_t to_gid) {
            SfntByteBuf st;
            st.u16(2); // format 2
            st.u16(8); // coverageOffset (after format, coverageOffset, glyphCount, substitute[0])
            st.u16(1); // glyphCount
            st.u16(to_gid);
            const auto cov = build_cov_fmt1({from_gid});
            st.data.insert(st.data.end(), cov.begin(), cov.end());
            return st.data;
        };
        const std::vector<uint8_t> arab_join_bytes = build_synthetic_sfnt(
            1000, 800, -200, fvl_glyphs,
            {{"GSUB",
              build_otl_table(
                  {
                      {"arab", {{"init", {0}}, {"fina", {1}}, {"rlig", {2}}, {"liga", {3}}}},
                      {"latn", {{"liga", {4}}}},
                  },
                  {
                      {"init", 1, 0, -1, {build_single_sub(5, 8)}},
                      {"fina", 1, 0, -1, {build_single_sub(6, 9)}},
                      {"rlig", 4, 0, -1, {build_lig_subtable(8, {10}, 12)}},
                      {"liga", 4, 0, -1, {build_lig_subtable(8, {9}, 7)}},
                      {"liga", 4, 0, -1, {build_lig_subtable(2, {3}, 4)}},
                  })}});
        TrueTypeFont arab_join_font;
        assert(arab_join_font.load_memory(arab_join_bytes));

        // Direct font shaping: normal disables nothing -> `AB`=1600, `BEH+TEH`=1600, `BEH+ALEF`=1000;
        // `LigatureFlags::None` disables `liga` -> `AB`=2200, `BEH+TEH` keeps `init+fina` joining = 1600 (glyphs 9,8)!
        const auto lat_on = arab_join_font.shape_glyphs({'A', 'B'}, true, false, TrueTypeFont::kLigNormal);
        assert(lat_on.size() == 1 && lat_on[0].glyph == 4);
        const auto lat_off = arab_join_font.shape_glyphs({'A', 'B'}, true, false, TrueTypeFont::kLigNone);
        assert(lat_off.size() == 2 && lat_off[0].glyph == 2 && lat_off[1].glyph == 3);
        const auto ara_off = arab_join_font.shape_glyphs({0x0628u, 0x062Au}, true, true, TrueTypeFont::kLigNone);
        assert(ara_off.size() == 2 && ara_off[0].glyph == 9 && ara_off[1].glyph == 8);
        const auto ara_rlig = arab_join_font.shape_glyphs({0x0628u, 0x0627u}, true, true, TrueTypeFont::kLigNone);
        assert(ara_rlig.size() == 1 && ara_rlig[0].glyph == 12);

        fr.clear_webfonts();
        fr.register_webfont("row97", {[&] { return space_font_bytes; }});
        fr.register_webfont("fvljoin", {[&] { return arab_join_bytes; }});

        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(<!doctype html><html><head><style>
            body { margin: 0; font-family: row97; font-size: 20px; }
            .ibox { display: inline-block; white-space: pre; }
            .sup { color: rgb(1,2,3); }
            @supports (font-variant-ligatures: none) {
                .sup { font-variant-ligatures: none; }
            }
            .gen::before { content: "AB"; }
        </style></head><body>
            <div id="norm" class="ibox">AB</div>
            <div id="none" class="ibox" style="font-variant-ligatures: none">AB</div>
            <div id="nocm" class="ibox" style="font-variant-ligatures: no-common-ligatures">AB</div>
            <div id="ffs" class="ibox" style="font-feature-settings: 'liga' 0">AB</div>
            <div id="ffs_clig" class="ibox" style="font-feature-settings: 'clig' 0">AB</div>
            <div id="p_none" style="font-variant-ligatures: none">
                <span id="c_inh" class="ibox">AB</span>
                <span id="c_all" class="ibox" style="all: inherit; display: inline-block; white-space: pre">AB</span>
                <span id="c_rst" class="ibox" style="font-variant-ligatures: normal">AB</span>
                <span id="c_sh" class="ibox" style="font: 20px row97">AB</span>
            </div>
            <div id="p_ffs" style="font-feature-settings: 'liga' 0">
                <span id="c_ffs_all" class="ibox" style="all: inherit; display: inline-block; white-space: pre">AB</span>
            </div>
            <div id="sup" class="ibox sup">AB</div>
            <div id="gen_none" class="ibox gen" style="font-variant-ligatures: none"></div>
            <div id="gen_ffs" class="ibox gen" style="font-feature-settings: 'liga' 0"></div>
            <div id="gen_norm" class="ibox gen"></div>
            <div id="zwj_none" class="ibox" style="font-variant-ligatures: none">A&#x200D;B</div>
            <div id="ara_none" class="ibox" style="font-family: fvljoin; font-variant-ligatures: none">&#x0628;&#x062A;</div>
            <div id="ara_rlig" class="ibox" style="font-family: fvljoin; font-variant-ligatures: none">&#x0628;&#x0627;</div>
        </body></html>)HTML");
        auto eval_w = [&](const char* id) {
            return page.js.eval(std::string("Math.round(document.getElementById('") + id +
                                "').getBoundingClientRect().width * 100) / 100")
                .to_string();
        };
        assert(eval_w("norm") == "32");
        assert(eval_w("none") == "44");
        assert(eval_w("nocm") == "44");
        assert(eval_w("ffs") == "44");
        assert(eval_w("ffs_clig") == "44");
        assert(eval_w("c_inh") == "44");
        assert(eval_w("c_all") == "44");
        assert(eval_w("c_rst") == "32");
        assert(eval_w("c_sh") == "32");
        assert(eval_w("c_ffs_all") == "44");
        assert(eval_w("sup") == "44");
        assert(page.js.eval("getComputedStyle(document.getElementById('none')).fontVariantLigatures").to_string() == "none");
        assert(page.js.eval("getComputedStyle(document.getElementById('c_inh')).fontVariantLigatures").to_string() == "none");
        assert(page.js.eval("getComputedStyle(document.getElementById('c_all')).fontVariantLigatures").to_string() == "none");
        assert(page.js.eval("getComputedStyle(document.getElementById('c_sh')).fontVariantLigatures").to_string() == "normal");
        assert(eval_w("gen_none") == "44");
        assert(eval_w("gen_ffs") == "44");
        assert(eval_w("gen_norm") == "32");
        assert(eval_w("zwj_none") == "44");
        // Arabic joining (`init`+`fina` = 16+16 = 32px) and `rlig` (`20px`) remain intact under `none`:
        assert(eval_w("ara_none") == "32");
        assert(eval_w("ara_rlig") == "20");

        // DisplayList & BitmapRenderer pixel check: `font-variant-ligatures: none` reaches DrawTextCommand
        // and renders two separate glyphs rather than one ligated glyph.
        auto paint_right_edge = [&](const std::string& extra_style, const std::string& html_inner) {
            auto d = HtmlParser::parse("<!doctype html><html><body style=\"margin:0;background:#fff\">"
                                       "<div style=\"color:#000;font-family:row97;font-size:20px;" +
                                       extra_style + "\">" + html_inner + "</div></body></html>");
            StyleResolver sr = DocumentStyles::build_resolver(*d, nullptr, 160.0f, 40.0f);
            auto r = LayoutTree::build(d, sr, 160.0f, 40.0f);
            const DisplayList dl = DisplayList::build(r);
            BitmapRenderer bmp(160, 40);
            bmp.render(dl);
            int max_x = -1;
            for (int y = 0; y < 40; ++y) {
                for (int x = 0; x < 160; ++x) {
                    if (bmp.get_pixel(x, y).r < 200) max_x = std::max(max_x, x);
                }
            }
            return std::pair<DisplayList, int>{dl, max_x};
        };
        const auto [dl_on, right_on] = paint_right_edge("font-variant-ligatures:normal;", "AB");
        const auto [dl_off, right_off] = paint_right_edge("font-variant-ligatures:none;", "AB");
        bool saw_on = false, saw_off = false;
        for (const auto& cmd : dl_on.commands()) {
            if (const auto* dt = std::get_if<DrawTextCommand>(&cmd)) {
                if (dt->text == "AB") saw_on = (dt->font_ligatures == TrueTypeFont::kLigNormal);
            }
        }
        for (const auto& cmd : dl_off.commands()) {
            if (const auto* dt = std::get_if<DrawTextCommand>(&cmd)) {
                if (dt->text == "AB") saw_off = (dt->font_ligatures == TrueTypeFont::kLigNone);
            }
        }
        assert(saw_on && saw_off && right_on >= 0 && right_off > right_on + 6);
    }

    // ---- 6. `<bdo dir="rtl">` (`isolate-override`) & `isolate-override` break Latin
    //         ligatures by visual reversal while keeping combining marks attached ---
    {
        fr.clear_webfonts();
        fr.register_webfont("row97", {[&] { return space_font_bytes; }});

        for (uint32_t cp : {0u, 0x202Cu, 0x2069u, 0x2062u, 0x180Fu, 0x200Du}) {
            const std::string inner = cp ? ("A" + encode_utf8(cp) + "B") : std::string("AB");
            assert(std::fabs(layout_tag_width("bdo", "row97", "dir=\"rtl\"", inner)
                                 ->dimensions.content.width - 44.0f) < 0.01f);
        }
        // Leading `U+180F` and `unicode-bidi: isolate-override` (`direction: rtl`):
        assert(std::fabs(layout_tag_width("bdo", "row97", "dir=\"rtl\"", encode_utf8(0x180Fu) + "AB")
                             ->dimensions.content.width - 44.0f) < 0.01f);
        {
            TestPage p(TestPage::WithUrl{});
            p.load("<!doctype html><html><body style=\"margin:0\">"
                   "<bdo id=\"b\" dir=\"rtl\" style=\"display:inline-block;font-family:row97;font-size:20px\">AB</bdo>"
                   "<div id=\"io\" style=\"display:inline-block;direction:rtl;unicode-bidi:isolate-override;font-family:row97;font-size:20px\">AB</div>"
                   "</body></html>");
            assert(p.js.eval("getComputedStyle(document.getElementById('b')).unicodeBidi").to_string() == "isolate-override");
            assert(p.js.eval("Math.round(document.getElementById('b').getBoundingClientRect().width * 100) / 100").to_string() == "44");
            assert(p.js.eval("Math.round(document.getElementById('io').getBoundingClientRect().width * 100) / 100").to_string() == "44");
        }
        // Combining mark stays attached to `'b'` (visual cluster `b\u0301a`, not `\u0301ba`):
        const std::vector<TestGlyphSpec> bdo_mark_glyphs = {
            {0, 500, false, 0, 0, 0, 0},
            {' ', 0, false, 0, 0, 0, 0},
            {'a', 800, true, 0, 0, 700, 700},     // 2
            {'b', 800, true, 0, 0, 700, 700},     // 3
            {0x0301u, 0, false, 0, 0, 0, 0},      // 4
        };
        const auto mark_bytes = build_synthetic_sfnt(1000, 800, -200, bdo_mark_glyphs, {});
        fr.clear_webfonts();
        fr.register_webfont("bdomark", {[&] { return mark_bytes; }});
        const auto rev_clusters = fr.shape_text("\xCC\x81" "ba", 20.0f, 400, "bdomark", false, true,
                                                /*visual_rtl=*/true, /*pre_reversed=*/true);
        assert(rev_clusters.size() == 3 && rev_clusters[0].glyph == 3 &&
               rev_clusters[1].glyph == 4 && rev_clusters[2].glyph == 2);

        // BitmapRenderer pixel check: `<bdo dir="rtl">AB</bdo>` paints two unligated glyphs (`44px`),
        // not a single `32px` ligature.
        fr.clear_webfonts();
        fr.register_webfont("row97", {[&] { return space_font_bytes; }});
        auto paint_bdo = [&](const std::string& html) {
            auto d = HtmlParser::parse(html);
            StyleResolver sr = DocumentStyles::build_resolver(*d, nullptr, 160.0f, 40.0f);
            auto r = LayoutTree::build(d, sr, 160.0f, 40.0f);
            BitmapRenderer bmp(160, 40);
            bmp.render(DisplayList::build(r));
            int max_x = -1;
            for (int y = 0; y < 40; ++y) {
                for (int x = 0; x < 160; ++x) {
                    if (bmp.get_pixel(x, y).r < 200) max_x = std::max(max_x, x);
                }
            }
            return max_x;
        };
        const int bdo_ltr = paint_bdo("<!doctype html><html><body style=\"margin:0;background:#fff\"><bdo dir=\"ltr\" style=\"color:#000;font-family:row97;font-size:20px\">AB</bdo></body></html>");
        const int bdo_rtl = paint_bdo("<!doctype html><html><body style=\"margin:0;background:#fff\"><bdo dir=\"rtl\" style=\"color:#000;font-family:row97;font-size:20px\">AB</bdo></body></html>");
        assert(bdo_ltr >= 0 && bdo_rtl > bdo_ltr + 6);
    }

    // ---- 7. Canvas 2D `measureText` & `fillText` run splits across
    //         TreatAsZeroWidthSpaceInComplexScript, `U+2067` (RLI), and `U+202E` (RLO) ----
    {
        const std::vector<TestGlyphSpec> ara_c_glyphs = {
            {0, 500, false, 0, 0, 0, 0},
            {' ', 0, false, 0, 0, 0, 0},
            {0x0628u, 1100, true, 0, 0, 900, 700}, // 2: BEH (22px)
            {0x062Au, 1100, true, 0, 0, 900, 700}, // 3: TEH (22px)
            {0, 1600, true, 0, 0, 1400, 700},      // 4: BEH_TEH (32px)
        };
        const auto ara_c_bytes = build_synthetic_sfnt(
            1000, 800, -200, ara_c_glyphs,
            {{"GSUB",
              build_otl_table({{"arab", {{"liga", {0}}}}},
                              {{"liga", 4, 0, -1, {build_lig_subtable(2, {3}, 4)}}})}});

        fr.clear_webfonts();
        fr.register_webfont("row97", {[&] { return space_font_bytes; }});
        fr.register_webfont("aracan", {[&] { return ara_c_bytes; }});

        TestPage page;
        page.js.eval(R"JS(
            var cv = document.createElement('canvas');
            cv.width = 200; cv.height = 40;
            var ctx = cv.getContext('2d');
            ctx.font = '20px row97';
            function w(s) { return Math.round(ctx.measureText(s).width * 100) / 100; }
        )JS");
        assert(page.js.eval("w('AB')").to_string() == "32");
        for (const char* esc : {"\\u200D", "\\u2062", "\\u2066", "\\u2068", "\\u2069"}) {
            assert(page.js.eval(std::string("w('A") + esc + "B')").to_string() == "32");
        }
        for (const char* esc : {"\\u00AD", "\\u180E", "\\u200B", "\\u200E", "\\u200F",
                                "\\u202A", "\\u202B", "\\u202C", "\\u202D", "\\u202E",
                                "\\uFEFF", "\\u2067"}) {
            assert(page.js.eval(std::string("w('A") + esc + "B')").to_string() == "44");
        }
        // `U+202E` (RLO) breaks Latin ligatures in Canvas even before `AB` (`76` for `AB\u202EAB`),
        // while keeping Arabic `\u0628\u062A` ligated when reversed back to logical order!
        assert(page.js.eval("w('\\u202EAB')").to_string() == "44");
        assert(page.js.eval("w('AB\\u202EAB')").to_string() == "76");

        page.js.eval("ctx.font = '20px aracan';");
        assert(page.js.eval("w('\\u0628\\u062A')").to_string() == "32");
        assert(page.js.eval("w('\\u0628\\u061C\\u062A')").to_string() == "32");
        assert(page.js.eval("w('\\u0628\\u2069\\u062A')").to_string() == "32");
        for (const char* esc : {"\\u2066", "\\u2067", "\\u2068"}) {
            assert(page.js.eval(std::string("w('\\u0628") + esc + "\\u062A')").to_string() == "44");
        }

        // `fillText` ink check matches `measureText`: `A\u200BB` and `\u202EAB` paint wider than `AB`.
        page.js.eval(R"JS(
            function inkMax(str) {
                var c = document.createElement('canvas'); c.width = 160; c.height = 40;
                var g = c.getContext('2d'); g.font = '20px row97'; g.fillStyle = '#000';
                g.fillText(str, 10, 30);
                var d = g.getImageData(0, 0, 160, 40).data;
                var hi = -1;
                for (var x = 0; x < 160; x++) {
                    for (var y = 0; y < 40; y++) { if (d[(y * 160 + x) * 4 + 3] > 0) { hi = x; break; } }
                }
                return hi;
            }
            var hi_lig = inkMax('AB'), hi_zws = inkMax('A\u200BB'), hi_rlo = inkMax('\u202EAB');
        )JS");
        assert(page.js.eval("hi_lig > 10 && hi_zws > hi_lig + 6 && hi_rlo > hi_lig + 6").to_string() == "true");
    }

    // ---- 8. `font-variant-ligatures` & `font` declaration-block grammar, reset,
    //         collapse, canonical computed order, `@supports`, and `font-variant` ----
    {
        fr.clear_webfonts();
        fr.register_webfont("row97", {[&] { return space_font_bytes; }});

        TestPage page(TestPage::WithUrl{});
        page.load(R"HTML(<!doctype html><html><head><style>
            body { margin: 0; font-family: row97; font-size: 20px; }
            .ibox { display: inline-block; white-space: pre; }
            @supports (font-variant-ligatures: nonsense) { #bad_sup { font-variant-ligatures: none; } }
            @supports (font-variant-ligatures: none common-ligatures) { #bad_sup2 { font-variant-ligatures: none; } }
            @supports (font-variant-ligatures: common-ligatures no-contextual) { #good_sup { font-variant-ligatures: no-common-ligatures; } }
            #fv_mixed { font-variant: small-caps no-common-ligatures; }
            #fv_caps_reset_parent { font-variant-ligatures: none; }
            #fv_caps_reset { font-variant: small-caps tabular-nums; }
        </style></head><body>
            <div id="bad_sup" class="ibox">AB</div>
            <div id="bad_sup2" class="ibox">AB</div>
            <div id="good_sup" class="ibox">AB</div>
            <div id="fv_mixed" class="ibox">AB</div>
            <div id="fv_caps_reset_parent"><span id="fv_caps_reset" class="ibox">AB</span></div>
            <div id="probe"></div>
        </body></html>)HTML");

        auto w = [&](const char* id) {
            return page.js.eval(std::string("Math.round(document.getElementById('") + id +
                                "').getBoundingClientRect().width * 100) / 100")
                .to_string();
        };
        assert(w("bad_sup") == "32");
        assert(w("bad_sup2") == "32");
        assert(w("good_sup") == "44");
        assert(w("fv_mixed") == "44");
        assert(w("fv_caps_reset") == "32");

        // Invalid `font-variant-ligatures` values are rejected everywhere:
        assert(page.js.eval(R"JS((function() {
            var bad = ['nonsense', 'none common-ligatures', 'common-ligatures common-ligatures',
                       'common-ligatures no-common-ligatures', 'only-common-ligatures', 'no-contextual-alt'];
            for (var i = 0; i < bad.length; i++) {
                var d = document.createElement('div');
                document.body.appendChild(d);
                d.setAttribute('style', 'font-variant-ligatures: ' + bad[i]);
                if (d.style.length !== 0 || d.style.cssText !== '') return 'attr:' + bad[i];
                if (getComputedStyle(d).fontVariantLigatures !== 'normal') return 'cs:' + bad[i];
                document.body.removeChild(d);
                var d2 = document.createElement('div');
                d2.style.setProperty('font-variant-ligatures', bad[i]);
                if (d2.style.length !== 0) return 'setp:' + bad[i];
                var st = document.createElement('style');
                st.textContent = '#r' + i + ' { font-variant-ligatures: ' + bad[i] + '; }';
                document.head.appendChild(st);
                var len = st.sheet.cssRules[0].style.length;
                document.head.removeChild(st);
                if (len !== 0) return 'sheet:' + bad[i];
            }
            return 'ok';
        })())JS")
                   .to_string() == "ok");

        // Canonical computed order (`common -> discretionary -> historical -> contextual`)
        // vs preserved authored order in declaration block:
        assert(page.js.eval(R"JS((function() {
            var d = document.getElementById('probe');
            d.setAttribute('style', 'font-variant-ligatures: no-contextual common-ligatures');
            return d.style.fontVariantLigatures + '|' + getComputedStyle(d).fontVariantLigatures;
        })())JS")
                   .to_string() == "no-contextual common-ligatures|common-ligatures no-contextual");

        // `font` resets `font-variant-ligatures` in the declaration block, trailing `normal`
        // collapses back into `font`, `removeProperty("font")` leaves an empty block,
        // non-CSS2 `font-variant-*` or resettable font longhands prevent `getComputedStyle(el).font`
        // serialization, and 5 prefix tokens (`normal` x5) are rejected:
        assert(page.js.eval(R"JS((function() {
            var d = document.getElementById('probe');
            d.setAttribute('style', 'font-variant-ligatures: none; font: 12px serif');
            if (d.style.cssText !== 'font: 12px serif;' || d.style.fontVariantLigatures !== 'normal') return 'r1';
            d.setAttribute('style', 'font-variant-ligatures: none; font: inherit');
            if (d.style.cssText !== 'font: inherit;') return 'r2:' + d.style.cssText;
            d.setAttribute('style', 'font: italic 700 20px/2 serif; font-variant-ligatures: normal');
            if (d.style.cssText !== 'font: italic 700 20px / 2 serif;') return 'c1:' + d.style.cssText;
            d.style.removeProperty('font');
            if (d.style.length !== 0 || d.style.cssText !== '') return 'rm:' + d.style.cssText;
            d.setAttribute('style', 'font: 12px serif; font-variant-ligatures: none');
            if (d.style.font !== '' || getComputedStyle(d).font !== '') return 'nc:' + getComputedStyle(d).font;
            d.setAttribute('style', 'font: 12px serif; font-kerning: none');
            if (getComputedStyle(d).font !== '') return 'kern:' + getComputedStyle(d).font;
            d.setAttribute('style', 'font: normal normal normal normal normal 12px serif');
            if (d.style.length !== 0) return 'p5';
            d.setAttribute('style', 'font: oblique 14deg normal normal normal 12px serif');
            if (d.style.length !== 19) return 'obl4:' + d.style.length;
            return 'ok';
        })())JS")
                   .to_string() == "ok");
    }
}
