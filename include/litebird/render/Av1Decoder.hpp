#pragma once

#include "litebird/render/AvifContainer.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// The AV1 picture decoder, built from the low-overhead OBU stream inward.
///
/// The first milestone validates OBU framing and the reduced Profile 0
/// still-picture sequence header used by AVIF. `inspect` does not entropy
/// decode a tile or produce pixels: it is intentionally a separate step from
/// pixel decoding, and `Status::Ok` here only means this syntax layer agrees
/// with the AVIF item's metadata and contains a coded-frame OBU.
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

    struct Stream {
        std::vector<Obu> obus;
        SequenceHeader sequence;
        /// Number of OBU_FRAME and OBU_FRAME_HEADER units (at most one for a still image).
        size_t frame_obu_count = 0;
        bool has_coded_frame = false;
    };

    /// Validate OBU framing and the reduced Profile 0 still-picture sequence
    /// header in a located AV1 item. A successful inspection is not a decoded
    /// image; pixel decoding is the next layer of this class.
    static Status inspect(const AvifContainer::Item& item, Stream& out, std::string& error);

    static const char* status_string(Status status);
};

} // namespace litebird
