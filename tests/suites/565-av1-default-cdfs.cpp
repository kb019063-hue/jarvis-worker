// Phase 565, finding 565: normative AV1 tile-default CDFs and contexts.
//
// The checksum covers the selected default CDF tables from AV1 v1.0.0
// Errata 1, §10. The small assertions below also pin down table dimensions
// and the context-selection rules used by the reduced Profile 0 intra path.
TEST(av1_default_cdfs_match_normative_tables_and_select_contexts) {
    using namespace litebird;

    auto cdfs = Av1CdfContext::from_defaults();
    uint64_t hash = 14695981039346656037ull;
    size_t value_count = 0;
    const auto add_row = [&](std::span<uint16_t> row) {
        assert(row.size() >= 3);
        assert(row[row.size() - 2] == 32768);
        assert(row.back() == 0);
        for (size_t i = 1; i + 2 < row.size(); ++i) {
            assert(row[i] > row[i - 1]);
        }
        for (uint16_t value : row) {
            hash ^= static_cast<uint8_t>(value & 0xffu);
            hash *= 1099511628211ull;
            hash ^= static_cast<uint8_t>(value >> 8u);
            hash *= 1099511628211ull;
            ++value_count;
        }
    };

    // The order matches the selected spec table declarations. The fixed
    // digest detects a wrong value, row order, or omitted context anywhere in
    // the default CDF entries covered by this implementation.
    for (unsigned above = 0; above < 5; ++above) {
        for (unsigned left = 0; left < 5; ++left) {
            add_row(cdfs.intra_frame_y_mode(above, left));
        }
    }
    for (unsigned group = 0; group < 4; ++group) add_row(cdfs.y_mode(group));
    for (unsigned luma_mode = 0; luma_mode < 13; ++luma_mode) {
        add_row(cdfs.uv_mode(false, luma_mode));
    }
    for (unsigned luma_mode = 0; luma_mode < 13; ++luma_mode) {
        add_row(cdfs.uv_mode(true, luma_mode));
    }
    for (unsigned mode = 0; mode < 8; ++mode) add_row(cdfs.angle_delta(mode));
    add_row(cdfs.intrabc());
    for (unsigned width : {8u, 16u, 32u, 64u, 128u}) {
        for (unsigned context = 0; context < 4; ++context) {
            add_row(cdfs.partition(width, context));
        }
    }
    for (unsigned context = 0; context < 3; ++context) add_row(cdfs.skip(context));
    for (unsigned width : {8u, 16u, 32u, 64u}) {
        for (unsigned context = 0; context < 3; ++context) {
            add_row(cdfs.tx_size(width, context));
        }
    }
    add_row(cdfs.filter_intra_mode());
    for (unsigned block_size = 0; block_size < 22; ++block_size) {
        add_row(cdfs.filter_intra(block_size));
    }
    for (unsigned q_context = 0; q_context < 4; ++q_context) {
        for (unsigned tx_size = 0; tx_size < 5; ++tx_size) {
            for (unsigned context = 0; context < 13; ++context) {
                add_row(cdfs.txb_skip(q_context, tx_size, context));
            }
        }
    }
    add_row(cdfs.eob_pt_16_luma_2d());
    for (unsigned context = 0; context < 3; ++context) {
        add_row(cdfs.eob_extra_4x4_luma(context));
    }
    for (unsigned context = 0; context < 4; ++context) {
        add_row(cdfs.coeff_base_eob_4x4_luma(context));
    }
    for (unsigned context = 0; context < 26; ++context) {
        add_row(cdfs.coeff_base_4x4_luma(context));
    }
    for (unsigned context = 0; context < 21; ++context) {
        add_row(cdfs.coeff_br_4x4_luma(context));
    }
    for (unsigned context = 0; context < 3; ++context) {
        add_row(cdfs.dc_sign_luma(context));
    }
    for (unsigned bsize_ctx = 0; bsize_ctx < 7; ++bsize_ctx) {
        for (unsigned context = 0; context < 3; ++context) {
            add_row(cdfs.pal_y_mode(bsize_ctx, context));
        }
    }
    for (unsigned context = 0; context < 2; ++context) add_row(cdfs.pal_uv_mode(context));
    for (unsigned bsize_ctx = 0; bsize_ctx < 7; ++bsize_ctx) {
        add_row(cdfs.pal_y_size(bsize_ctx));
        add_row(cdfs.pal_uv_size(bsize_ctx));
    }
    for (unsigned size_minus_2 = 0; size_minus_2 < 7; ++size_minus_2) {
        for (unsigned color_context = 0; color_context < 5; ++color_context) {
            add_row(cdfs.pal_y_color(size_minus_2, color_context));
            add_row(cdfs.pal_uv_color(size_minus_2, color_context));
        }
    }
    assert(value_count == 2820);
    assert(hash == 0x21c3d2148654dc83ull);

    // Palette_Color_Context scores (10): only 2 and 5..8 map to contexts.
    for (unsigned score = 0; score < 9; ++score) {
        unsigned context = 99;
        const bool has = Av1CdfContext::palette_color_context(score, context);
        constexpr int kMap[9] = {-1, -1, 0, -1, -1, 4, 3, 2, 1};
        assert(has == (kMap[score] >= 0));
        if (has) assert(context == static_cast<unsigned>(kMap[score]));
    }
    assert(Av1CdfContext::palette_color_multiplier(0) == 1);
    assert(Av1CdfContext::palette_color_multiplier(1) == 2);
    assert(Av1CdfContext::palette_color_multiplier(2) == 2);

    constexpr unsigned kIntraModeContexts[] = {0, 1, 2, 3, 4, 4, 4, 4, 3, 0, 1, 2, 0};
    for (unsigned mode = 0; mode < 13; ++mode) {
        unsigned context = 99;
        assert(Av1CdfContext::intra_mode_context(mode, context));
        assert(context == kIntraModeContexts[mode]);
    }
    unsigned invalid_context = 99;
    assert(!Av1CdfContext::intra_mode_context(13, invalid_context));

    constexpr unsigned kSizeGroups[] = {
        0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3,
        3, 3, 3, 3, 3, 0, 0, 1, 1, 2, 2
    };
    for (unsigned block_size = 0; block_size < 22; ++block_size) {
        unsigned group = 99;
        assert(Av1CdfContext::block_size_group(block_size, group));
        assert(group == kSizeGroups[block_size]);
    }
    unsigned invalid_group = 99;
    assert(!Av1CdfContext::block_size_group(22, invalid_group));

    unsigned partition_ctx = 99;
    assert(Av1CdfContext::partition_context(32, true, 2, true, 3, partition_ctx));
    assert(partition_ctx == 1); // left*2 + above, with only above narrower
    assert(Av1CdfContext::partition_context(32, true, 3, true, 2, partition_ctx));
    assert(partition_ctx == 2);
    assert(!Av1CdfContext::partition_context(12, true, 1, true, 1, partition_ctx));
    const auto selected_partition = cdfs.partition_for_block(32, true, 2, true, 3);
    assert(selected_partition.size() == 11 && selected_partition[0] == 7689);
    assert(cdfs.partition(12, 0).empty());
    assert(cdfs.partition(32, 4).empty());

    const auto selected_skip = cdfs.skip_for_neighbors(true, true, true, false);
    assert(selected_skip.size() == 3 && selected_skip[0] == 16515);
    assert(Av1CdfContext::skip_context(false, true, true, true) == 1);
    const auto selected_intra = cdfs.intra_frame_y_mode_for_neighbors(true, 5, true, 2);
    assert(selected_intra.size() == 14 && selected_intra[0] == 8356);
    const auto unavailable_intra = cdfs.intra_frame_y_mode_for_neighbors(false, 99, false, 99);
    assert(unavailable_intra.size() == 14 && unavailable_intra[0] == 15588);
    const auto selected_y_mode = cdfs.y_mode_for_block_size(6);
    assert(selected_y_mode.size() == 14 && selected_y_mode[0] == 19770);
    assert(cdfs.y_mode_for_block_size(22).empty());

    assert(Av1CdfContext::uv_cfl_allowed(false, true, 32));
    assert(!Av1CdfContext::uv_cfl_allowed(false, true, 64));
    assert(Av1CdfContext::uv_cfl_allowed(true, true, 64));
    assert(!Av1CdfContext::uv_cfl_allowed(true, false, 32));
    assert(!Av1CdfContext::uv_cfl_allowed(false, false, 0));
    const auto cfl_allowed = cdfs.uv_mode_for_block(false, true, 32, 12);
    const auto cfl_not_allowed = cdfs.uv_mode_for_block(false, true, 64, 12);
    assert(cfl_allowed.size() == 15 && cfl_allowed[0] == 3144);
    assert(cfl_not_allowed.size() == 14 && cfl_not_allowed[0] == 12124);
    assert(cdfs.uv_mode_for_block(false, false, 0, 0).empty());
    assert(cdfs.angle_delta_for_mode(1)[0] == 2180); // V_PRED
    assert(cdfs.angle_delta_for_mode(8)[0] == 3605); // D67_PRED
    assert(cdfs.angle_delta_for_mode(0).empty());
    assert(cdfs.angle_delta_for_mode(9).empty());

    auto other_tile = Av1CdfContext::from_defaults();
    auto mutable_row = cdfs.y_mode(0);
    auto untouched_row = other_tile.y_mode(0);
    const uint16_t original_other_tile_value = untouched_row[0];
    const uint8_t zero_code[] = {0x00};
    Av1EntropyDecoder entropy;
    uint8_t symbol = 99;
    assert(entropy.reset(zero_code, sizeof(zero_code)));
    assert(entropy.read_symbol(mutable_row, symbol));
    assert(symbol == 0 && mutable_row[0] != original_other_tile_value);
    assert(untouched_row[0] == original_other_tile_value);

    assert(cdfs.tx_size(32, 2)[0] == 24302);
    assert(cdfs.filter_intra(3)[0] == 7866);
    assert(cdfs.txb_skip(3, 4, 12)[0] == 16384);
    assert(cdfs.tx_size(128, 0).empty());
    assert(cdfs.txb_skip(4, 0, 0).empty());
    assert(cdfs.eob_pt_16_luma_2d().size() == 6);
    assert(cdfs.eob_pt_16_luma_2d()[0] == 840);
    assert(cdfs.eob_extra_4x4_luma(0)[0] == 16961);
    assert(cdfs.eob_extra_4x4_luma(2)[0] == 7621);
    assert(cdfs.eob_extra_4x4_luma(3).empty());
    assert(cdfs.coeff_base_eob_4x4_luma(0)[0] == 17837);
    assert(cdfs.coeff_base_eob_4x4_luma(3)[0] == 24926);
    assert(cdfs.coeff_base_eob_4x4_luma(4).empty());
    assert(cdfs.coeff_base_4x4_luma(0)[0] == 4034);
    assert(cdfs.coeff_base_4x4_luma(25)[0] == 2833);
    assert(cdfs.coeff_base_4x4_luma(26).empty());
    assert(cdfs.coeff_br_4x4_luma(0).size() == 5);
    assert(cdfs.coeff_br_4x4_luma(0)[0] == 14298);
    assert(cdfs.coeff_br_4x4_luma(20)[0] == 3034);
    assert(cdfs.coeff_br_4x4_luma(21).empty());
    assert(cdfs.dc_sign_luma(0)[0] == 16000);
    assert(cdfs.dc_sign_luma(3).empty());
}
