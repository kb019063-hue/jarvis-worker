// AV1 still-picture decoder, starting at the low-overhead OBU stream.
//
// This first layer is deliberately narrow. It validates the OBU envelopes,
// reads the reduced Profile 0 still-picture sequence header, and checks the
// sequence fields against AVIF's ispe/pixi/av1C properties. It does not yet
// parse the frame header or arithmetic-coded tile data; an `Ok` inspection is
// therefore not a pixel decode.

#include "litebird/render/Av1Decoder.hpp"

#include <cstdint>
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
            case kObuFrame:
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
                break;
            case kObuFrameHeader:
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
                break;
            case kObuTileGroup:
                if (!found_sequence || !saw_frame_header || saw_frame || body_size == 0) {
                    error = "AV1 tile-group OBU has no preceding frame-header OBU";
                    return Status::Malformed;
                }
                saw_tile_group = true;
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
