#include "litebird/render/WebmContainer.hpp"

#include <cstring>

namespace litebird {
namespace {

constexpr std::size_t kMaxDepth = 32;
constexpr std::size_t kMaxTracks = 64;
constexpr std::size_t kMaxFrames = 4u * 1024u * 1024u;

// --- Matroska's element IDs (the ones this parser reads) -------------------

constexpr uint32_t kIdEbmlHeader = 0x1A45DFA3;
constexpr uint32_t kIdSegment = 0x18538067;
constexpr uint32_t kIdInfo = 0x1549A966;
constexpr uint32_t kIdTimecodeScale = 0x2AD7B1;
constexpr uint32_t kIdDuration = 0x4489;
constexpr uint32_t kIdTracks = 0x1654AE6B;
constexpr uint32_t kIdTrackEntry = 0xAE;
constexpr uint32_t kIdTrackNumber = 0xD7;
constexpr uint32_t kIdTrackType = 0x83;
constexpr uint32_t kIdCodecId = 0x86;
constexpr uint32_t kIdAudio = 0xE1;
constexpr uint32_t kIdVideo = 0xE0;
constexpr uint32_t kIdSamplingFrequency = 0xB5;
constexpr uint32_t kIdChannels = 0x9F;
constexpr uint32_t kIdPixelWidth = 0xB0;
constexpr uint32_t kIdPixelHeight = 0xBA;
constexpr uint32_t kIdCluster = 0x1F43B675;
constexpr uint32_t kIdClusterTimecode = 0xE7;
constexpr uint32_t kIdSimpleBlock = 0xA3;
constexpr uint32_t kIdBlockGroup = 0xA0;
constexpr uint32_t kIdBlock = 0xA1;
constexpr uint32_t kIdVoid = 0xEC;
constexpr uint32_t kIdCrc32 = 0xBF;

/// Reads one EBML element header at `pos`, within [0, end). Answers the ID,
/// the payload span, and whether the size was the unknown form.
bool read_element(const uint8_t* data, std::size_t pos, std::size_t end,
                  uint32_t& id, std::size_t& payload, std::size_t& size,
                  bool& unknown_size, std::string& error) {
    if (pos >= end) {
        error = "an element header runs past its parent";
        return false;
    }
    // The ID: its length is the position of the first set bit, 1..4 bytes.
    const uint8_t first = data[pos];
    int id_len = 0;
    for (int bit = 7; bit >= 0; --bit) {
        if (first & (1 << bit)) { id_len = 8 - bit; break; }
    }
    if (id_len == 0 || pos + std::size_t(id_len) > end) {
        error = "an element ID runs past its parent";
        return false;
    }
    uint32_t id_value = first;
    for (int i = 1; i < id_len; ++i) {
        id_value = (id_value << 8) | data[pos + std::size_t(i)];
    }
    // The size: the same scheme, 1..8 bytes, marker bit stripped.
    std::size_t sp = pos + std::size_t(id_len);
    if (sp >= end) {
        error = "an element size runs past its parent";
        return false;
    }
    const uint8_t sfirst = data[sp];
    int size_len = 0;
    for (int bit = 7; bit >= 0; --bit) {
        if (sfirst & (1 << bit)) { size_len = 8 - bit; break; }
    }
    if (size_len == 0 || sp + std::size_t(size_len) > end) {
        error = "an element size runs past its parent";
        return false;
    }
    uint64_t size_value = sfirst;
    for (int i = 1; i < size_len; ++i) {
        size_value = (size_value << 8) | data[sp + std::size_t(i)];
    }
    const uint64_t marker = (uint64_t(1) << (7 * std::size_t(size_len))) - 1;
    size_value &= marker;
    unknown_size = (size_value == marker);
    std::size_t content = std::size_t(size_value);
    if (unknown_size) {
        // Unknown size: the element runs to the end of its parent. The
        // specification allows it for the Segment and the Cluster.
        if (id_value != kIdSegment && id_value != kIdCluster) {
            error = "an element other than a Segment or a Cluster carries the unknown size";
            return false;
        }
        content = std::size_t(end - sp - size_len);
    }
    if (sp + std::size_t(size_len) + content > end) {
        error = "an element's payload runs past its parent";
        return false;
    }
    id = id_value;
    payload = sp + std::size_t(size_len);
    size = content;
    return true;
}

uint64_t read_uint(const uint8_t* data, std::size_t size) {
    uint64_t v = 0;
    for (std::size_t i = 0; i < size && i < 8; ++i) v = (v << 8) | data[i];
    return v;
}

double read_float(const uint8_t* data, std::size_t size) {
    if (size == 4) {
        uint32_t bits = uint32_t(data[0]) | (uint32_t(data[1]) << 8) |
                        (uint32_t(data[2]) << 16) | (uint32_t(data[3]) << 24);
        float f;
        std::memcpy(&f, &bits, 4);
        return double(f);
    }
    if (size == 8) {
        uint64_t bits = 0;
        for (std::size_t i = 0; i < 8; ++i) bits = (bits << 8) | data[i];
        double d;
        std::memcpy(&d, &bits, 8);
        return d;
    }
    if (size == 0) return 0.0;
    // A 10-bit extended float: refuse it by answering zero — the caller
    // treats a missing or unreadable Duration as absent.
    return 0.0;
}

std::string read_string(const uint8_t* data, std::size_t size) {
    return std::string(reinterpret_cast<const char*>(data), size);
}

/// One block's payload (a SimpleBlock's, or a BlockGroup's Block's): the
/// track number as a VINT, a signed 16-bit relative timecode, a flags byte,
/// and the frames — one, or laced. Appends each frame the block locates.
bool read_block_payload(const uint8_t* data, std::size_t payload,
                        std::size_t size, uint64_t cluster_timecode,
                        uint64_t scale_ns, bool keyframe_allowed,
                        WebmContainer::File& file, std::string& error) {
    if (size < 4) {
        error = "a block is too small to hold its own header";
        return false;
    }
    // The track number: a VINT with the same leading-zero marker scheme.
    std::size_t p = payload;
    const std::size_t pend = payload + size;
    const uint8_t tfirst = data[p];
    int tlen = 0;
    for (int bit = 7; bit >= 0; --bit) {
        if (tfirst & (1 << bit)) { tlen = 8 - bit; break; }
    }
    if (tlen == 0 || p + std::size_t(tlen) + 3 > pend) {
        error = "a block's track number runs past the block";
        return false;
    }
    uint64_t track = tfirst;
    for (int i = 1; i < tlen; ++i) track = (track << 8) | data[p + std::size_t(i)];
    // The track number's VINT carries its marker bit: strip it, as the
    // specification's block header does — one byte 0x81 names track 1.
    track &= (uint64_t(1) << (7 * std::size_t(tlen))) - 1;
    p += std::size_t(tlen);
    const int64_t rel = int64_t(uint16_t((uint16_t(data[p]) << 8) | uint16_t(data[p + 1])));
    p += 2;
    const uint8_t flags = data[p];
    p += 1;
    const bool keyframe = keyframe_allowed ? (flags & 0x80) != 0 : false;
    const unsigned lacing = (flags >> 1) & 0x03;

    // The frames: one, or laced into many. Each is located, not decoded.
    auto push_frame = [&](uint64_t offset, uint64_t frame_size) -> bool {
        if (file.frames.size() >= kMaxFrames) {
            error = "the file holds more frames than this parser reads";
            return false;
        }
        file.frames.push_back({track,
                               uint64_t(int64_t(cluster_timecode) * int64_t(scale_ns)) +
                                   uint64_t(rel * int64_t(scale_ns)),
                               offset, frame_size, keyframe});
        return true;
    };

    if (lacing == 0) {
        if (p >= pend) {
            error = "a block holds no frame bytes";
            return false;
        }
        return push_frame(p, uint64_t(pend - p));
    }
    if (p + 1 > pend) {
        error = "a laced block is too small for its frame count";
        return false;
    }
    const std::size_t frame_count = std::size_t(data[p]) + 1;
    p += 1;
    if (frame_count < 2 || frame_count > 255) {
        error = "a laced block holds a frame count this parser does not read";
        return false;
    }
    if (lacing == 1) {
        // Xiph: (count - 1) one-byte lengths; the last frame takes the rest.
        if (p + frame_count - 1 > pend) {
            error = "a Xiph-laced block's length table runs past the block";
            return false;
        }
        uint64_t counted = 0;
        std::vector<uint64_t> sizes(frame_count, 0);
        for (std::size_t i = 0; i + 1 < frame_count; ++i) {
            sizes[i] = data[p + i];
            counted += sizes[i];
        }
        p += frame_count - 1;
        sizes[frame_count - 1] = uint64_t(pend - p) - counted;
        if (uint64_t(pend - p) < counted) {
            error = "a Xiph-laced block's lengths overrun its frames";
            return false;
        }
        for (std::size_t i = 0; i < frame_count; ++i) {
            if (p + sizes[i] > pend) {
                error = "a laced frame runs past the block";
                return false;
            }
            if (!push_frame(p, sizes[i])) return false;
            p += sizes[i];
        }
        return true;
    }
    if (lacing == 2) {
        // Fixed: every frame the same size, the rest divided evenly.
        const uint64_t rest = uint64_t(pend - p);
        if (rest % frame_count != 0) {
            error = "a fixed-laced block's bytes do not divide by its frame count";
            return false;
        }
        const uint64_t each = rest / frame_count;
        for (std::size_t i = 0; i < frame_count; ++i) {
            if (!push_frame(p + i * each, each)) return false;
        }
        return true;
    }
    // EBML lacing: the first size is a VINT; each next frame's size is the
    // previous plus a signed VINT whose length shares the first's scheme.
    auto read_size_vint = [&](std::size_t at, int64_t& value, std::size_t& used) -> bool {
        if (at >= pend) return false;
        const uint8_t b = data[at];
        int len = 0;
        for (int bit = 7; bit >= 0; --bit) {
            if (b & (1 << bit)) { len = 8 - bit; break; }
        }
        if (len == 0 || at + std::size_t(len) > pend) return false;
        uint64_t raw = b;
        for (int i = 1; i < len; ++i) raw = (raw << 8) | data[at + std::size_t(i)];
        const uint64_t marker = (uint64_t(1) << (7 * std::size_t(len))) - 1;
        value = int64_t(raw & marker);
        used = std::size_t(len);
        return true;
    };
    int64_t first_size = 0;
    std::size_t used = 0;
    if (!read_size_vint(p, first_size, used)) {
        error = "an EBML-laced block's first size runs past the block";
        return false;
    }
    p += used;
    if (first_size < 0 || uint64_t(first_size) > uint64_t(pend - p)) {
        error = "an EBML-laced block's first size overruns its frames";
        return false;
    }
    std::vector<uint64_t> sizes(frame_count, 0);
    sizes[0] = uint64_t(first_size);
    int64_t previous = first_size;
    for (std::size_t i = 1; i + 1 < frame_count; ++i) {
        int64_t delta = 0;
        if (!read_size_vint(p, delta, used)) {
            error = "an EBML-laced block's size deltas run past the block";
            return false;
        }
        p += used;
        // The delta is a signed integer on the data bits, two's complement:
        // all data bits set is -1, half of them the most negative value.
        const uint64_t marker = (uint64_t(1) << (7 * std::size_t(used))) - 1;
        const uint64_t modulus = marker + 1;
        const int64_t signed_delta = (uint64_t(delta) < modulus / 2)
                                         ? int64_t(delta)
                                         : int64_t(delta) - int64_t(modulus);
        previous += signed_delta;
        if (previous < 0 || previous > int64_t(pend - p)) {
            error = "an EBML-laced block's sizes overrun its frames";
            return false;
        }
        sizes[i] = uint64_t(previous);
    }
    sizes[frame_count - 1] = uint64_t(pend - p) - sizes[0];
    for (std::size_t i = 2; i + 1 < frame_count; ++i) sizes[frame_count - 1] -= sizes[i];
    uint64_t sum = 0;
    for (std::size_t i = 0; i + 1 < frame_count; ++i) sum += sizes[i];
    if (sum > uint64_t(pend - p)) {
        error = "an EBML-laced block's lengths overrun its frames";
        return false;
    }
    for (std::size_t i = 0; i < frame_count; ++i) {
        if (p + sizes[i] > pend) {
            error = "a laced frame runs past the block";
            return false;
        }
        if (!push_frame(p, sizes[i])) return false;
        p += sizes[i];
    }
    return true;
}

} // namespace

const WebmContainer::Track* WebmContainer::File::track_by_number(uint64_t number) const {
    for (const auto& t : tracks) {
        if (t.number == number) return &t;
    }
    return nullptr;
}

std::vector<WebmContainer::Frame> WebmContainer::frames_of_track(const File& file,
                                                                 uint64_t number) {
    std::vector<Frame> out;
    for (const auto& f : file.frames) {
        if (f.track_number == number) out.push_back(f);
    }
    return out;
}

bool WebmContainer::looks_like_webm(const uint8_t* data, std::size_t size) {
    if (size < 4) return false;
    const uint8_t head[4] = {0x1A, 0x45, 0xDF, 0xA3};
    return std::memcmp(data, head, 4) == 0;
}

WebmContainer::File WebmContainer::parse(const uint8_t* data, std::size_t size) {
    File file;
    if (!looks_like_webm(data, size)) {
        file.status = Status::NotWebm;
        file.error = "the bytes open with no EBML header";
        return file;
    }

    bool have_ebml_header = false;
    bool have_segment = false;
    bool have_info = false;
    bool have_tracks = false;
    uint64_t cluster_ticks = 0;
    int depth = 0;

    // The walk: a stack of spans would do, but the tree is shallow and the
    // recursion below carries the depth cap instead.
    // (Recursive lambda through a struct: the parsers read cleaner.)
    struct Walker {
        const uint8_t* data;
        std::size_t size;
        WebmContainer::File* file;
        bool* have_ebml_header;
        bool* have_segment;
        bool* have_info;
        bool* have_tracks;
        uint64_t* cluster_ticks;
        int* depth;
        std::string error;

        bool walk(std::size_t pos, std::size_t end) {
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) {
                    return false;
                }
                if (*depth >= int(kMaxDepth)) {
                    error = "the EBML tree is deeper than this parser walks";
                    return false;
                }
                ++*depth;
                bool ok = true;
                switch (id) {
                    case kIdEbmlHeader:
                        ok = read_ebml_header(payload, payload + esize);
                        break;
                    case kIdSegment:
                        *have_segment = true;
                        ok = walk(payload, payload + esize);
                        break;
                    case kIdInfo:
                        ok = read_info(payload, payload + esize);
                        break;
                    case kIdTracks:
                        ok = read_tracks(payload, payload + esize);
                        break;
                    case kIdCluster:
                        ok = read_cluster(payload, payload + esize);
                        break;
                    case kIdVoid:
                    case kIdCrc32:
                        break;                     // skipped, size-bounded
                    default:
                        break;                     // unknown elements: skipped
                }
                --*depth;
                if (!ok) return false;
                pos = payload + esize;
            }
            return true;
        }

        bool read_ebml_header(std::size_t pos, std::size_t end) {
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                if (id == kIdVoid || id == kIdCrc32) { pos = payload + esize; continue; }
                if (unknown) {
                    error = "the EBML header carries an unknown-size element";
                    return false;
                }
                if (id == 0x4282) {                       // DocType
                    file->doc_type = read_string(data + payload, esize);
                    *have_ebml_header = true;
                } else if (id == 0x4287) {                // DocTypeVersion
                    file->doc_type_version = uint32_t(read_uint(data + payload, esize));
                }
                pos = payload + esize;
            }
            return true;
        }

        bool read_info(std::size_t pos, std::size_t end) {
            *have_info = true;
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                if (id == kIdTimecodeScale) {
                    file->timecode_scale_ns = read_uint(data + payload, esize);
                    if (file->timecode_scale_ns == 0) {
                        error = "the timecode scale is zero";
                        return false;
                    }
                } else if (id == kIdDuration) {
                    file->duration_ns = read_float(data + payload, esize) *
                                        double(file->timecode_scale_ns);
                }
                pos = payload + esize;
            }
            return true;
        }

        bool read_tracks(std::size_t pos, std::size_t end) {
            *have_tracks = true;
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                if (id == kIdTrackEntry) {
                    if (file->tracks.size() >= kMaxTracks) {
                        error = "the file holds more tracks than this parser reads";
                        return false;
                    }
                    if (!read_track_entry(payload, payload + esize)) return false;
                }
                pos = payload + esize;
            }
            return true;
        }

        bool read_track_entry(std::size_t pos, std::size_t end) {
            WebmContainer::Track track;
            bool have_number = false, have_type = false;
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                switch (id) {
                    case kIdTrackNumber:
                        track.number = read_uint(data + payload, esize);
                        have_number = true;
                        break;
                    case kIdTrackType: {
                        const uint64_t type = read_uint(data + payload, esize);
                        track.is_video = type == 1;
                        track.is_audio = type == 2;
                        have_type = type == 1 || type == 2;
                        if (!have_type && type != 0) {
                            // A track of another kind: located, not read.
                            have_type = true;
                        }
                        break;
                    }
                    case kIdCodecId:
                        track.codec_id = read_string(data + payload, esize);
                        break;
                    case kIdAudio:
                        if (!read_audio(payload, payload + esize, track)) return false;
                        break;
                    case kIdVideo:
                        if (!read_video(payload, payload + esize, track)) return false;
                        break;
                    default:
                        break;
                }
                pos = payload + esize;
            }
            if (!have_number) {
                error = "a track entry names no track number";
                return false;
            }
            if (!have_type) {
                error = "a track entry names no track type";
                return false;
            }
            for (const auto& existing : file->tracks) {
                if (existing.number == track.number) {
                    error = "two track entries claim one track number";
                    return false;
                }
            }
            file->tracks.push_back(track);
            return true;
        }

        bool read_audio(std::size_t pos, std::size_t end, WebmContainer::Track& track) {
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                if (id == kIdSamplingFrequency) {
                    track.sampling_frequency = read_float(data + payload, esize);
                    if (track.sampling_frequency <= 0) {
                        error = "an audio track names a sampling frequency that is not one";
                        return false;
                    }
                } else if (id == kIdChannels) {
                    track.channels = uint32_t(read_uint(data + payload, esize));
                    if (track.channels == 0 || track.channels > 64) {
                        error = "an audio track names a channel count this parser does not read";
                        return false;
                    }
                }
                pos = payload + esize;
            }
            return true;
        }

        bool read_video(std::size_t pos, std::size_t end, WebmContainer::Track& track) {
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                if (id == kIdPixelWidth) {
                    track.pixel_width = uint32_t(read_uint(data + payload, esize));
                } else if (id == kIdPixelHeight) {
                    track.pixel_height = uint32_t(read_uint(data + payload, esize));
                }
                pos = payload + esize;
            }
            if (track.pixel_width == 0 || track.pixel_height == 0) {
                error = "a video track names no pixel size";
                return false;
            }
            return true;
        }

        bool read_cluster(std::size_t pos, std::size_t end) {
            // The cluster's own timecode comes first in honest files; read
            // the whole cluster, keeping the latest Timecode seen before
            // each block, which is what the specification orders.
            bool have_timecode = false;
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                if (id == kIdClusterTimecode) {
                    *cluster_ticks = read_uint(data + payload, esize);
                    have_timecode = true;
                } else if (id == kIdSimpleBlock) {
                    if (!have_timecode) {
                        error = "a cluster's blocks run ahead of its own timecode";
                        return false;
                    }
                    if (!read_block_payload(data, payload, esize, *cluster_ticks,
                                            file->timecode_scale_ns, true, *file, error)) {
                        return false;
                    }
                } else if (id == kIdBlockGroup) {
                    if (!have_timecode) {
                        error = "a cluster's blocks run ahead of its own timecode";
                        return false;
                    }
                    if (!read_block_group(payload, payload + esize)) return false;
                }
                pos = payload + esize;
            }
            return true;
        }

        bool read_block_group(std::size_t pos, std::size_t end) {
            while (pos < end) {
                uint32_t id = 0;
                std::size_t payload = 0, esize = 0;
                bool unknown = false;
                if (!read_element(data, pos, end, id, payload, esize, unknown, error)) return false;
                if (id == kIdBlock) {
                    // A BlockGroup's Block carries no keyframe flag of its
                    // own; the group's ReferenceBlock says what refers.
                    if (!read_block_payload(data, payload, esize, *cluster_ticks,
                                            file->timecode_scale_ns, false, *file, error)) {
                        return false;
                    }
                }
                pos = payload + esize;
            }
            return true;
        }
    };

    Walker walker{data, size, &file, &have_ebml_header, &have_segment,
                  &have_info, &have_tracks, &cluster_ticks, &depth, {}};
    if (!walker.walk(0, size)) {
        file.error = walker.error;
        file.status = !have_ebml_header ? Status::NotWebm : Status::Malformed;
        return file;
    }

    if (!have_ebml_header) {
        file.status = Status::NotWebm;
        file.error = "the bytes open with no EBML header";
        return file;
    }
    if (file.doc_type != "webm") {
        file.status = Status::NotWebm;
        file.error = "the document's DocType is '" + file.doc_type + "', which is not WebM";
        return file;
    }
    if (!have_segment) {
        file.status = Status::NotWebm;
        file.error = "the document carries no Segment, so no tracks or frames exist";
        return file;
    }
    if (!have_tracks) {
        file.status = Status::Malformed;
        file.error = "the Segment carries no Tracks, so no track is named";
        return file;
    }
    if (file.tracks.empty()) {
        file.status = Status::Malformed;
        file.error = "the Tracks hold no track entry";
        return file;
    }
    // Every frame must name a track the Tracks declared.
    for (const auto& f : file.frames) {
        if (file.track_by_number(f.track_number) == nullptr) {
            file.status = Status::Malformed;
            file.error = "a block names track " + std::to_string(f.track_number) +
                         ", which no track entry declares";
            return file;
        }
    }
    for (auto& t : file.tracks) {
        t.frame_count = 0;
        for (const auto& f : file.frames) {
            if (f.track_number == t.number) ++t.frame_count;
        }
    }
    file.status = Status::Ok;
    return file;
}

} // namespace litebird
