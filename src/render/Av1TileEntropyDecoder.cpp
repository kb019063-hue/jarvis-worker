#include "litebird/render/Av1TileEntropyDecoder.hpp"

#include <algorithm>

namespace litebird {

bool Av1TileEntropyDecoder::reset(std::span<const uint8_t> tile_data,
                                  bool disable_cdf_update) {
    cdfs_ = Av1CdfContext::from_defaults();
    update_cdf_ = !disable_cdf_update;
    finished_ = false;
    has_consumed_symbols_ = false;
    has_decoded_block_prefix_ = false;
    has_decoded_txb_ = false;
    block_skip_ = 0;
    txb_skip_present_ = false;
    txb_all_zero_ = 0;
    valid_ = entropy_.reset(tile_data.data(), tile_data.size());
    return valid_;
}

bool Av1TileEntropyDecoder::reset_from_tile(const AvifContainer::Item& item,
                                             const Av1Decoder::FrameHeader& frame,
                                             const Av1Decoder::Tile& tile) {
    const std::size_t tile_count = static_cast<std::size_t>(frame.tile_cols) * frame.tile_rows;
    if (!frame.parsed || frame.tile_cols == 0 || frame.tile_rows == 0 ||
        tile.index >= tile_count || tile.payload_size == 0 ||
        tile.payload_offset > item.payload.size() ||
        tile.payload_size > item.payload.size() - tile.payload_offset) {
        return reset(std::span<const uint8_t>{}, frame.disable_cdf_update);
    }

    const auto tile_data = std::span<const uint8_t>(
        item.payload.data() + tile.payload_offset, tile.payload_size);
    return reset(tile_data, frame.disable_cdf_update);
}

bool Av1TileEntropyDecoder::fail() {
    valid_ = false;
    return false;
}

bool Av1TileEntropyDecoder::read_cdf(std::span<uint16_t> cdf, uint8_t& symbol) {
    if (!valid_ || finished_ || cdf.empty()) return fail();
    if (!entropy_.read_symbol(cdf, symbol, update_cdf_)) return fail();
    has_consumed_symbols_ = true;
    return true;
}

bool Av1TileEntropyDecoder::read_bit(uint8_t& bit) {
    if (!valid_ || finished_) return fail();
    if (!entropy_.read_bit(bit)) return fail();
    has_consumed_symbols_ = true;
    return true;
}

bool Av1TileEntropyDecoder::read_literal(unsigned bit_count, uint32_t& value) {
    if (!valid_ || finished_) return fail();
    if (!entropy_.read_literal(bit_count, value)) return fail();
    has_consumed_symbols_ = true;
    return true;
}

bool Av1TileEntropyDecoder::read_coefficient_golomb(uint32_t& value) {
    uint8_t bit = 0;
    unsigned unary_length = 0;
    do {
        if (!read_bit(bit)) return false;
        if (++unary_length > 20) return fail();
    } while (bit == 0);

    uint32_t decoded = 1;
    for (unsigned i = 1; i < unary_length; ++i) {
        if (!read_bit(bit)) return false;
        decoded = (decoded << 1u) | bit;
    }
    value = decoded - 1u;
    return true;
}

bool Av1TileEntropyDecoder::read_partition(unsigned block_width,
                                           bool above_available,
                                           unsigned above_width_log2,
                                           bool left_available,
                                           unsigned left_height_log2,
                                           uint8_t& symbol) {
    return read_cdf(cdfs_.partition_for_block(block_width, above_available,
                                              above_width_log2, left_available,
                                              left_height_log2), symbol);
}

bool Av1TileEntropyDecoder::read_skip(bool above_available, bool above_skip,
                                      bool left_available, bool left_skip,
                                      uint8_t& symbol) {
    return read_cdf(cdfs_.skip_for_neighbors(above_available, above_skip,
                                             left_available, left_skip), symbol);
}

bool Av1TileEntropyDecoder::read_intra_frame_y_mode(bool above_available,
                                                    unsigned above_mode,
                                                    bool left_available,
                                                    unsigned left_mode,
                                                    uint8_t& mode) {
    return read_cdf(cdfs_.intra_frame_y_mode_for_neighbors(
                        above_available, above_mode, left_available, left_mode), mode);
}

bool Av1TileEntropyDecoder::read_y_mode(unsigned block_size, uint8_t& mode) {
    return read_cdf(cdfs_.y_mode_for_block_size(block_size), mode);
}

bool Av1TileEntropyDecoder::read_uv_mode(bool lossless, bool plane_residual_is_4x4,
                                         unsigned max_luma_block_dimension,
                                         unsigned luma_mode, uint8_t& mode) {
    return read_cdf(cdfs_.uv_mode_for_block(lossless, plane_residual_is_4x4,
                                            max_luma_block_dimension, luma_mode), mode);
}

bool Av1TileEntropyDecoder::read_angle_delta(unsigned intra_mode, uint8_t& delta) {
    return read_cdf(cdfs_.angle_delta_for_mode(intra_mode), delta);
}

bool Av1TileEntropyDecoder::read_intrabc(uint8_t& use_intrabc) {
    return read_cdf(cdfs_.intrabc(), use_intrabc);
}

bool Av1TileEntropyDecoder::read_tx_size(unsigned max_transform_size,
                                         unsigned context, uint8_t& tx_size) {
    return read_cdf(cdfs_.tx_size(max_transform_size, context), tx_size);
}

bool Av1TileEntropyDecoder::read_filter_intra_mode(uint8_t& mode) {
    return read_cdf(cdfs_.filter_intra_mode(), mode);
}

bool Av1TileEntropyDecoder::read_filter_intra(unsigned block_size,
                                              uint8_t& use_filter_intra) {
    return read_cdf(cdfs_.filter_intra(block_size), use_filter_intra);
}

bool Av1TileEntropyDecoder::read_txb_skip(unsigned q_context, unsigned tx_size,
                                          unsigned context, uint8_t& all_zero) {
    return read_cdf(cdfs_.txb_skip(q_context, tx_size, context), all_zero);
}

Av1TileEntropyDecoder::PrefixStatus Av1TileEntropyDecoder::decode_4x4_intra_block_prefix(
    const Av1Decoder::SequenceHeader& sequence,
    const Av1Decoder::FrameHeader& frame,
    Intra4x4BlockPrefix& prefix) {
    if (!valid_ || finished_ || has_consumed_symbols_ ||
        update_cdf_ != !frame.disable_cdf_update) {
        return PrefixStatus::InvalidState;
    }

    // A reduced still-picture header implies an intra key frame. A 4x4 frame
    // edge forces the sole block to 4x4 without a coded partition symbol. The
    // remaining guards exclude earlier segment/CDEF/delta-Q, palette, and
    // intrabc syntax and ensure no chroma mode is signaled for this block.
    if (sequence.seq_profile != 0 || !sequence.still_picture ||
        !sequence.reduced_still_picture_header || !frame.parsed ||
        frame.frame_width != 4 || frame.frame_height != 4 ||
        frame.tile_cols != 1 || frame.tile_rows != 1 ||
        frame.tile_group_count != 1 || frame.tile_data_bytes == 0 ||
        frame.base_q_idx != 0 || !frame.coded_lossless || !frame.all_lossless ||
        frame.segmentation_enabled || frame.allow_screen_content_tools ||
        frame.allow_intrabc ||
        (!sequence.monochrome && !sequence.subsampling_x && !sequence.subsampling_y)) {
        return PrefixStatus::Unsupported;
    }

    Intra4x4BlockPrefix decoded;
    if (!read_skip(false, false, false, false, decoded.skip) ||
        !read_intra_frame_y_mode(false, 0, false, 0, decoded.y_mode)) {
        return PrefixStatus::InvalidState;
    }
    if (sequence.enable_filter_intra && decoded.y_mode == 0) {
        if (!read_filter_intra(0, decoded.use_filter_intra) ||
            (decoded.use_filter_intra != 0 &&
             !read_filter_intra_mode(decoded.filter_intra_mode))) {
            return PrefixStatus::InvalidState;
        }
    }
    if (decoded.skip == 0) {
        // q_context=0 follows base_q_idx=0; the single lossless transform is
        // 4x4 (tx-size index 0), and neither above nor left has coefficient
        // levels, so txb_skip context is 0.
        if (!read_txb_skip(0, 0, 0, decoded.txb_all_zero)) {
            return PrefixStatus::InvalidState;
        }
        decoded.txb_skip_present = true;
    }
    prefix = decoded;
    has_decoded_block_prefix_ = true;
    block_skip_ = decoded.skip;
    txb_skip_present_ = decoded.txb_skip_present;
    txb_all_zero_ = decoded.txb_all_zero;
    return PrefixStatus::Decoded;
}

Av1TileEntropyDecoder::CoefficientStatus
Av1TileEntropyDecoder::decode_4x4_luma_txb(std::array<int32_t, 16>& coefficients) {
    if (!valid_ || finished_ || !has_decoded_block_prefix_ || has_decoded_txb_) {
        return CoefficientStatus::InvalidState;
    }
    has_decoded_txb_ = true;

    coefficients.fill(0);
    if (block_skip_ != 0 || (txb_skip_present_ && txb_all_zero_ != 0)) {
        return CoefficientStatus::AllZero;
    }
    if (!txb_skip_present_) return CoefficientStatus::InvalidState;

    // A lossless 4x4 luma transform is TX_4X4 with the DCT_DCT (2D) scan:
    // scan index to raster position, as in the spec's Default_Scan_4x4.
    static constexpr std::array<uint8_t, 16> kScan4x4 = {
        0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15};

    // get_lower_levels_ctx_2d/get_br_ctx* neighbor grid: a coefficient's
    // context draws on decoded levels to its right and below only, so reverse
    // scan order keeps every lookup in already-decoded territory.
    std::array<uint8_t, 16> levels{};
    const auto level_at = [&levels](int row, int col) -> unsigned {
        if (row < 0 || row > 3 || col < 0 || col > 3) return 0;
        return levels[static_cast<std::size_t>(row * 4 + col)];
    };

    uint8_t eob_symbol = 0;
    if (!read_cdf(cdfs_.eob_pt_16_luma_2d(), eob_symbol)) {
        return CoefficientStatus::InvalidState;
    }
    // eobPt = symbol + 1 selects groups starting at 1, 2, 3, 5, 9; groups 3+
    // carry extra bits, the first as a symbol and the rest as literal bits.
    const unsigned eob_pt = static_cast<unsigned>(eob_symbol) + 1u;
    unsigned eob = eob_pt < 2u ? eob_pt : (1u << (eob_pt - 2u)) + 1u;
    if (eob_pt >= 3u) {
        const unsigned top_shift = eob_pt - 3u;
        uint8_t extra_symbol = 0;
        if (!read_cdf(cdfs_.eob_extra_4x4_luma(top_shift), extra_symbol)) {
            return CoefficientStatus::InvalidState;
        }
        if (extra_symbol != 0) eob += 1u << top_shift;
        for (unsigned i = 1; i < eob_pt - 2u; ++i) {
            uint8_t bit = 0;
            if (!read_bit(bit)) return CoefficientStatus::InvalidState;
            if (bit != 0) eob += 1u << (eob_pt - 3u - i);
        }
    }

    const unsigned eob_last = eob - 1u; // scan index of the last nonzero
    const auto read_br = [this](unsigned br_ctx, unsigned& level) -> bool {
        // Base-range continuation: four symbols of 0..3, 3 marks the next.
        for (unsigned consumed = 0; consumed < 12; consumed += 3) {
            uint8_t br_symbol = 0;
            if (!read_cdf(cdfs_.coeff_br_4x4_luma(br_ctx), br_symbol)) {
                return false;
            }
            level += br_symbol;
            if (br_symbol < 3) break;
        }
        return true;
    };

    // The EOB coefficient (scan index eob-1) is nonzero and uses its own
    // position-bin and base-range contexts.
    {
        const unsigned pos = kScan4x4[eob_last];
        unsigned base_ctx = 0;
        if (eob_last != 0) {
            base_ctx = eob_last <= 2u ? 1u : (eob_last <= 4u ? 2u : 3u);
        }
        uint8_t base_symbol = 0;
        if (!read_cdf(cdfs_.coeff_base_eob_4x4_luma(base_ctx), base_symbol)) {
            return CoefficientStatus::InvalidState;
        }
        unsigned level = static_cast<unsigned>(base_symbol) + 1u;
        if (level > 2u) {
            const unsigned row = pos >> 2u, col = pos & 3u;
            const unsigned br_ctx =
                pos == 0 ? 0u : ((row < 2u && col < 2u) ? 7u : 14u);
            if (!read_br(br_ctx, level)) return CoefficientStatus::InvalidState;
        }
        levels[pos] = static_cast<uint8_t>(level);
    }

    if (eob > 1u) {
        // Positions below the EOB may be zero; their base alphabet is 0..3.
        for (unsigned c = eob_last; c-- > 1;) {
            const unsigned pos = kScan4x4[c];
            const unsigned row = pos >> 2u, col = pos & 3u;
            // Five neighbors (right, below, below-right, two-right, two-below)
            // capped at 3 and binned, over the 4x4 nz-map offset.
            static constexpr std::array<uint8_t, 16> kNzMapOffset4x4 = {
                0, 1, 6, 6, 1, 6, 6, 21, 6, 6, 21, 21, 6, 21, 21, 21};
            const unsigned mag =
                std::min(level_at(static_cast<int>(row), static_cast<int>(col) + 1), 3u) +
                std::min(level_at(static_cast<int>(row) + 1, static_cast<int>(col)), 3u) +
                std::min(level_at(static_cast<int>(row) + 1, static_cast<int>(col) + 1), 3u) +
                std::min(level_at(static_cast<int>(row), static_cast<int>(col) + 2), 3u) +
                std::min(level_at(static_cast<int>(row) + 2, static_cast<int>(col)), 3u);
            const unsigned base_ctx =
                std::min((mag + 1u) >> 1u, 4u) + kNzMapOffset4x4[pos];
            uint8_t base_symbol = 0;
            if (!read_cdf(cdfs_.coeff_base_4x4_luma(base_ctx), base_symbol)) {
                return CoefficientStatus::InvalidState;
            }
            unsigned level = base_symbol;
            if (level > 2u) {
                const unsigned br_mag =
                    std::min(level_at(static_cast<int>(row), static_cast<int>(col) + 1), 15u) +
                    std::min(level_at(static_cast<int>(row) + 1, static_cast<int>(col)), 15u) +
                    std::min(level_at(static_cast<int>(row) + 1, static_cast<int>(col) + 1), 15u);
                const unsigned br_ctx =
                    ((row | col) < 2u ? 7u : 14u) +
                    std::min((br_mag + 1u) >> 1u, 6u);
                if (!read_br(br_ctx, level)) {
                    return CoefficientStatus::InvalidState;
                }
            }
            levels[pos] = static_cast<uint8_t>(level);
        }

        // The DC base context is 0 for the 2D class; its base-range context
        // draws on the same three neighbors without the quadrant offset.
        unsigned level = 0;
        {
            uint8_t base_symbol = 0;
            if (!read_cdf(cdfs_.coeff_base_4x4_luma(0), base_symbol)) {
                return CoefficientStatus::InvalidState;
            }
            level = base_symbol;
            if (level > 2u) {
                const unsigned br_mag =
                    std::min(level_at(0, 1), 15u) + std::min(level_at(1, 0), 15u) +
                    std::min(level_at(1, 1), 15u);
                if (!read_br(std::min((br_mag + 1u) >> 1u, 6u), level)) {
                    return CoefficientStatus::InvalidState;
                }
            }
            levels[0] = static_cast<uint8_t>(level);
        }
    }

    // Signs run forward over the decoded range; DC uses its context-selected
    // alphabet and the exp-Golomb suffix for level 15+ follows each sign.
    for (unsigned c = 0; c < eob; ++c) {
        const unsigned pos = kScan4x4[c];
        unsigned level = levels[pos];
        if (level == 0) continue;
        uint8_t sign = 0;
        if (c == 0) {
            if (!read_cdf(cdfs_.dc_sign_luma(0), sign)) {
                return CoefficientStatus::InvalidState;
            }
        } else if (!read_bit(sign)) {
            return CoefficientStatus::InvalidState;
        }
        if (level >= 15u) {
            uint32_t golomb = 0;
            if (!read_coefficient_golomb(golomb)) {
                return CoefficientStatus::InvalidState;
            }
            level += golomb;
        }
        const int32_t signed_level = static_cast<int32_t>(level);
        coefficients[pos] = sign != 0 ? -signed_level : signed_level;
    }
    return CoefficientStatus::Decoded;
}

bool Av1TileEntropyDecoder::finish() {
    if (!valid_) return false;
    if (finished_) return true;
    if (!entropy_.finish()) return fail();
    finished_ = true;
    return true;
}

} // namespace litebird
