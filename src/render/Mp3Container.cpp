#include "litebird/render/Mp3Container.hpp"

#include <cstring>

namespace litebird {
namespace {

constexpr std::size_t kMaxFrames = 4u * 1024u * 1024u;
constexpr std::size_t kMaxId3Size = 256u * 1024u * 1024u;

/// The bitrate tables, kbps (ISO/IEC 11172-3 §2.4.2.3, 13818-3 §2.4.2.3),
/// indexed [version_group][layer][index]. `version_group` folds the three
/// versions by their table: MPEG-1 alone, MPEG-2 and MPEG-2.5 sharing one.
const uint32_t kBitrateTable[2][3][16] = {
    {   // MPEG-1
        {0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0},  // Layer I
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0},     // Layer II
        {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0},      // Layer III
    },
    {   // MPEG-2 and MPEG-2.5
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0},     // Layer I
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},          // Layer II
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},          // Layer III
    },
};

/// The samplerate table, hertz, indexed [version][index]: MPEG-2 is half
/// MPEG-1, MPEG-2.5 is a quarter.
const uint32_t kSampleRateTable[3][3] = {
    {44100, 48000, 32000},   // MPEG-1
    {22050, 24000, 16000},   // MPEG-2
    {11025, 12000, 8000},    // MPEG-2.5
};

struct HeaderInfo {
    unsigned version = 0;        ///< 1, 2 or 25 (2.5)
    unsigned layer = 0;
    uint32_t bitrate_kbps = 0;
    uint32_t sample_rate = 0;
    uint16_t num_channels = 0;
    const char* channel_mode = "";
    uint32_t samples_per_frame = 0;
    uint32_t size = 0;           ///< the whole frame's bytes
    bool crc = false;
};

/// Decodes one four-byte frame header, per the tables. Answers false with a
/// reason when the header names a value this parser refuses.
bool decode_header(const uint8_t* data, std::size_t size, std::size_t pos,
                   HeaderInfo& out, std::string& error) {
    if (pos + 4 > size) {
        error = "a frame header runs past the file";
        return false;
    }
    const uint8_t b0 = data[pos], b1 = data[pos + 1], b2 = data[pos + 2], b3 = data[pos + 3];
    if (b0 != 0xFF || (b1 & 0xE0) != 0xE0) {
        error = "a frame header's sync bits are not a frame sync";
        return false;
    }
    const unsigned version_bits = (b1 >> 3) & 0x03;
    if (version_bits == 1) {
        error = "a frame header names the reserved MPEG version";
        return false;
    }
    const unsigned layer_bits = (b1 >> 1) & 0x03;
    if (layer_bits == 0) {
        error = "a frame header names the reserved layer";
        return false;
    }
    const unsigned version_group = version_bits == 3 ? 0 : 1;   // MPEG-1 vs MPEG-2/2.5
    const unsigned layer = layer_bits == 3 ? 1 : (layer_bits == 2 ? 2 : 3);
    const unsigned bitrate_index = (b2 >> 4) & 0x0F;
    if (bitrate_index == 0) {
        error = "a frame header names the free-format bitrate, which this parser does not read";
        return false;
    }
    if (bitrate_index == 15) {
        error = "a frame header names the bad bitrate entry";
        return false;
    }
    const unsigned samplerate_index = (b2 >> 2) & 0x03;
    if (samplerate_index == 3) {
        error = "a frame header names the reserved samplerate";
        return false;
    }
    const unsigned version_index = version_bits == 3 ? 0 : (version_bits == 2 ? 1 : 2);
    const unsigned padding = (b2 >> 1) & 0x01;
    // The channel mode lives in the fourth byte's top bits; b2's own low
    // bits are the private and extension bits, not the mode.
    const unsigned mode_bits = (b3 >> 6) & 0x03;
    static const char* const kModes[4] = {"stereo", "joint stereo", "dual channel", "mono"};
    static const uint8_t kModeChannels[4] = {2, 2, 2, 1};

    out.version = version_bits == 3 ? 1 : (version_bits == 2 ? 2 : 25);
    out.layer = layer;
    out.bitrate_kbps = kBitrateTable[version_group][layer - 1][bitrate_index];
    out.sample_rate = kSampleRateTable[version_index][samplerate_index];
    out.num_channels = kModeChannels[mode_bits];
    out.channel_mode = kModes[mode_bits];
    out.crc = (b1 & 0x01) == 0;
    out.samples_per_frame = layer == 1 ? 384 : (layer == 2 ? 1152 : (out.version == 1 ? 1152 : 576));
    // The frame length, per the tables: Layer I counts 4-byte slots, the
    // others whole bytes, padding included.
    if (layer == 1) {
        out.size = (12u * out.bitrate_kbps * 1000u / out.sample_rate + padding) * 4u;
    } else {
        const uint32_t coefficient = out.samples_per_frame / 8u;
        out.size = coefficient * out.bitrate_kbps * 1000u / out.sample_rate + padding;
    }
    if (out.size < 4) {
        error = "a frame header computes a frame smaller than its own header";
        return false;
    }
    return true;
}

/// The Xing/Info or VBRI header inside the first frame, when it is there.
void read_xing_or_vbri(const uint8_t* data, std::size_t size, std::size_t frame_offset,
                       const HeaderInfo& header, Mp3Container::File& file) {
    // After the header and the CRC, the side info occupies 17 bytes mono
    // and 32 otherwise (MPEG-1 Layer III); MPEG-2's is 9 and 17. The Xing
    // tag sits behind it; VBRI's offset is the Fraunhofer convention.
    if (header.layer != 3) return;
    std::size_t base = frame_offset + 4 + (header.crc ? 2 : 0);
    static const uint8_t kSideInfo[2][2] = {{17, 32}, {9, 17}};   // [mpeg2][mono]
    const std::size_t side = kSideInfo[header.version == 1 ? 0 : 1][header.num_channels == 1 ? 0 : 1];
    if (base + side + 12 > size) return;
    const std::size_t xing_at = base + side;
    if (std::memcmp(data + xing_at, "Xing", 4) == 0 || std::memcmp(data + xing_at, "Info", 4) == 0) {
        const uint32_t flags = (uint32_t(data[xing_at + 4]) << 24) | (uint32_t(data[xing_at + 5]) << 16) |
                               (uint32_t(data[xing_at + 6]) << 8) | uint32_t(data[xing_at + 7]);
        std::size_t p = xing_at + 8;
        if (flags & 0x01) {
            file.xing_frames = (uint32_t(data[p]) << 24) | (uint32_t(data[p + 1]) << 16) |
                               (uint32_t(data[p + 2]) << 8) | uint32_t(data[p + 3]);
            p += 4;
        }
        if (flags & 0x02) {
            file.xing_bytes = (uint32_t(data[p]) << 24) | (uint32_t(data[p + 1]) << 16) |
                              (uint32_t(data[p + 2]) << 8) | uint32_t(data[p + 3]);
            p += 4;
        }
        file.has_xing = (flags & 0x01) != 0;
    } else if (base + 36 + 16 <= size && std::memcmp(data + base + 36, "VBRI", 4) == 0) {
        const std::size_t vbri = base + 36;
        file.vbri_frames = (uint32_t(data[vbri + 14]) << 24) | (uint32_t(data[vbri + 15]) << 16) |
                           (uint32_t(data[vbri + 16]) << 8) | uint32_t(data[vbri + 17]);
        file.has_vbri = true;
    }
}

} // namespace

bool Mp3Container::looks_like_mp3(const uint8_t* data, std::size_t size) {
    if (size >= 3 && std::memcmp(data, "ID3", 3) == 0) return true;
    if (size >= 2 && data[0] == 0xFF && (data[1] & 0xE0) == 0xE0) {
        // A sync, but not every sync is an MP3 frame: check the tables.
        const unsigned version_bits = (data[1] >> 3) & 0x03;
        const unsigned layer_bits = (data[1] >> 1) & 0x03;
        return version_bits != 1 && layer_bits != 0;
    }
    return false;
}

Mp3Container::File Mp3Container::parse(const uint8_t* data, std::size_t size) {
    File file;
    if (!looks_like_mp3(data, size)) {
        file.status = Status::NotMp3;
        file.error = "the bytes open with no ID3 tag and no frame sync";
        return file;
    }

    std::size_t pos = 0;
    if (size >= 10 && std::memcmp(data, "ID3", 3) == 0) {
        file.has_id3 = true;
        const uint8_t major = data[3];
        if (major >= 2 && major <= 4) {
            file.id3_version = "2." + std::to_string(major);
        }
        // The size is syncsafe: four bytes of seven bits each.
        const uint64_t tag_size = (uint64_t(data[6] & 0x7F) << 21) | (uint64_t(data[7] & 0x7F) << 14) |
                                  (uint64_t(data[8] & 0x7F) << 7) | uint64_t(data[9] & 0x7F);
        if (tag_size > kMaxId3Size) {
            file.status = Status::Unsupported;
            file.error = "the ID3 tag is larger than this parser reads";
            return file;
        }
        if (10 + tag_size > size) {
            file.status = Status::Malformed;
            file.error = "the ID3 tag's size runs past the file";
            return file;
        }
        file.id3_size = 10 + std::size_t(tag_size);
        pos = file.id3_size;
    }

    HeaderInfo first;
    bool have_first = false;
    uint64_t sample_index = 0;
    while (pos < size) {
        // Sync: slide forward a byte at a time until the bits match (the
        // stream may carry garbage between frames, and the walk says so).
        if (data[pos] != 0xFF || pos + 1 >= size || (data[pos + 1] & 0xE0) != 0xE0) {
            ++pos;
            continue;
        }
        HeaderInfo header;
        std::string err;
        if (!decode_header(data, size, pos, header, err)) {
            if (have_first) {
                // The frame table has started: a sync that fails its tables
                // is a broken frame, not garbage between frames. The stream's
                // own refuse rules — free-format bitrate is Unsupported, the
                // reserved entries and the bad index Malformed — apply here.
                file.error = err;
                file.status = (err.find("free-format") != std::string::npos)
                                  ? Status::Unsupported
                                  : Status::Malformed;
                return file;
            }
            // Before the first frame: leading noise. Slide.
            ++pos;
            continue;
        }
        if (!have_first) {
            first = header;
            have_first = true;
            file.version_name = header.version == 1 ? "MPEG1" : (header.version == 2 ? "MPEG2" : "MPEG2.5");
            file.layer = header.layer;
            file.bitrate_kbps = header.bitrate_kbps;
            file.sample_rate = header.sample_rate;
            file.num_channels = header.num_channels;
            file.channel_mode = header.channel_mode;
            file.samples_per_frame = header.samples_per_frame;
            read_xing_or_vbri(data, size, pos, header, file);
        } else if (header.version != first.version || header.layer != first.layer ||
                   header.sample_rate != first.sample_rate ||
                   header.num_channels != first.num_channels) {
            file.status = Status::Malformed;
            file.error = std::string("a frame's header disagrees with the stream's first frame (") +
                         "version " + std::to_string(header.version) + " vs " +
                         std::to_string(first.version) + ", layer " + std::to_string(header.layer) +
                         " vs " + std::to_string(first.layer) + ", samplerate " +
                         std::to_string(header.sample_rate) + " vs " +
                         std::to_string(first.sample_rate) + ")";
            return file;
        }
        if (pos + header.size > size) {
            file.status = Status::Malformed;
            file.error = "a frame's bytes run past the file";
            return file;
        }
        if (file.frames.size() >= kMaxFrames) {
            file.status = Status::Unsupported;
            file.error = "the stream holds more frames than this parser reads";
            return file;
        }
        file.frames.push_back({pos, header.size, sample_index, true});
        sample_index += header.samples_per_frame;
        pos += header.size;
    }

    if (!have_first) {
        file.status = Status::NotMp3;
        file.error = "the bytes carry no readable MPEG audio frame";
        return file;
    }
    if (file.frames.empty()) {
        file.status = Status::Malformed;
        file.error = "the stream locates no frame";
        return file;
    }
    file.duration_ns = uint64_t(double(file.frames.size() * first.samples_per_frame) *
                                1e9 / double(first.sample_rate));
    file.status = Status::Ok;
    file.error.clear();
    return file;
}

} // namespace litebird
