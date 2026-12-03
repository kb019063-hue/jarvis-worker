#pragma once

#include "litebird/render/Av1CdfTables.hpp"
#include "litebird/render/Av1Decoder.hpp"
#include "litebird/render/Av1EntropyDecoder.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace litebird {

/// Tile-bounded bridge between AV1's arithmetic symbol reader and tile-local
/// default CDF state. It exposes context-selected symbols, one tightly
/// restricted 4x4 intra-block prefix, and the 4x4 luma transform-block
/// coefficient path; neighbor state for later blocks, prediction, inverse
/// transforms, and reconstruction remain with the caller.
class Av1TileEntropyDecoder {
public:
    enum class PrefixStatus : uint8_t {
        Decoded,       ///< The supported block prefix was consumed.
        Unsupported,   ///< The frame is outside this deliberately narrow syntax path.
        InvalidState,  ///< The tile reader is invalid or has already consumed symbols.
    };

    enum class CoefficientStatus : uint8_t {
        Decoded,       ///< The transform block's signed, quantized levels were decoded.
        AllZero,       ///< The block or transform unit carries no coefficients.
        InvalidState,  ///< No decoded prefix, failed entropy input, or repeated use.
    };

    struct Intra4x4BlockPrefix {
        uint8_t skip = 0;
        uint8_t y_mode = 0; ///< AV1 INTRA_MODES value (DC_PRED is 0).
        uint8_t use_filter_intra = 0;
        uint8_t filter_intra_mode = 0;
        bool txb_skip_present = false;
        uint8_t txb_all_zero = 0;
    };

    /// Start a tile over its exact tile_data span with fresh default CDFs.
    /// `disable_cdf_update` is the frame-header flag; it suppresses adaptation
    /// while leaving symbol decoding enabled.
    bool reset(std::span<const uint8_t> tile_data, bool disable_cdf_update = false);
    /// Bounds-check an inspected tile span and use its frame-header update flag.
    bool reset_from_tile(const AvifContainer::Item& item,
                         const Av1Decoder::FrameHeader& frame,
                         const Av1Decoder::Tile& tile);

    bool read_bit(uint8_t& bit);
    bool read_literal(unsigned bit_count, uint32_t& value);
    /// Width is in pixels; neighbor log2 values are measured in 4x4 units.
    bool read_partition(unsigned block_width,
                        bool above_available, unsigned above_width_log2,
                        bool left_available, unsigned left_height_log2,
                        uint8_t& symbol);
    bool read_skip(bool above_available, bool above_skip,
                   bool left_available, bool left_skip, uint8_t& symbol);
    /// Neighbor modes are AV1 INTRA_MODES values; unavailable neighbors are DC_PRED.
    bool read_intra_frame_y_mode(bool above_available, unsigned above_mode,
                                 bool left_available, unsigned left_mode,
                                 uint8_t& mode);
    /// `block_size` is the zero-based AV1 BLOCK_SIZES index (0..21).
    bool read_y_mode(unsigned block_size, uint8_t& mode);
    bool read_uv_mode(bool lossless, bool plane_residual_is_4x4,
                      unsigned max_luma_block_dimension, unsigned luma_mode,
                      uint8_t& mode);
    bool read_angle_delta(unsigned intra_mode, uint8_t& delta);
    bool read_intrabc(uint8_t& use_intrabc);
    /// `max_transform_size` is one of 8, 16, 32, or 64 pixels.
    bool read_tx_size(unsigned max_transform_size, unsigned context,
                      uint8_t& tx_size);
    bool read_filter_intra_mode(uint8_t& mode);
    /// `block_size` is the zero-based AV1 BLOCK_SIZES index (0..21).
    bool read_filter_intra(unsigned block_size, uint8_t& use_filter_intra);
    bool read_txb_skip(unsigned q_context, unsigned tx_size, unsigned context,
                       uint8_t& all_zero);

    /// Parse a restricted first-block syntax prefix only for a 4x4 lossless
    /// reduced still-picture key frame with one tile, no segmentation,
    /// screen-content tools, or intrabc, and no chroma mode at the top-left
    /// 4x4 block. The frame edge forces one 4x4 block, so no
    /// partition symbol precedes the skip flag and keyframe luma intra mode;
    /// the optional filter-intra fields and first luma txb_skip are also read.
    /// Use the frame's CDF-update flag when resetting and call before direct
    /// symbol reads; reset_from_tile() supplies that flag automatically.
    PrefixStatus decode_4x4_intra_block_prefix(
        const Av1Decoder::SequenceHeader& sequence,
        const Av1Decoder::FrameHeader& frame,
        Intra4x4BlockPrefix& prefix);

    /// Decode the transform-coefficient syntax of one 4x4 luma transform block
    /// after a successful prefix: the EOB point and its extra bits, then every
    /// coefficient's base level, base-range (BR) continuations, sign, and any
    /// exp-Golomb suffix. Coefficients come back in raster order with the DC
    /// level at [0]; scan positions at or beyond the EOB stay zero. The
    /// all-zero cases fill zeros and consume nothing. Dequantization, inverse
    /// transforms, and intra prediction are not performed here.
    CoefficientStatus decode_4x4_luma_txb(std::array<int32_t, 16>& coefficients);

    /// Validate AV1's symbol-decoder exit marker and tile padding.
    bool finish();
    bool valid() const { return valid_ && entropy_.valid(); }

private:
    bool read_cdf(std::span<uint16_t> cdf, uint8_t& symbol);
    bool read_coefficient_golomb(uint32_t& value);
    bool fail();

    Av1EntropyDecoder entropy_;
    Av1CdfContext cdfs_ = Av1CdfContext::from_defaults();
    bool update_cdf_ = true;
    bool valid_ = false;
    bool finished_ = false;
    bool has_consumed_symbols_ = false;
    bool has_decoded_block_prefix_ = false;
    bool has_decoded_txb_ = false;
    uint8_t block_skip_ = 0;
    bool txb_skip_present_ = false;
    uint8_t txb_all_zero_ = 0;
};

} // namespace litebird
