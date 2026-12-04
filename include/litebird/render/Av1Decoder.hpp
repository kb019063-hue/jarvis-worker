#pragma once

#include "litebird/render/AvifContainer.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// The AV1 picture decoder, built from the low-overhead OBU stream inward.
///
/// The parser validates OBU framing, the reduced Profile 0 still-picture
/// sequence and uncompressed frame headers, and tile-group byte ranges. It
/// does not entropy-decode a tile or produce pixels: `Status::Ok` means this
/// bounded syntax layer agrees with the AVIF metadata and the picture contains
/// a complete, structurally valid set of tile payloads.
class Av1Decoder {
public:
    enum class Status {
        Ok,
        Malformed,
        Unsupported,
        TooLarge,
    };

    struct Obu {
        uint8_t type = 0;
        uint8_t temporal_id = 0;
        uint8_t spatial_id = 0;
        bool has_extension = false;
        size_t payload_offset = 0;   ///< Offset into `AvifContainer::Item::payload`.
        size_t payload_size = 0;
    };

    struct SequenceHeader {
        uint8_t seq_profile = 0;
        uint8_t seq_level_idx_0 = 0;
        bool still_picture = false;
        bool reduced_still_picture_header = false;
        uint32_t max_frame_width = 0;
        uint32_t max_frame_height = 0;
        bool use_128x128_superblock = false;
        bool enable_filter_intra = false;
        bool enable_intra_edge_filter = false;
        bool enable_superres = false;
        bool enable_cdef = false;
        bool enable_restoration = false;
        bool high_bitdepth = false;
        bool twelve_bit = false;
        bool monochrome = false;
        uint8_t bit_depth = 8;
        bool colour_description_present = false;
        uint8_t colour_primaries = 2;
        uint8_t transfer_characteristics = 2;
        uint8_t matrix_coefficients = 2;
        bool full_range = false;
        bool subsampling_x = false;
        bool subsampling_y = false;
        uint8_t chroma_sample_position = 0;
        bool separate_uv_delta_q = false;
        bool film_grain_params_present = false;
    };

    struct Tile {
        uint16_t index = 0;            ///< Raster-order tile number in the frame.
        size_t payload_offset = 0;     ///< Offset into `AvifContainer::Item::payload`.
        size_t payload_size = 0;       ///< Raw tile_data bytes; inspect() only bounds-checks them.
    };

    struct FrameHeader {
        bool parsed = false;
        bool disable_cdf_update = false; ///< Frame flag consumed by tile symbol decoding.
        uint32_t frame_width = 0;      ///< Coded width after the super-resolution step.
        uint32_t frame_height = 0;
        uint32_t upscaled_width = 0;   ///< Frame width before super-resolution.
        uint32_t render_width = 0;
        uint32_t render_height = 0;
        uint8_t base_q_idx = 0;
        bool use_superres = false;
        bool allow_screen_content_tools = false;
        bool allow_intrabc = false;
        bool segmentation_enabled = false; ///< Parsed for block-syntax gating.
        bool coded_lossless = false;
        bool all_lossless = false;
        uint16_t tile_cols = 0;
        uint16_t tile_rows = 0;
        uint8_t tile_size_bytes = 0;
        size_t header_bits = 0;        ///< Uncompressed frame-header syntax bits.
        size_t header_bytes = 0;       ///< Header plus alignment/trailing bits in its OBU.
        size_t tile_group_count = 0;
        size_t tile_data_bytes = 0;
    };

    struct Stream {
        std::vector<Obu> obus;
        SequenceHeader sequence;
        FrameHeader frame;
        std::vector<Tile> tiles;
        /// Number of OBU_FRAME and OBU_FRAME_HEADER units (at most one for a still image).
        size_t frame_obu_count = 0;
        bool has_coded_frame = false;
    };

    /// Validate OBU framing, the reduced Profile 0 still-picture sequence and
    /// frame headers, and tile-group bounds in a located AV1 item. A successful
    /// inspection is not a decoded image; pixel decoding is the next layer.
    static Status inspect(const AvifContainer::Item& item, Stream& out, std::string& error);

    static const char* status_string(Status status);
};

} // namespace litebird
