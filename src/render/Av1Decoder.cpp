// AV1 still-picture decoder, starting at the low-overhead OBU stream.
//
// This syntax layer is deliberately narrow. It validates the OBU envelopes,
// reads reduced Profile 0 still-picture sequence and frame headers, checks the
// frame against AVIF's ispe/pixi/av1C properties, and bounds each tile payload.
// It does not entropy-decode tiles or produce pixels; `Ok` is not a pixel decode.

#include "litebird/render/Av1Decoder.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>

namespace litebird {
namespace {

constexpr size_t kMaxItemBytes = 64u * 1024u * 1024u;
constexpr uint64_t kMaxDecodedPixels = 64ull * 1024ull * 1024ull;
constexpr size_t kMaxObus = 4096;

constexpr uint8_t kObuSequenceHeader = 1;
constexpr uint8_t kObuTemporalDelimiter = 2;
constexpr uint8_t kObuFrameHeader = 3;
constexpr uint8_t kObuTileGroup = 4;
constexpr uint8_t kObuMetadata = 5;
constexpr uint8_t kObuFrame = 6;
constexpr uint8_t kObuRedundantFrameHeader = 7;
constexpr uint8_t kObuTileList = 8;
constexpr uint8_t kObuPadding = 15;

class BitReader {
public:
    BitReader(const uint8_t* data, size_t size) : data_(data), size_(size) {}

    bool read(unsigned count, uint32_t& value) {
        if (count > 32 || count > remaining()) return false;
        value = 0;
        for (unsigned i = 0; i < count; ++i) {
            const size_t byte = bit_position_ >> 3;
            const unsigned shift = 7u - static_cast<unsigned>(bit_position_ & 7u);
            value = (value << 1) | ((data_[byte] >> shift) & 1u);
            ++bit_position_;
        }
        return true;
    }

    bool read_signed(unsigned count, int32_t& value) {
        if (count < 2 || count > 32) return false;
        uint32_t encoded = 0;
        if (!read(count, encoded)) return false;
        const uint64_t sign_mask = uint64_t{1} << (count - 1);
        const int64_t signed_value = (encoded & sign_mask) != 0
            ? static_cast<int64_t>(encoded) - static_cast<int64_t>(uint64_t{1} << count)
            : static_cast<int64_t>(encoded);
        value = static_cast<int32_t>(signed_value);
        return true;
    }

    bool read_ns(uint32_t n, uint32_t& value) {
        if (n == 0) return false;
        unsigned w = 0;
        for (uint32_t remaining_n = n; remaining_n != 0; remaining_n >>= 1) ++w;
        const unsigned prefix_bits = w - 1u;
        const uint32_t m = (uint32_t{1} << w) - n;
        uint32_t prefix = 0;
        if (!read(prefix_bits, prefix)) return false;
        if (prefix < m) {
            value = prefix;
            return true;
        }
        uint32_t suffix = 0;
        if (!read(1, suffix)) return false;
        value = (prefix << 1) - m + suffix;
        return value < n;
    }

    bool align_zero() {
        while ((bit_position_ & 7u) != 0) {
            uint32_t value = 0;
            if (!read(1, value) || value != 0) return false;
        }
        return true;
    }

    bool trailing_bits() {
        uint32_t marker = 0;
        if (!read(1, marker) || marker != 1) return false;
        while (remaining() != 0) {
            uint32_t value = 0;
            if (!read(1, value) || value != 0) return false;
        }
        return true;
    }

    size_t position() const { return bit_position_; }
    size_t remaining() const { return size_ * 8u - bit_position_; }

private:
    const uint8_t* data_;
    size_t size_;
    size_t bit_position_ = 0;
};

bool read_field(BitReader& bits, unsigned count, uint32_t& value,
                const char* name, std::string& error) {
    if (bits.read(count, value)) return true;
    error = std::string("truncated AV1 sequence header while reading ") + name;
    return false;
}

Av1Decoder::Status parse_sequence_header(const uint8_t* data, size_t size,
                                         Av1Decoder::SequenceHeader& out,
                                         std::string& error) {
    if (!data || size == 0 || size > kMaxItemBytes) {
        error = "empty or oversized AV1 sequence header";
        return size > kMaxItemBytes ? Av1Decoder::Status::TooLarge
                                     : Av1Decoder::Status::Malformed;
    }

    BitReader bits(data, size);
    uint32_t value = 0;
    if (!read_field(bits, 3, value, "seq_profile", error)) return Av1Decoder::Status::Malformed;
    out.seq_profile = static_cast<uint8_t>(value);
    if (!read_field(bits, 1, value, "still_picture", error)) return Av1Decoder::Status::Malformed;
    out.still_picture = value != 0;
    if (!read_field(bits, 1, value, "reduced_still_picture_header", error)) {
        return Av1Decoder::Status::Malformed;
    }
    out.reduced_still_picture_header = value != 0;

    // The first implementation targets the most common AVIF profile and the
    // reduced still-picture syntax. Other profiles and inter-frame sequence
    // headers are valid AV1, but are outside this decoder's current subset.
    if (out.seq_profile != 0) {
        error = "AV1 seq_profile " + std::to_string(out.seq_profile) + " is not supported yet";
        return Av1Decoder::Status::Unsupported;
    }
    if (!out.still_picture || !out.reduced_still_picture_header) {
        error = "AV1 sequence is not a reduced still-picture header";
        return Av1Decoder::Status::Unsupported;
    }

    if (!read_field(bits, 5, value, "seq_level_idx_0", error)) return Av1Decoder::Status::Malformed;
    out.seq_level_idx_0 = static_cast<uint8_t>(value);
    if (out.seq_level_idx_0 > 23) {
        error = "reserved AV1 seq_level_idx_0 value";
        return Av1Decoder::Status::Malformed;
    }
    if (out.seq_level_idx_0 > 7) {
        // The level-tier bit is present for levels 4.0 and above. Tier 1 is
        // not part of the initial decoder subset, and av1C stores this field
        // separately from seq_level_idx_0.
        if (!read_field(bits, 1, value, "seq_tier_0", error)) return Av1Decoder::Status::Malformed;
        if (value != 0) {
            error = "AV1 high tier is not supported yet";
            return Av1Decoder::Status::Unsupported;
        }
    }

    uint32_t width_bits_minus_1 = 0;
    uint32_t height_bits_minus_1 = 0;
    if (!read_field(bits, 4, width_bits_minus_1, "frame_width_bits_minus_1", error) ||
        !read_field(bits, 4, height_bits_minus_1, "frame_height_bits_minus_1", error)) {
        return Av1Decoder::Status::Malformed;
    }
    if (!read_field(bits, static_cast<unsigned>(width_bits_minus_1 + 1), value,
                    "max_frame_width_minus_1", error)) return Av1Decoder::Status::Malformed;
    out.max_frame_width = value + 1;
    if (!read_field(bits, static_cast<unsigned>(height_bits_minus_1 + 1), value,
                    "max_frame_height_minus_1", error)) return Av1Decoder::Status::Malformed;
    out.max_frame_height = value + 1;

    if (!read_field(bits, 1, value, "use_128x128_superblock", error)) return Av1Decoder::Status::Malformed;
    out.use_128x128_superblock = value != 0;
    if (!read_field(bits, 1, value, "enable_filter_intra", error)) return Av1Decoder::Status::Malformed;
    out.enable_filter_intra = value != 0;
    if (!read_field(bits, 1, value, "enable_intra_edge_filter", error)) return Av1Decoder::Status::Malformed;
    out.enable_intra_edge_filter = value != 0;
    if (!read_field(bits, 1, value, "enable_superres", error)) return Av1Decoder::Status::Malformed;
    out.enable_superres = value != 0;
    if (!read_field(bits, 1, value, "enable_cdef", error)) return Av1Decoder::Status::Malformed;
    out.enable_cdef = value != 0;
    if (!read_field(bits, 1, value, "enable_restoration", error)) return Av1Decoder::Status::Malformed;
    out.enable_restoration = value != 0;

    if (!read_field(bits, 1, value, "high_bitdepth", error)) return Av1Decoder::Status::Malformed;
    out.high_bitdepth = value != 0;
    out.bit_depth = out.high_bitdepth ? 10 : 8; // Profile 0 has no 12-bit syntax.
    if (!read_field(bits, 1, value, "monochrome", error)) return Av1Decoder::Status::Malformed;
    out.monochrome = value != 0;

    if (!read_field(bits, 1, value, "colour_description_present_flag", error)) {
        return Av1Decoder::Status::Malformed;
    }
    out.colour_description_present = value != 0;
    if (out.colour_description_present) {
        if (!read_field(bits, 8, value, "colour_primaries", error)) return Av1Decoder::Status::Malformed;
        out.colour_primaries = static_cast<uint8_t>(value);
        if (!read_field(bits, 8, value, "transfer_characteristics", error)) {
            return Av1Decoder::Status::Malformed;
        }
        out.transfer_characteristics = static_cast<uint8_t>(value);
        if (!read_field(bits, 8, value, "matrix_coefficients", error)) {
            return Av1Decoder::Status::Malformed;
        }
        out.matrix_coefficients = static_cast<uint8_t>(value);
    }

    if (!read_field(bits, 1, value, "color_range", error)) return Av1Decoder::Status::Malformed;
    out.full_range = value != 0;
    if (out.monochrome) {
        // AV1 specifies the chroma defaults for monochrome streams; no chroma
        // samples or chroma-position field follow.
        out.subsampling_x = true;
        out.subsampling_y = true;
        out.chroma_sample_position = 0;
        out.separate_uv_delta_q = false;
    } else {
        // Profile 0 is 4:2:0. `chroma_sample_position` is signalled only for
        // 4:2:0 and occupies two bits.
        out.subsampling_x = true;
        out.subsampling_y = true;
        if (!read_field(bits, 2, value, "chroma_sample_position", error)) {
            return Av1Decoder::Status::Malformed;
        }
        out.chroma_sample_position = static_cast<uint8_t>(value);
        if (out.chroma_sample_position == 3) {
            error = "reserved AV1 chroma_sample_position value";
            return Av1Decoder::Status::Malformed;
        }
        if (!read_field(bits, 1, value, "separate_uv_delta_q", error)) {
            return Av1Decoder::Status::Malformed;
        }
        out.separate_uv_delta_q = value != 0;
    }

    if (!read_field(bits, 1, value, "film_grain_params_present", error)) {
        return Av1Decoder::Status::Malformed;
    }
    out.film_grain_params_present = value != 0;

    // sequence_header_obu ends with trailing_bits(): one marker bit, then
    // zeroes through the end of this OBU's final byte.
    if (!read_field(bits, 1, value, "trailing_one_bit", error) || value != 1) {
        if (error.empty()) error = "AV1 sequence header has no trailing one bit";
        return Av1Decoder::Status::Malformed;
    }
    while ((bits.position() & 7u) != 0) {
        if (!read_field(bits, 1, value, "trailing_zero_bit", error)) return Av1Decoder::Status::Malformed;
        if (value != 0) {
            error = "non-zero AV1 sequence-header alignment bit";
            return Av1Decoder::Status::Malformed;
        }
    }
    if (bits.remaining() != 0) {
        error = "extra bytes after AV1 sequence-header trailing bits";
        return Av1Decoder::Status::Malformed;
    }
    return Av1Decoder::Status::Ok;
}

bool read_frame_field(BitReader& bits, unsigned count, uint32_t& value,
                      const char* name, std::string& error) {
    if (bits.read(count, value)) return true;
    error = std::string("truncated AV1 reduced still-picture frame header while reading ") + name;
    return false;
}

bool read_frame_signed(BitReader& bits, unsigned count, int32_t& value,
                       const char* name, std::string& error) {
    if (bits.read_signed(count, value)) return true;
    error = std::string("truncated AV1 reduced still-picture frame header while reading ") + name;
    return false;
}

bool read_delta_q(BitReader& bits, int32_t& delta, const char* name, std::string& error) {
    uint32_t coded = 0;
    if (!read_frame_field(bits, 1, coded, name, error)) return false;
    delta = 0;
    if (coded != 0 && !read_frame_signed(bits, 7, delta, name, error)) return false;
    return true;
}

uint32_t tile_log2(uint64_t block_size, uint64_t target) {
    uint32_t k = 0;
    uint64_t covered = block_size;
    while (covered < target && k < 63) {
        covered <<= 1;
        ++k;
    }
    return k;
}

struct ParsedFrame {
    Av1Decoder::FrameHeader header;
    uint32_t tile_count = 0;
    uint8_t tile_cols_log2 = 0;
    uint8_t tile_rows_log2 = 0;
};

bool parse_tile_info(BitReader& bits, bool use_128x128_superblock,
                     uint32_t frame_width, uint32_t frame_height,
                     ParsedFrame& frame, std::string& error) {
    constexpr uint32_t kMaxTileWidth = 4096;
    constexpr uint64_t kMaxTileArea = 4096ull * 2304ull;
    constexpr uint32_t kMaxTileRows = 64;
    constexpr uint32_t kMaxTileCols = 64;

    const uint32_t sb_shift = use_128x128_superblock ? 5u : 4u;
    const uint32_t sb_size = sb_shift + 2u;
    const uint64_t mi_cols = 2ull * ((static_cast<uint64_t>(frame_width) + 7u) >> 3u);
    const uint64_t mi_rows = 2ull * ((static_cast<uint64_t>(frame_height) + 7u) >> 3u);
    const uint64_t sb_cols = (mi_cols + (uint64_t{1} << sb_shift) - 1u) >> sb_shift;
    const uint64_t sb_rows = (mi_rows + (uint64_t{1} << sb_shift) - 1u) >> sb_shift;
    const uint64_t max_tile_width_sb = kMaxTileWidth >> sb_size;
    const uint64_t max_tile_area_sb = kMaxTileArea >> (2u * sb_size);
    if (sb_cols == 0 || sb_rows == 0 || max_tile_width_sb == 0 || max_tile_area_sb == 0) {
        error = "invalid AV1 tile-grid dimensions";
        return false;
    }

    const uint32_t min_log2_tile_cols = tile_log2(max_tile_width_sb, sb_cols);
    const uint32_t max_log2_tile_cols = tile_log2(1, std::min<uint64_t>(sb_cols, kMaxTileCols));
    const uint32_t max_log2_tile_rows = tile_log2(1, std::min<uint64_t>(sb_rows, kMaxTileRows));
    const uint64_t sb_count = sb_cols * sb_rows;
    const uint32_t min_log2_tiles = std::max(
        min_log2_tile_cols, tile_log2(max_tile_area_sb, sb_count));
    if (min_log2_tile_cols > max_log2_tile_cols ||
        min_log2_tiles > max_log2_tile_cols + max_log2_tile_rows ||
        min_log2_tiles > 12) {
        error = "AV1 frame dimensions cannot be represented by the tile-grid limits";
        return false;
    }

    uint32_t tile_cols = 0;
    uint32_t tile_rows = 0;
    uint32_t tile_cols_log2 = 0;
    uint32_t tile_rows_log2 = 0;
    uint32_t widest_tile_sb = 0;
    uint32_t value = 0;
    if (!read_frame_field(bits, 1, value, "uniform_tile_spacing_flag", error)) return false;

    if (value != 0) {
        tile_cols_log2 = min_log2_tile_cols;
        while (tile_cols_log2 < max_log2_tile_cols) {
            uint32_t increment = 0;
            if (!read_frame_field(bits, 1, increment, "increment_tile_cols_log2", error)) return false;
            if (increment == 0) break;
            ++tile_cols_log2;
        }
        const uint64_t tile_width_sb =
            (sb_cols + (uint64_t{1} << tile_cols_log2) - 1u) >> tile_cols_log2;
        tile_cols = static_cast<uint32_t>((sb_cols + tile_width_sb - 1u) / tile_width_sb);

        const uint32_t min_log2_tile_rows =
            min_log2_tiles > tile_cols_log2 ? min_log2_tiles - tile_cols_log2 : 0;
        if (min_log2_tile_rows > max_log2_tile_rows) {
            error = "AV1 uniform tile grid exceeds the tile-row limit";
            return false;
        }
        tile_rows_log2 = min_log2_tile_rows;
        while (tile_rows_log2 < max_log2_tile_rows) {
            uint32_t increment = 0;
            if (!read_frame_field(bits, 1, increment, "increment_tile_rows_log2", error)) return false;
            if (increment == 0) break;
            ++tile_rows_log2;
        }
        const uint64_t tile_height_sb =
            (sb_rows + (uint64_t{1} << tile_rows_log2) - 1u) >> tile_rows_log2;
        tile_rows = static_cast<uint32_t>((sb_rows + tile_height_sb - 1u) / tile_height_sb);
    } else {
        uint64_t start_sb = 0;
        while (start_sb < sb_cols) {
            if (tile_cols >= kMaxTileCols) {
                error = "AV1 tile column count exceeds the specification limit";
                return false;
            }
            const uint32_t max_width = static_cast<uint32_t>(
                std::min<uint64_t>(sb_cols - start_sb, max_tile_width_sb));
            uint32_t width_minus_1 = 0;
            if (!bits.read_ns(max_width, width_minus_1)) {
                error = "truncated AV1 reduced frame header while reading width_in_sbs_minus_1";
                return false;
            }
            const uint32_t width_sb = width_minus_1 + 1u;
            widest_tile_sb = std::max(widest_tile_sb, width_sb);
            start_sb += width_sb;
            ++tile_cols;
        }
        tile_cols_log2 = tile_log2(1, tile_cols);

        uint64_t area_for_height = sb_count;
        if (min_log2_tiles > 0) {
            const uint32_t shift = min_log2_tiles + 1u;
            area_for_height = shift >= 64 ? 0 : (sb_count >> shift);
        }
        const uint64_t max_tile_height_sb =
            std::max<uint64_t>(area_for_height / widest_tile_sb, 1);
        start_sb = 0;
        while (start_sb < sb_rows) {
            if (tile_rows >= kMaxTileRows) {
                error = "AV1 tile row count exceeds the specification limit";
                return false;
            }
            const uint32_t max_height = static_cast<uint32_t>(
                std::min<uint64_t>(sb_rows - start_sb, max_tile_height_sb));
            uint32_t height_minus_1 = 0;
            if (!bits.read_ns(max_height, height_minus_1)) {
                error = "truncated AV1 reduced frame header while reading height_in_sbs_minus_1";
                return false;
            }
            start_sb += static_cast<uint64_t>(height_minus_1) + 1u;
            ++tile_rows;
        }
        tile_rows_log2 = tile_log2(1, tile_rows);
    }

    if (tile_cols == 0 || tile_rows == 0 || tile_cols > kMaxTileCols ||
        tile_rows > kMaxTileRows || tile_cols_log2 > 6 || tile_rows_log2 > 6) {
        error = "AV1 tile grid exceeds the specification limits";
        return false;
    }
    const uint64_t tile_count = static_cast<uint64_t>(tile_cols) * tile_rows;
    if (tile_count == 0 || tile_count > kMaxTileCols * kMaxTileRows) {
        error = "AV1 tile count exceeds the specification limit";
        return false;
    }

    frame.header.tile_cols = static_cast<uint16_t>(tile_cols);
    frame.header.tile_rows = static_cast<uint16_t>(tile_rows);
    frame.header.tile_size_bytes = 1;
    if (tile_cols_log2 > 0 || tile_rows_log2 > 0) {
        uint32_t context_update_tile_id = 0;
        if (!read_frame_field(bits, tile_cols_log2 + tile_rows_log2,
                              context_update_tile_id, "context_update_tile_id", error)) return false;
        if (context_update_tile_id >= tile_count) {
            error = "AV1 context_update_tile_id is outside the frame tile grid";
            return false;
        }
        uint32_t tile_size_bytes_minus_1 = 0;
        if (!read_frame_field(bits, 2, tile_size_bytes_minus_1,
                              "tile_size_bytes_minus_1", error)) return false;
        frame.header.tile_size_bytes = static_cast<uint8_t>(tile_size_bytes_minus_1 + 1u);
    }

    frame.tile_count = static_cast<uint32_t>(tile_count);
    frame.tile_cols_log2 = static_cast<uint8_t>(tile_cols_log2);
    frame.tile_rows_log2 = static_cast<uint8_t>(tile_rows_log2);
    return true;
}

bool read_loop_filter_params(BitReader& bits, bool coded_lossless, bool allow_intrabc,
                             unsigned num_planes, std::string& error) {
    if (coded_lossless || allow_intrabc) return true;
    uint32_t level0 = 0;
    uint32_t level1 = 0;
    uint32_t value = 0;
    if (!read_frame_field(bits, 6, level0, "loop_filter_level[0]", error) ||
        !read_frame_field(bits, 6, level1, "loop_filter_level[1]", error)) return false;
    if (num_planes > 1 && (level0 != 0 || level1 != 0)) {
        if (!read_frame_field(bits, 6, value, "loop_filter_level[2]", error) ||
            !read_frame_field(bits, 6, value, "loop_filter_level[3]", error)) return false;
    }
    if (!read_frame_field(bits, 3, value, "loop_filter_sharpness", error) ||
        !read_frame_field(bits, 1, value, "loop_filter_delta_enabled", error)) return false;
    if (value == 0) return true;
    if (!read_frame_field(bits, 1, value, "loop_filter_delta_update", error)) return false;
    if (value == 0) return true;
    for (unsigned i = 0; i < 8; ++i) {
        if (!read_frame_field(bits, 1, value, "update_ref_delta", error)) return false;
        if (value != 0) {
            int32_t delta = 0;
            if (!read_frame_signed(bits, 7, delta, "loop_filter_ref_delta", error)) return false;
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (!read_frame_field(bits, 1, value, "update_mode_delta", error)) return false;
        if (value != 0) {
            int32_t delta = 0;
            if (!read_frame_signed(bits, 7, delta, "loop_filter_mode_delta", error)) return false;
        }
    }
    return true;
}

bool read_cdef_params(BitReader& bits, bool coded_lossless, bool allow_intrabc,
                      bool enable_cdef, unsigned num_planes, std::string& error) {
    if (coded_lossless || allow_intrabc || !enable_cdef) return true;
    uint32_t damping_minus_3 = 0;
    uint32_t cdef_bits = 0;
    if (!read_frame_field(bits, 2, damping_minus_3, "cdef_damping_minus_3", error) ||
        !read_frame_field(bits, 2, cdef_bits, "cdef_bits", error)) return false;
    const uint32_t strength_count = 1u << cdef_bits;
    for (uint32_t i = 0; i < strength_count; ++i) {
        uint32_t value = 0;
        if (!read_frame_field(bits, 4, value, "cdef_y_pri_strength", error) ||
            !read_frame_field(bits, 2, value, "cdef_y_sec_strength", error)) return false;
        if (num_planes > 1 &&
            (!read_frame_field(bits, 4, value, "cdef_uv_pri_strength", error) ||
             !read_frame_field(bits, 2, value, "cdef_uv_sec_strength", error))) return false;
    }
    return true;
}

bool read_restoration_params(BitReader& bits, bool all_lossless, bool allow_intrabc,
                             bool enable_restoration, bool use_128x128_superblock,
                             bool subsampling_x, bool subsampling_y,
                             unsigned num_planes, std::string& error) {
    if (all_lossless || allow_intrabc || !enable_restoration) return true;
    bool uses_restoration = false;
    bool uses_chroma_restoration = false;
    for (unsigned plane = 0; plane < num_planes; ++plane) {
        uint32_t lr_type = 0;
        if (!read_frame_field(bits, 2, lr_type, "lr_type", error)) return false;
        if (lr_type != 0) {
            uses_restoration = true;
            if (plane > 0) uses_chroma_restoration = true;
        }
    }
    if (!uses_restoration) return true;

    uint32_t unit_shift = 0;
    if (use_128x128_superblock) {
        if (!read_frame_field(bits, 1, unit_shift, "lr_unit_shift", error)) return false;
        ++unit_shift;
    } else {
        if (!read_frame_field(bits, 1, unit_shift, "lr_unit_shift", error)) return false;
        if (unit_shift != 0) {
            uint32_t extra_shift = 0;
            if (!read_frame_field(bits, 1, extra_shift, "lr_unit_extra_shift", error)) return false;
            unit_shift += extra_shift;
        }
    }
    (void)unit_shift;
    if (subsampling_x && subsampling_y && uses_chroma_restoration) {
        uint32_t lr_uv_shift = 0;
        if (!read_frame_field(bits, 1, lr_uv_shift, "lr_uv_shift", error)) return false;
    }
    return true;
}

bool read_film_grain_params(BitReader& bits, const Av1Decoder::SequenceHeader& sequence,
                            std::string& error) {
    if (!sequence.film_grain_params_present) return true;
    uint32_t apply_grain = 0;
    if (!read_frame_field(bits, 1, apply_grain, "apply_grain", error)) return false;
    if (apply_grain == 0) return true;

    uint32_t value = 0;
    if (!read_frame_field(bits, 16, value, "grain_seed", error)) return false;
    const uint32_t num_points_limit_y = 14;
    const uint32_t num_points_limit_uv = 10;
    uint32_t num_y_points = 0;
    if (!read_frame_field(bits, 4, num_y_points, "num_y_points", error)) return false;
    if (num_y_points > num_points_limit_y) {
        error = "AV1 film-grain num_y_points exceeds the specification limit";
        return false;
    }
    auto read_points = [&](uint32_t count, const char* value_name,
                           const char* scaling_name) -> bool {
        uint32_t previous = 0;
        for (uint32_t i = 0; i < count; ++i) {
            uint32_t point = 0;
            if (!read_frame_field(bits, 8, point, value_name, error)) return false;
            if (i != 0 && point <= previous) {
                error = "AV1 film-grain point values are not strictly increasing";
                return false;
            }
            previous = point;
            if (!read_frame_field(bits, 8, value, scaling_name, error)) return false;
        }
        return true;
    };
    if (!read_points(num_y_points, "point_y_value", "point_y_scaling")) return false;

    uint32_t chroma_scaling_from_luma = 0;
    if (!sequence.monochrome &&
        !read_frame_field(bits, 1, chroma_scaling_from_luma, "chroma_scaling_from_luma", error)) return false;
    uint32_t num_cb_points = 0;
    uint32_t num_cr_points = 0;
    if (!sequence.monochrome && chroma_scaling_from_luma == 0 &&
        !(sequence.subsampling_x && sequence.subsampling_y && num_y_points == 0)) {
        if (!read_frame_field(bits, 4, num_cb_points, "num_cb_points", error) ||
            !read_frame_field(bits, 4, num_cr_points, "num_cr_points", error)) return false;
        if (num_cb_points > num_points_limit_uv || num_cr_points > num_points_limit_uv) {
            error = "AV1 film-grain chroma point count exceeds the specification limit";
            return false;
        }
        if (!read_points(num_cb_points, "point_cb_value", "point_cb_scaling") ||
            !read_points(num_cr_points, "point_cr_value", "point_cr_scaling")) return false;
    }

    uint32_t grain_scaling_minus_8 = 0;
    uint32_t ar_coeff_lag = 0;
    if (!read_frame_field(bits, 2, grain_scaling_minus_8, "grain_scaling_minus_8", error) ||
        !read_frame_field(bits, 2, ar_coeff_lag, "ar_coeff_lag", error)) return false;
    const uint32_t num_pos_luma = 2u * ar_coeff_lag * (ar_coeff_lag + 1u);
    const uint32_t num_pos_chroma = num_pos_luma + (num_y_points != 0 ? 1u : 0u);
    if (num_y_points != 0) {
        for (uint32_t i = 0; i < num_pos_luma; ++i) {
            if (!read_frame_field(bits, 8, value, "ar_coeffs_y_plus_128", error)) return false;
        }
    }
    if (chroma_scaling_from_luma != 0 || num_cb_points != 0) {
        for (uint32_t i = 0; i < num_pos_chroma; ++i) {
            if (!read_frame_field(bits, 8, value, "ar_coeffs_cb_plus_128", error)) return false;
        }
    }
    if (chroma_scaling_from_luma != 0 || num_cr_points != 0) {
        for (uint32_t i = 0; i < num_pos_chroma; ++i) {
            if (!read_frame_field(bits, 8, value, "ar_coeffs_cr_plus_128", error)) return false;
        }
    }
    if (!read_frame_field(bits, 2, value, "ar_coeff_shift_minus_6", error) ||
        !read_frame_field(bits, 2, value, "grain_scale_shift", error)) return false;
    if (num_cb_points != 0 &&
        (!read_frame_field(bits, 8, value, "cb_mult", error) ||
         !read_frame_field(bits, 8, value, "cb_luma_mult", error) ||
         !read_frame_field(bits, 9, value, "cb_offset", error))) return false;
    if (num_cr_points != 0 &&
        (!read_frame_field(bits, 8, value, "cr_mult", error) ||
         !read_frame_field(bits, 8, value, "cr_luma_mult", error) ||
         !read_frame_field(bits, 9, value, "cr_offset", error))) return false;
    return read_frame_field(bits, 1, value, "overlap_flag", error) &&
           read_frame_field(bits, 1, value, "clip_to_restricted_range", error);
}

Av1Decoder::Status parse_reduced_frame_header(const uint8_t* data, size_t size,
                                               const Av1Decoder::SequenceHeader& sequence,
                                               bool combined_frame_obu,
                                               ParsedFrame& out, std::string& error) {
    if (!data || size == 0) {
        error = "empty AV1 reduced still-picture frame header";
        return Av1Decoder::Status::Malformed;
    }
    BitReader bits(data, size);
    uint32_t value = 0;
    uint32_t frame_width = sequence.max_frame_width;
    const uint32_t frame_height = sequence.max_frame_height;
    out.header = Av1Decoder::FrameHeader{};

    if (!read_frame_field(bits, 1, value, "disable_cdf_update", error)) return Av1Decoder::Status::Malformed;
    out.header.disable_cdf_update = value != 0;
    if (!read_frame_field(bits, 1, value, "allow_screen_content_tools", error)) return Av1Decoder::Status::Malformed;
    out.header.allow_screen_content_tools = value != 0;
    if (out.header.allow_screen_content_tools &&
        !read_frame_field(bits, 1, value, "force_integer_mv", error)) return Av1Decoder::Status::Malformed;

    out.header.upscaled_width = frame_width;
    out.header.frame_height = frame_height;
    if (sequence.enable_superres) {
        if (!read_frame_field(bits, 1, value, "use_superres", error)) return Av1Decoder::Status::Malformed;
        out.header.use_superres = value != 0;
    }
    if (out.header.use_superres) {
        uint32_t coded_denom = 0;
        if (!read_frame_field(bits, 3, coded_denom, "coded_denom", error)) return Av1Decoder::Status::Malformed;
        const uint32_t superres_denom = coded_denom + 9u;
        frame_width = static_cast<uint32_t>(
            (static_cast<uint64_t>(out.header.upscaled_width) * 8u + (superres_denom / 2u)) /
            superres_denom);
    }
    out.header.frame_width = frame_width;

    if (!read_frame_field(bits, 1, value, "render_and_frame_size_different", error)) {
        return Av1Decoder::Status::Malformed;
    }
    if (value != 0) {
        uint32_t render_width_minus_1 = 0;
        uint32_t render_height_minus_1 = 0;
        if (!read_frame_field(bits, 16, render_width_minus_1, "render_width_minus_1", error) ||
            !read_frame_field(bits, 16, render_height_minus_1, "render_height_minus_1", error)) {
            return Av1Decoder::Status::Malformed;
        }
        out.header.render_width = render_width_minus_1 + 1u;
        out.header.render_height = render_height_minus_1 + 1u;
    } else {
        out.header.render_width = out.header.upscaled_width;
        out.header.render_height = frame_height;
    }
    if (out.header.allow_screen_content_tools &&
        out.header.upscaled_width == frame_width) {
        if (!read_frame_field(bits, 1, value, "allow_intrabc", error)) return Av1Decoder::Status::Malformed;
        out.header.allow_intrabc = value != 0;
    }

    if (!parse_tile_info(bits, sequence.use_128x128_superblock, frame_width, frame_height,
                         out, error)) return Av1Decoder::Status::Malformed;

    uint32_t base_q_idx = 0;
    if (!read_frame_field(bits, 8, base_q_idx, "base_q_idx", error)) return Av1Decoder::Status::Malformed;
    out.header.base_q_idx = static_cast<uint8_t>(base_q_idx);
    int32_t delta_q_y_dc = 0;
    int32_t delta_q_u_dc = 0;
    int32_t delta_q_u_ac = 0;
    int32_t delta_q_v_dc = 0;
    int32_t delta_q_v_ac = 0;
    if (!read_delta_q(bits, delta_q_y_dc, "DeltaQYDc", error)) return Av1Decoder::Status::Malformed;
    const unsigned num_planes = sequence.monochrome ? 1u : 3u;
    if (num_planes > 1) {
        uint32_t diff_uv_delta = 0;
        if (sequence.separate_uv_delta_q &&
            !read_frame_field(bits, 1, diff_uv_delta, "diff_uv_delta", error)) {
            return Av1Decoder::Status::Malformed;
        }
        if (!read_delta_q(bits, delta_q_u_dc, "DeltaQUDc", error) ||
            !read_delta_q(bits, delta_q_u_ac, "DeltaQUAc", error)) return Av1Decoder::Status::Malformed;
        if (diff_uv_delta != 0) {
            if (!read_delta_q(bits, delta_q_v_dc, "DeltaQVDc", error) ||
                !read_delta_q(bits, delta_q_v_ac, "DeltaQVAc", error)) return Av1Decoder::Status::Malformed;
        } else {
            delta_q_v_dc = delta_q_u_dc;
            delta_q_v_ac = delta_q_u_ac;
        }
    }

    if (!read_frame_field(bits, 1, value, "using_qmatrix", error)) return Av1Decoder::Status::Malformed;
    if (value != 0) {
        if (!read_frame_field(bits, 4, value, "qm_y", error) ||
            !read_frame_field(bits, 4, value, "qm_u", error)) return Av1Decoder::Status::Malformed;
        if (sequence.separate_uv_delta_q &&
            !read_frame_field(bits, 4, value, "qm_v", error)) return Av1Decoder::Status::Malformed;
    }

    bool segmentation_enabled = false;
    std::array<int32_t, 8> alt_q{};
    if (!read_frame_field(bits, 1, value, "segmentation_enabled", error)) return Av1Decoder::Status::Malformed;
    segmentation_enabled = value != 0;
    out.header.segmentation_enabled = segmentation_enabled;
    if (segmentation_enabled) {
        // A reduced still-picture header has PRIMARY_REF_NONE. The sequence
        // syntax therefore implies a fresh map and updated segmentation data.
        constexpr std::array<unsigned, 8> kFeatureBits{{8, 6, 6, 6, 6, 3, 0, 0}};
        constexpr std::array<bool, 8> kFeatureSigned{{true, true, true, true, true, false, false, false}};
        for (unsigned segment = 0; segment < 8; ++segment) {
            for (unsigned feature = 0; feature < 8; ++feature) {
                uint32_t enabled = 0;
                if (!read_frame_field(bits, 1, enabled, "feature_enabled", error)) {
                    return Av1Decoder::Status::Malformed;
                }
                if (enabled == 0 || kFeatureBits[feature] == 0) continue;
                if (kFeatureSigned[feature]) {
                    int32_t feature_value = 0;
                    if (!read_frame_signed(bits, kFeatureBits[feature] + 1u,
                                           feature_value, "feature_value", error)) {
                        return Av1Decoder::Status::Malformed;
                    }
                    const int32_t limit = feature == 0 ? 255 : 63;
                    feature_value = std::clamp(feature_value, -limit, limit);
                    if (feature == 0) alt_q[segment] = feature_value;
                } else {
                    if (!read_frame_field(bits, kFeatureBits[feature], value,
                                          "feature_value", error)) return Av1Decoder::Status::Malformed;
                }
            }
        }
    }

    uint32_t delta_q_present = 0;
    if (base_q_idx > 0 &&
        !read_frame_field(bits, 1, delta_q_present, "delta_q_present", error)) {
        return Av1Decoder::Status::Malformed;
    }
    if (delta_q_present != 0 &&
        !read_frame_field(bits, 2, value, "delta_q_res", error)) return Av1Decoder::Status::Malformed;
    if (delta_q_present != 0 && !out.header.allow_intrabc) {
        uint32_t delta_lf_present = 0;
        if (!read_frame_field(bits, 1, delta_lf_present, "delta_lf_present", error)) {
            return Av1Decoder::Status::Malformed;
        }
        if (delta_lf_present != 0 &&
            (!read_frame_field(bits, 2, value, "delta_lf_res", error) ||
             !read_frame_field(bits, 1, value, "delta_lf_multi", error))) {
            return Av1Decoder::Status::Malformed;
        }
    }

    out.header.coded_lossless = true;
    for (unsigned segment = 0; segment < 8; ++segment) {
        const int32_t qindex = std::clamp(
            static_cast<int32_t>(base_q_idx) + (segmentation_enabled ? alt_q[segment] : 0), 0, 255);
        const bool lossless = qindex == 0 && delta_q_y_dc == 0 && delta_q_u_dc == 0 &&
                              delta_q_u_ac == 0 && delta_q_v_dc == 0 && delta_q_v_ac == 0;
        if (!lossless) out.header.coded_lossless = false;
    }
    out.header.all_lossless = out.header.coded_lossless && frame_width == out.header.upscaled_width;

    if (!read_loop_filter_params(bits, out.header.coded_lossless, out.header.allow_intrabc,
                                 num_planes, error) ||
        !read_cdef_params(bits, out.header.coded_lossless, out.header.allow_intrabc,
                          sequence.enable_cdef, num_planes, error) ||
        !read_restoration_params(bits, out.header.all_lossless, out.header.allow_intrabc,
                                 sequence.enable_restoration,
                                 sequence.use_128x128_superblock,
                                 sequence.subsampling_x, sequence.subsampling_y,
                                 num_planes, error)) return Av1Decoder::Status::Malformed;

    if (!out.header.coded_lossless &&
        !read_frame_field(bits, 1, value, "tx_mode_select", error)) return Av1Decoder::Status::Malformed;
    if (!read_frame_field(bits, 1, value, "reduced_tx_set", error)) return Av1Decoder::Status::Malformed;
    if (!read_film_grain_params(bits, sequence, error)) return Av1Decoder::Status::Malformed;

    out.header.header_bits = bits.position();
    if (combined_frame_obu) {
        if (!bits.align_zero()) {
            error = "non-zero AV1 reduced frame-header byte-alignment bit";
            return Av1Decoder::Status::Malformed;
        }
    } else if (!bits.trailing_bits()) {
        error = "invalid AV1 reduced frame-header trailing bits";
        return Av1Decoder::Status::Malformed;
    }
    out.header.header_bytes = bits.position() / 8u;
    out.header.parsed = true;

    const uint64_t output_pixels = static_cast<uint64_t>(out.header.upscaled_width) * frame_height;
    if (output_pixels > kMaxDecodedPixels) {
        error = "AV1 reduced still-picture frame exceeds the 64 megapixel output ceiling";
        return Av1Decoder::Status::TooLarge;
    }
    return Av1Decoder::Status::Ok;
}

bool parse_tile_group(const uint8_t* data, size_t size, size_t payload_offset,
                      const ParsedFrame& frame, size_t expected_first_tile,
                      Av1Decoder::Stream& stream, std::string& error) {
    if (!data || size == 0 || frame.tile_count == 0) {
        error = "empty AV1 tile group or frame tile grid";
        return false;
    }
    BitReader bits(data, size);
    uint32_t tile_start = 0;
    uint32_t tile_end = frame.tile_count - 1u;
    if (frame.tile_count > 1) {
        uint32_t tile_start_and_end_present = 0;
        if (!read_frame_field(bits, 1, tile_start_and_end_present,
                              "tile_start_and_end_present_flag", error)) return false;
        if (tile_start_and_end_present != 0) {
            const unsigned tile_bits = frame.tile_cols_log2 + frame.tile_rows_log2;
            if (!read_frame_field(bits, tile_bits, tile_start, "tg_start", error) ||
                !read_frame_field(bits, tile_bits, tile_end, "tg_end", error)) return false;
        }
    }
    if (tile_start > tile_end || tile_end >= frame.tile_count) {
        error = "AV1 tile-group tile range is outside the frame tile grid";
        return false;
    }
    if (tile_start != expected_first_tile) {
        error = "AV1 tile groups do not cover the frame tiles in raster order";
        return false;
    }
    if (!bits.align_zero()) {
        error = "non-zero AV1 tile-group byte-alignment bit";
        return false;
    }
    size_t position = bits.position() / 8u;
    for (uint32_t tile = tile_start; tile <= tile_end; ++tile) {
        size_t tile_size = 0;
        if (tile != tile_end) {
            const size_t size_bytes = frame.header.tile_size_bytes;
            if (size_bytes == 0 || size_bytes > 4 || position > size ||
                size - position < size_bytes) {
                error = "truncated AV1 tile-size field";
                return false;
            }
            uint32_t tile_size_minus_1 = 0;
            for (size_t i = 0; i < size_bytes; ++i) {
                tile_size_minus_1 |= static_cast<uint32_t>(data[position + i]) << (8u * i);
            }
            position += size_bytes;
            tile_size = static_cast<size_t>(tile_size_minus_1) + 1u;
            if (tile_size > size - position) {
                error = "AV1 tile payload extends past the end of its tile-group OBU";
                return false;
            }
        } else {
            if (position > size) {
                error = "AV1 tile-group header extends past its OBU";
                return false;
            }
            tile_size = size - position;
        }
        if (tile_size == 0) {
            error = "AV1 tile group contains an empty tile payload";
            return false;
        }
        if (tile_size > std::numeric_limits<size_t>::max() - stream.frame.tile_data_bytes) {
            error = "AV1 tile payload byte count overflows the host size type";
            return false;
        }
        stream.tiles.push_back({static_cast<uint16_t>(tile), payload_offset + position, tile_size});
        stream.frame.tile_data_bytes += tile_size;
        position += tile_size;
    }
    if (position != size) {
        error = "extra bytes remain after the AV1 tile-group payloads";
        return false;
    }
    ++stream.frame.tile_group_count;
    return true;
}

bool agrees_with_av1c(const Av1Decoder::SequenceHeader& sequence,
                      const AvifContainer::DecoderConfig& config) {
    return config.seq_profile == sequence.seq_profile &&
           config.seq_level_idx_0 == sequence.seq_level_idx_0 &&
           config.high_bitdepth == sequence.high_bitdepth &&
           config.twelve_bit == sequence.twelve_bit &&
           config.monochrome == sequence.monochrome &&
           config.subsampling_x == sequence.subsampling_x &&
           config.subsampling_y == sequence.subsampling_y &&
           config.chroma_sample_position == sequence.chroma_sample_position;
}

bool agrees_with_pixi(const Av1Decoder::SequenceHeader& sequence,
                      const std::vector<uint8_t>& depths) {
    for (uint8_t depth : depths) {
        if (depth != sequence.bit_depth) return false;
    }
    return true;
}

} // namespace

const char* Av1Decoder::status_string(Status status) {
    switch (status) {
        case Status::Ok: return "ok";
        case Status::Malformed: return "malformed";
        case Status::Unsupported: return "unsupported";
        case Status::TooLarge: return "too_large";
    }
    return "unknown";
}

Av1Decoder::Status Av1Decoder::inspect(const AvifContainer::Item& item,
                                       Stream& out, std::string& error) {
    out = Stream{};
    error.clear();

    if (item.type != "av01") {
        error = "the item is not an AV1 image item";
        return Status::Unsupported;
    }
    if (!item.has_ispe || !item.has_av1c || item.width == 0 || item.height == 0) {
        error = "AV1 image item is missing ispe dimensions or av1C configuration";
        return Status::Malformed;
    }
    if (item.payload.empty()) {
        error = "empty AV1 OBU stream";
        return Status::Malformed;
    }
    if (item.payload.size() > kMaxItemBytes) {
        error = "AV1 OBU stream exceeds the decoder's 64 MiB input ceiling";
        return Status::TooLarge;
    }
    const uint64_t pixel_count = static_cast<uint64_t>(item.width) * item.height;
    if (pixel_count > kMaxDecodedPixels) {
        error = "AV1 image exceeds the decoder's 64 megapixel output ceiling";
        return Status::TooLarge;
    }

    bool found_sequence = false;
    bool supported_sequence = false;
    bool saw_frame = false;
    bool saw_frame_header = false;
    bool saw_tile_group = false;
    bool saw_tile_list = false;
    bool unsupported_obu = false;
    bool unsupported_layer = false;
    bool frame_syntax_parsed = false;
    ParsedFrame parsed_frame;
    size_t next_tile = 0;
    size_t position = 0;

    while (position < item.payload.size()) {
        if (out.obus.size() >= kMaxObus) {
            error = "AV1 OBU count exceeds the 4096 unit ceiling";
            return Status::TooLarge;
        }
        const size_t header_offset = position;
        const uint8_t header = item.payload[position++];
        if ((header & 0x80u) != 0) {
            error = "AV1 obu_forbidden_bit is not zero";
            return Status::Malformed;
        }
        const uint8_t type = static_cast<uint8_t>((header >> 3) & 0x0fu);
        const bool has_extension = (header & 0x04u) != 0;
        const bool has_size_field = (header & 0x02u) != 0;
        if ((header & 0x01u) != 0) {
            error = "AV1 OBU reserved_1bit is not zero";
            return Status::Malformed;
        }

        Obu obu;
        obu.type = type;
        obu.has_extension = has_extension;
        if (has_extension) {
            if (position >= item.payload.size()) {
                error = "truncated AV1 OBU extension header";
                return Status::Malformed;
            }
            const uint8_t extension = item.payload[position++];
            obu.temporal_id = static_cast<uint8_t>(extension >> 5);
            obu.spatial_id = static_cast<uint8_t>((extension >> 3) & 0x03u);
            if ((extension & 0x07u) != 0) {
                error = "AV1 OBU extension reserved_3bits is not zero";
                return Status::Malformed;
            }
            if (obu.temporal_id != 0 || obu.spatial_id != 0) unsupported_layer = true;
        }

        size_t body_size = 0;
        if (has_size_field) {
            uint64_t encoded_size = 0;
            bool terminated = false;
            for (unsigned i = 0; i < 8; ++i) {
                if (position >= item.payload.size()) {
                    error = "truncated AV1 OBU LEB128 size";
                    return Status::Malformed;
                }
                const uint8_t byte = item.payload[position++];
                encoded_size |= static_cast<uint64_t>(byte & 0x7fu) << (7u * i);
                if ((byte & 0x80u) == 0) {
                    terminated = true;
                    break;
                }
            }
            if (!terminated) {
                error = "AV1 OBU LEB128 size exceeds eight bytes";
                return Status::Malformed;
            }
            if (encoded_size > item.payload.size() - position) {
                error = "AV1 OBU body extends past the end of the item";
                return Status::Malformed;
            }
            body_size = static_cast<size_t>(encoded_size);
        } else {
            // In a low-overhead OBU stream, an OBU without a size field is the
            // final OBU and consumes the remaining bytes.
            body_size = item.payload.size() - position;
        }
        obu.payload_offset = position;
        obu.payload_size = body_size;
        out.obus.push_back(obu);

        const uint8_t* body = item.payload.data() + position;
        position += body_size;
        if (!has_size_field) position = item.payload.size();

        if (type == 0 || (type >= 9 && type <= 14)) {
            // Reserved OBU types do not make the envelope unsafe to walk, but
            // their semantics are not part of the still-image subset.
            unsupported_obu = true;
            continue;
        }
        if (obu.temporal_id != 0 || obu.spatial_id != 0) {
            unsupported_layer = true;
        }

        switch (type) {
            case kObuTemporalDelimiter:
                if (body_size != 0) {
                    error = "AV1 temporal-delimiter OBU must have an empty body";
                    return Status::Malformed;
                }
                break;
            case kObuSequenceHeader: {
                if (found_sequence) {
                    error = "AV1 still-picture item has more than one sequence header";
                    return Status::Malformed;
                }
                found_sequence = true;
                const Status sequence_status = parse_sequence_header(
                    body, body_size, out.sequence, error);
                if (sequence_status == Status::Malformed || sequence_status == Status::TooLarge) {
                    return sequence_status;
                }
                supported_sequence = sequence_status == Status::Ok;
                break;
            }
            case kObuFrame: {
                if (!found_sequence) {
                    error = "AV1 coded frame appears before its sequence header";
                    return Status::Malformed;
                }
                if (saw_frame || saw_frame_header || body_size == 0) {
                    error = "invalid or duplicate AV1 frame OBU";
                    return Status::Malformed;
                }
                saw_frame = true;
                ++out.frame_obu_count;
                saw_tile_group = true; // OBU_FRAME contains a frame header and a tile group.
                if (supported_sequence && !unsupported_layer) {
                    const Status frame_status = parse_reduced_frame_header(
                        body, body_size, out.sequence, true, parsed_frame, error);
                    if (frame_status != Status::Ok) return frame_status;
                    if (parsed_frame.header.header_bytes > body_size) {
                        error = "AV1 frame header extends past its OBU_FRAME body";
                        return Status::Malformed;
                    }
                    out.frame = parsed_frame.header;
                    frame_syntax_parsed = true;
                    const size_t tile_offset = parsed_frame.header.header_bytes;
                    if (!parse_tile_group(body + tile_offset, body_size - tile_offset,
                                          obu.payload_offset + tile_offset, parsed_frame,
                                          0, out, error)) return Status::Malformed;
                    next_tile = out.tiles.size();
                }
                break;
            }
            case kObuFrameHeader: {
                if (!found_sequence) {
                    error = "AV1 frame header appears before its sequence header";
                    return Status::Malformed;
                }
                if (saw_frame || saw_frame_header || body_size == 0) {
                    error = "invalid or duplicate AV1 frame-header OBU";
                    return Status::Malformed;
                }
                saw_frame_header = true;
                ++out.frame_obu_count;
                if (supported_sequence && !unsupported_layer) {
                    const Status frame_status = parse_reduced_frame_header(
                        body, body_size, out.sequence, false, parsed_frame, error);
                    if (frame_status != Status::Ok) return frame_status;
                    out.frame = parsed_frame.header;
                    frame_syntax_parsed = true;
                }
                break;
            }
            case kObuTileGroup:
                if (!found_sequence || (!saw_frame_header && !saw_frame) || body_size == 0) {
                    error = "AV1 tile-group OBU has no preceding frame header";
                    return Status::Malformed;
                }
                saw_tile_group = true;
                if (frame_syntax_parsed) {
                    if (next_tile >= parsed_frame.tile_count) {
                        error = "duplicate AV1 tile-group OBU after all frame tiles";
                        return Status::Malformed;
                    }
                    if (!parse_tile_group(body, body_size, obu.payload_offset,
                                          parsed_frame, next_tile, out, error)) {
                        return Status::Malformed;
                    }
                    next_tile = out.tiles.size();
                }
                break;
            case kObuTileList:
                saw_tile_list = true;
                unsupported_obu = true;
                break;
            case kObuRedundantFrameHeader:
                unsupported_obu = true;
                break;
            case kObuMetadata:
            case kObuPadding:
                break;
            default:
                unsupported_obu = true;
                break;
        }

        // A no-size OBU consumes the entire suffix; the loop will end after it.
        if (position == header_offset) { // Defensive progress guard.
            error = "AV1 OBU parser made no progress";
            return Status::Malformed;
        }
    }

    if (!found_sequence) {
        error = "AV1 still-picture item has no sequence-header OBU";
        return Status::Malformed;
    }
    if (saw_frame && saw_frame_header) {
        error = "AV1 still-picture item mixes OBU_FRAME and OBU_FRAME_HEADER";
        return Status::Malformed;
    }
    if (!saw_frame && saw_frame_header && !saw_tile_group) {
        error = "AV1 frame-header OBU has no tile-group OBU";
        return Status::Malformed;
    }
    out.has_coded_frame = saw_frame || (saw_frame_header && saw_tile_group);
    if (!out.has_coded_frame && !saw_tile_list) {
        error = "AV1 still-picture item has no coded-frame OBU";
        return Status::Malformed;
    }
    if (supported_sequence && !unsupported_layer && (saw_frame || saw_frame_header)) {
        if (!frame_syntax_parsed || !out.frame.parsed) {
            error = "AV1 still-picture frame header was not fully parsed";
            return Status::Malformed;
        }
        if (next_tile != parsed_frame.tile_count || out.tiles.size() != parsed_frame.tile_count) {
            error = "AV1 frame tile groups do not cover every tile exactly once";
            return Status::Malformed;
        }
    }
    if (!supported_sequence || unsupported_layer || unsupported_obu) {
        if (error.empty()) {
            if (!supported_sequence) error = "AV1 sequence header is outside the supported subset";
            else if (unsupported_layer) error = "AV1 temporal or spatial layers are not supported yet";
            else error = "AV1 OBU type is outside the supported still-picture subset";
        }
        return Status::Unsupported;
    }
    if (saw_tile_list) {
        error = "AV1 tile-list pictures are not supported yet";
        return Status::Unsupported;
    }
    if (item.width > out.sequence.max_frame_width || item.height > out.sequence.max_frame_height) {
        error = "AVIF ispe dimensions exceed the AV1 sequence's maximum frame dimensions";
        return Status::Malformed;
    }
    if (item.width != out.frame.upscaled_width || item.height != out.frame.frame_height) {
        error = "AV1 reduced still-picture frame dimensions disagree with the AVIF ispe property";
        return Status::Malformed;
    }
    if (!agrees_with_av1c(out.sequence, item.av1c)) {
        error = "AV1 sequence header disagrees with the AVIF av1C configuration";
        return Status::Malformed;
    }
    if (item.has_pixi && !agrees_with_pixi(out.sequence, item.bit_depth)) {
        error = "AV1 sequence bit depth disagrees with the AVIF pixi property";
        return Status::Malformed;
    }
    return Status::Ok;
}

} // namespace litebird
