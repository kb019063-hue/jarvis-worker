#include "litebird/render/Av1TileEntropyDecoder.hpp"

namespace litebird {

bool Av1TileEntropyDecoder::reset(std::span<const uint8_t> tile_data,
                                  bool disable_cdf_update) {
    cdfs_ = Av1CdfContext::from_defaults();
    update_cdf_ = !disable_cdf_update;
    finished_ = false;
    has_consumed_symbols_ = false;
    has_decoded_block_prefix_ = false;
    has_decoded_dc_coefficient_ = false;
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
Av1TileEntropyDecoder::decode_4x4_luma_dc_coefficient(int32_t& coefficient) {
    if (!valid_ || finished_ || !has_decoded_block_prefix_ ||
        has_decoded_dc_coefficient_) {
        return CoefficientStatus::InvalidState;
    }
    has_decoded_dc_coefficient_ = true;

    if (block_skip_ != 0 || (txb_skip_present_ && txb_all_zero_ != 0)) {
        coefficient = 0;
        return CoefficientStatus::AllZero;
    }
    if (!txb_skip_present_) return CoefficientStatus::InvalidState;

    uint8_t eob_symbol = 0;
    if (!read_cdf(cdfs_.eob_pt_16_luma_2d(), eob_symbol)) {
        return CoefficientStatus::InvalidState;
    }
    if (eob_symbol != 0) {
        // This slice only decodes EOB=1 (the DC coefficient at scan index 0).
        // The EOB symbol has already advanced the range decoder; do not permit
        // callers to mistake the remaining AC syntax for a tile exit.
        valid_ = false;
        return CoefficientStatus::Unsupported;
    }

    uint8_t base_symbol = 0;
    if (!read_cdf(cdfs_.coeff_base_eob_4x4_luma(0), base_symbol)) {
        return CoefficientStatus::InvalidState;
    }
    uint32_t level = static_cast<uint32_t>(base_symbol) + 1u;

    // For EOB at the DC position, get_br_ctx_eob() is context 0. The base
    // alphabet represents levels 1..3; larger magnitudes continue in groups
    // of BR_CDF_SIZE - 1 (three) with symbol 3 as the continuation marker.
    if (level > 2u) {
        constexpr unsigned kBrSymbols = 4;
        constexpr unsigned kCoeffBaseRange = 4u * (kBrSymbols - 1u);
        for (unsigned consumed = 0; consumed < kCoeffBaseRange;
             consumed += kBrSymbols - 1u) {
            uint8_t br_symbol = 0;
            if (!read_cdf(cdfs_.coeff_br_4x4_luma_dc(), br_symbol)) {
                return CoefficientStatus::InvalidState;
            }
            level += br_symbol;
            if (br_symbol < kBrSymbols - 1u) break;
        }
    }

    // AV1 switches to an unsigned exponential-Golomb suffix at this bound.
    constexpr uint32_t kMaxBaseBrRange = 4u * (4u - 1u) + 2u + 1u;
    if (level >= kMaxBaseBrRange) {
        uint32_t golomb = 0;
        if (!read_coefficient_golomb(golomb)) return CoefficientStatus::InvalidState;
        level += golomb;
    }

    uint8_t sign = 0;
    if (!read_cdf(cdfs_.dc_sign_luma(0), sign)) return CoefficientStatus::InvalidState;
    const int32_t signed_level = static_cast<int32_t>(level);
    coefficient = sign != 0 ? -signed_level : signed_level;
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
