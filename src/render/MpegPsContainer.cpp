#include "litebird/render/MpegPsContainer.hpp"

#include <map>
#include <utility>

namespace litebird {
namespace {

/// Reads MSB-first fields out of a header slice. Every read in this
/// parser is bounds-checked against the slice it was handed, which the
/// callers size to the header they are reading.
struct BitReader {
    const uint8_t* data = nullptr;
    std::size_t size = 0;
    std::size_t bitpos = 0;

    bool read(unsigned count, uint32_t& out) {
        if (bitpos + count > size * 8) return false;
        out = 0;
        for (unsigned i = 0; i < count; ++i) {
            const std::size_t at = bitpos + i;
            out = (out << 1) | ((data[at / 8] >> (7 - (at % 8))) & 1u);
        }
        bitpos += count;
        return true;
    }
    bool marker() {
        uint32_t bit = 0;
        return read(1, bit) && bit == 1;
    }
};

uint16_t be16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<unsigned>(p[0]) << 8) | p[1]);
}

/// Decodes one five-byte PTS/DTS stamp (ISO/IEC 13818-1 §2.4.3.6): the
/// 33-bit value in 90 kHz units, between the four marker bits.
bool decode_stamp(const uint8_t* p, uint64_t& out) {
    const unsigned prefix = p[0] >> 4;
    if (prefix == 0 || prefix > 3) return false;
    if ((p[0] & 0x01) == 0 || (p[2] & 0x01) == 0 || (p[4] & 0x01) == 0) return false;
    out = (static_cast<uint64_t>((p[0] >> 1) & 0x07) << 30) |
          (static_cast<uint64_t>(p[1]) << 22) |
          (static_cast<uint64_t>((p[2] >> 1) & 0x7F) << 15) |
          (static_cast<uint64_t>(p[3]) << 7) |
          static_cast<uint64_t>((p[4] >> 1) & 0x7F);
    return true;
}

std::string hex2(uint8_t value) {
    const char* hex = "0123456789ABCDEF";
    std::string out;
    out += hex[(value >> 4) & 0x0F];
    out += hex[value & 0x0F];
    return out;
}

/// A start code that opens a top-level item of the multiplex (a PES
/// packet, a system header, the program stream map, padding, private
/// stream 2, or the program end code), as opposed to a pack header or
/// a start code inside coded payload.
bool is_top_level_start_code(uint8_t code) {
    return code == 0xB9 || code == 0xBB || code == 0xBC || code == 0xBD || code == 0xBE ||
           code == 0xBF || code == 0xFD || (code >= 0xC0 && code <= 0xEF);
}

/// The name and kind a PSM stream_type carries. Nullptr for a type the
/// table does not name here, whose number is kept in the track name.
const char* codec_name_for(uint8_t stream_type, MpegPsContainer::TrackKind& kind) {
    kind = MpegPsContainer::TrackKind::Data;
    switch (stream_type) {
        case 0x01: kind = MpegPsContainer::TrackKind::Video; return "MPEG-1 video";
        case 0x02: kind = MpegPsContainer::TrackKind::Video; return "MPEG-2 video";
        case 0x03: kind = MpegPsContainer::TrackKind::Audio; return "MPEG-1 audio";
        case 0x04: kind = MpegPsContainer::TrackKind::Audio; return "MPEG-2 audio";
        case 0x05: return "private sections";
        case 0x06: return "private PES data";
        case 0x0F: kind = MpegPsContainer::TrackKind::Audio; return "AAC audio (ADTS)";
        case 0x10: kind = MpegPsContainer::TrackKind::Video; return "MPEG-4 Part 2 video";
        case 0x11: kind = MpegPsContainer::TrackKind::Audio; return "AAC audio (LATM)";
        case 0x1B: kind = MpegPsContainer::TrackKind::Video; return "H.264 video";
        case 0x24: kind = MpegPsContainer::TrackKind::Video; return "HEVC video";
        case 0x81: kind = MpegPsContainer::TrackKind::Audio; return "AC-3 audio";
        default: return nullptr;
    }
}

} // namespace

bool MpegPsContainer::looks_like_mpegps(const uint8_t* data, std::size_t size) {
    if (size < 5) return false;
    if (data[0] != 0x00 || data[1] != 0x00 || data[2] != 0x01 || data[3] != 0xBA) return false;
    return (data[4] & 0xC0) == 0x40 || (data[4] & 0xF0) == 0x20;
}

MpegPsContainer::File MpegPsContainer::parse(const uint8_t* data, std::size_t size) {
    File file;
    if (!looks_like_mpegps(data, size)) {
        file.status = Status::NotMpegPs;
        file.error = "the bytes do not open with a pack header start code";
        return file;
    }

    auto fail = [&](Status status, std::string error) {
        file.status = status;
        file.error = std::move(error);
        return file;
    };
    // Buffer bounds a system header has told, by stream id, held until
    // (or applied at once to) the track that id names.
    std::map<uint8_t, std::pair<unsigned, uint32_t>> buffer_bounds;

    auto find_track = [&](uint8_t stream_id) -> Track* {
        for (auto& track : file.tracks) {
            if (track.stream_id == stream_id) return &track;
        }
        return nullptr;
    };
    auto add_track = [&](uint8_t stream_id) -> Track* {
        file.tracks.push_back(Track());
        Track* track = &file.tracks.back();
        track->stream_id = stream_id;
        if (stream_id >= 0xE0 && stream_id <= 0xEF) {
            track->kind = TrackKind::Video;
            track->codec_name = "video stream";
        } else if (stream_id >= 0xC0 && stream_id <= 0xDF) {
            track->kind = TrackKind::Audio;
            track->codec_name = "audio stream";
        } else if (stream_id == 0xBD) {
            track->codec_name = "private stream 1";
        } else {
            track->codec_name = "data stream";
        }
        auto bound = buffer_bounds.find(stream_id);
        if (bound != buffer_bounds.end()) {
            track->has_buffer_bound = true;
            track->buffer_bound_scale = bound->second.first;
            track->buffer_size_bound = bound->second.second;
        }
        return track;
    };
    auto track_for = [&](uint8_t stream_id) -> Track* {
        Track* track = find_track(stream_id);
        return track != nullptr ? track : add_track(stream_id);
    };

    // Parses one pack header at `at`, records it in the census and
    // returns its total size including stuffing. Shared by the main
    // loop and by an unbounded PES packet, whose payload continues
    // across the pack headers inside its span.
    std::string pack_error;
    auto read_pack_header = [&](std::size_t at, std::size_t& header_size) -> bool {
        pack_error.clear();
        auto pack_fail = [&](const std::string& message) {
            pack_error = message;
            return false;
        };
        if (size - at < 5) {
            return pack_fail("a pack header at offset " + std::to_string(at) + " is truncated");
        }
        const uint8_t discriminator = data[at + 4];
        const bool is_mpeg2 = (discriminator & 0xC0) == 0x40;
        if (!is_mpeg2 && (discriminator & 0xF0) != 0x20) {
            return pack_fail("the pack header at offset " + std::to_string(at) +
                             " opens with neither an MPEG-2 nor an MPEG-1 identifier");
        }
        const std::size_t fixed_size = is_mpeg2 ? 14 : 12;
        if (size - at < fixed_size) {
            return pack_fail("a pack header at offset " + std::to_string(at) + " is truncated");
        }
        BitReader bits{data + at + 4, fixed_size - 4, 0};
        uint32_t field = 0;
        uint32_t scr_top = 0, scr_mid = 0, scr_low = 0, mux_rate = 0;
        auto bad_marker = [&]() {
            return pack_fail("a pack header marker bit is not set at offset " + std::to_string(at));
        };
        if (is_mpeg2) {
            if (!bits.read(2, field) || !bits.read(3, scr_top) || !bits.marker() ||
                !bits.read(15, scr_mid) || !bits.marker() || !bits.read(15, scr_low) ||
                !bits.marker() || !bits.read(9, field) || !bits.marker() ||
                !bits.read(22, mux_rate) || !bits.marker() || !bits.marker() ||
                !bits.read(5, field)) {
                return bad_marker();
            }
        } else {
            if (!bits.read(4, field) || !bits.read(3, scr_top) || !bits.marker() ||
                !bits.read(15, scr_mid) || !bits.marker() || !bits.read(15, scr_low) ||
                !bits.marker() || !bits.marker() || !bits.read(22, mux_rate) ||
                !bits.marker()) {
                return bad_marker();
            }
        }
        header_size = fixed_size;
        if (is_mpeg2) {
            uint32_t stuffing = 0;
            if (!bits.read(3, stuffing)) return bad_marker();
            header_size += stuffing;
            if (at + header_size > size) {
                return pack_fail("a pack header and its stuffing at offset " + std::to_string(at) +
                                 " run past the file");
            }
        }
        const uint64_t scr = (static_cast<uint64_t>(scr_top) << 30) |
                             (static_cast<uint64_t>(scr_mid) << 15) | scr_low;
        if (file.pack_count == 0) {
            file.has_first_scr = true;
            file.first_scr = scr;
            file.mux_rate = mux_rate;
        }
        file.last_scr = scr;
        ++file.pack_count;
        if (is_mpeg2) {
            ++file.pack_count_mpeg2;
        } else {
            ++file.pack_count_mpeg1;
        }
        return true;
    };

    std::size_t pos = 0;
    while (pos < size) {
        if (size - pos < 4) {
            return fail(Status::Malformed,
                        "a start code is truncated at offset " + std::to_string(pos));
        }
        if (data[pos] != 0x00 || data[pos + 1] != 0x00 || data[pos + 2] != 0x01) {
            return fail(Status::Malformed,
                        "expected a start code at offset " + std::to_string(pos));
        }
        const uint8_t code = data[pos + 3];

        if (code == 0xBA) {
            std::size_t header_size = 0;
            if (!read_pack_header(pos, header_size)) {
                return fail(Status::Malformed, pack_error);
            }
            pos += header_size;
            continue;
        }

        if (code == 0xBB) {
            if (size - pos < 6) {
                return fail(Status::Malformed,
                            "a system header at offset " + std::to_string(pos) + " is truncated");
            }
            const std::size_t header_length = be16(data + pos + 4);
            const std::size_t total = 6 + header_length;
            if (pos + total > size) {
                return fail(Status::Malformed,
                            "a system header at offset " + std::to_string(pos) + " runs past the file");
            }
            if (header_length < 6) {
                return fail(Status::Malformed,
                            "a system header at offset " + std::to_string(pos) +
                                " is shorter than its fixed part");
            }
            if ((header_length - 6) % 3 != 0) {
                return fail(Status::Malformed,
                            "a system header at offset " + std::to_string(pos) +
                                " does not hold a whole number of stream entries");
            }
            BitReader bits{data + pos + 6, header_length, 0};
            uint32_t rate_bound = 0, audio_bound = 0, video_bound = 0, ignored = 0;
            if (!bits.marker() || !bits.read(22, rate_bound) || !bits.marker() ||
                !bits.read(6, audio_bound) || !bits.read(1, ignored) || !bits.read(1, ignored) ||
                !bits.read(1, ignored) || !bits.read(1, ignored) || !bits.marker() ||
                !bits.read(5, video_bound) || !bits.read(1, ignored) || !bits.read(7, ignored)) {
                return fail(Status::Malformed,
                            "a system header marker bit is not set at offset " +
                                std::to_string(pos));
            }
            file.system_rate_bound = rate_bound;
            file.audio_bound = audio_bound;
            file.video_bound = video_bound;
            ++file.system_header_count;
            while (bits.bitpos < header_length * 8) {
                uint32_t stream_id = 0, entry_flags = 0, scale = 0, bound = 0;
                if (!bits.read(8, stream_id) || !bits.read(2, entry_flags) ||
                    !bits.read(1, scale) || !bits.read(13, bound)) {
                    return fail(Status::Malformed,
                                "a system header stream entry at offset " + std::to_string(pos) +
                                    " runs past the header");
                }
                if (entry_flags != 3) {
                    return fail(Status::Malformed,
                                "a system header stream entry at offset " + std::to_string(pos) +
                                    " does not open with '11'");
                }
                const auto entry_id = static_cast<uint8_t>(stream_id);
                buffer_bounds[entry_id] = {scale, bound};
                if (Track* track = find_track(entry_id)) {
                    track->has_buffer_bound = true;
                    track->buffer_bound_scale = scale;
                    track->buffer_size_bound = bound;
                }
            }
            pos += total;
            continue;
        }

        if (code == 0xBC) {
            if (size - pos < 6) {
                return fail(Status::Malformed,
                            "a program stream map at offset " + std::to_string(pos) + " is truncated");
            }
            const std::size_t map_length = be16(data + pos + 4);
            const std::size_t total = 6 + map_length;
            if (pos + total > size) {
                return fail(Status::Malformed,
                            "a program stream map at offset " + std::to_string(pos) +
                                " runs past the file");
            }
            if (map_length < 10) {
                return fail(Status::Malformed,
                            "a program stream map at offset " + std::to_string(pos) +
                                " is shorter than its fixed part and CRC");
            }
            const bool current = (data[pos + 6] & 0x80) != 0;
            const int version = data[pos + 6] & 0x1F;
            if ((data[pos + 7] & 0x01) == 0) {
                return fail(Status::Malformed,
                            "a program stream map marker bit is not set at offset " +
                                std::to_string(pos));
            }
            const std::size_t info_length = be16(data + pos + 8);
            if (info_length > map_length - 10) {
                return fail(Status::Malformed,
                            "a program stream map's descriptors at offset " + std::to_string(pos) +
                                " run past the map");
            }
            const std::size_t entries_begin = pos + 10 + info_length + 2;
            const std::size_t entries_end = pos + total - 4; // the CRC is read past, not checked
            if (entries_begin > entries_end) {
                return fail(Status::Malformed,
                            "a program stream map's descriptors at offset " + std::to_string(pos) +
                                " run past the map");
            }
            std::size_t at = entries_begin;
            while (at < entries_end) {
                if (entries_end - at < 4) {
                    return fail(Status::Malformed,
                                "a program stream map entry at offset " + std::to_string(pos) +
                                    " runs past the map");
                }
                const uint8_t stream_type = data[at];
                const uint8_t stream_id = data[at + 1];
                const std::size_t es_info_length = be16(data + at + 2);
                at += 4;
                if (es_info_length > entries_end - at) {
                    return fail(Status::Malformed,
                                "a program stream map entry at offset " + std::to_string(pos) +
                                    " runs past the map");
                }
                at += es_info_length;
                if (current) {
                    Track* track = track_for(stream_id);
                    TrackKind kind;
                    const char* known_name = codec_name_for(stream_type, kind);
                    track->kind = kind;
                    track->codec_name = known_name != nullptr
                                            ? known_name
                                            : "unknown stream type 0x" + hex2(stream_type);
                }
            }
            if (current) {
                file.has_psm = true;
                file.psm_version = version;
            }
            pos += total;
            continue;
        }

        if (code == 0xBE || code == 0xBF) {
            if (size - pos < 6) {
                return fail(Status::Malformed,
                            "a packet at offset " + std::to_string(pos) + " is truncated");
            }
            const std::size_t length = be16(data + pos + 4);
            const std::size_t total = 6 + length;
            if (pos + total > size) {
                return fail(Status::Malformed,
                            "a packet at offset " + std::to_string(pos) + " runs past the file");
            }
            if (code == 0xBE) file.padding_bytes += length;
            pos += total;
            continue;
        }

        if (code == 0xB9) {
            pos += 4;
            continue;
        }

        const bool is_pes = (code >= 0xC0 && code <= 0xDF) || (code >= 0xE0 && code <= 0xEF) ||
                            code == 0xBD || code == 0xFD;
        if (!is_pes) {
            return fail(Status::Malformed,
                        "unexpected start code 0x" + hex2(code) + " at offset " +
                            std::to_string(pos));
        }
        if (size - pos < 6) {
            return fail(Status::Malformed,
                        "a PES packet at offset " + std::to_string(pos) + " is truncated");
        }
        const std::size_t pes_length = be16(data + pos + 4);
        const bool unbounded = pes_length == 0;
        std::size_t end = size;
        if (!unbounded) {
            const std::size_t total = 6 + pes_length;
            if (pos + total > size) {
                return fail(Status::Malformed,
                            "a PES packet on stream 0x" + hex2(code) + " at offset " +
                                std::to_string(pos) + " runs past the file");
            }
            end = pos + total;
        }
        std::size_t p = pos + 6;
        while (p < end && data[p] == 0xFF) ++p; // MPEG-1 PES stuffing bytes
        if (p >= end) {
            return fail(Status::Malformed,
                        "a PES header on stream 0x" + hex2(code) + " at offset " +
                            std::to_string(pos) + " is all stuffing bytes");
        }
        Sample sample;
        sample.offset = pos;
        sample.stream_id = code;
        uint8_t header_byte = data[p];
        std::size_t payload_begin = end;
        if ((header_byte & 0xC0) == 0x80) {
            // The MPEG-2 PES header.
            if (end - p < 3) {
                return fail(Status::Malformed,
                            "a PES header on stream 0x" + hex2(code) + " at offset " +
                                std::to_string(pos) + " is truncated");
            }
            const uint8_t flags = data[p + 1];
            const std::size_t header_data_length = data[p + 2];
            const std::size_t header_end = p + 3 + header_data_length;
            if (header_end > end) {
                return fail(Status::Malformed,
                            "a PES header on stream 0x" + hex2(code) + " at offset " +
                                std::to_string(pos) + " runs past its PES packet");
            }
            if ((flags & 0x80) != 0) {
                if (header_data_length < 5) {
                    return fail(Status::Malformed,
                                "a PES header on stream 0x" + hex2(code) + " at offset " +
                                    std::to_string(pos) + " flags a PTS its header cannot hold");
                }
                if (!decode_stamp(data + p + 3, sample.pts)) {
                    return fail(Status::Malformed,
                                "a PTS stamp on stream 0x" + hex2(code) + " is not a stamp");
                }
                sample.has_pts = true;
                if ((flags & 0x40) != 0) {
                    if (header_data_length < 10) {
                        return fail(Status::Malformed,
                                    "a PES header on stream 0x" + hex2(code) + " at offset " +
                                        std::to_string(pos) +
                                        " flags a DTS its header cannot hold");
                    }
                    if (!decode_stamp(data + p + 8, sample.dts)) {
                        return fail(Status::Malformed,
                                    "a DTS stamp on stream 0x" + hex2(code) + " is not a stamp");
                    }
                    sample.has_dts = true;
                }
            }
            payload_begin = header_end;
        } else {
            // The MPEG-1 PES header: an optional buffer field, then a
            // PTS/DTS stamp or the 0x0F terminator byte.
            if ((header_byte & 0xC0) == 0x40) {
                if (end - p < 2) {
                    return fail(Status::Malformed,
                                "a PES header on stream 0x" + hex2(code) + " at offset " +
                                    std::to_string(pos) + " is truncated");
                }
                p += 2;
                if (p >= end) {
                    return fail(Status::Malformed,
                                "a PES header on stream 0x" + hex2(code) + " at offset " +
                                    std::to_string(pos) + " ends inside its buffer field");
                }
                header_byte = data[p];
            }
            if ((header_byte & 0xE0) == 0x20) {
                if (end - p < 5) {
                    return fail(Status::Malformed,
                                "a PES header on stream 0x" + hex2(code) + " at offset " +
                                    std::to_string(pos) + " is truncated");
                }
                if (!decode_stamp(data + p, sample.pts)) {
                    return fail(Status::Malformed,
                                "a PTS stamp on stream 0x" + hex2(code) + " is not a stamp");
                }
                sample.has_pts = true;
                p += 5;
                if ((header_byte & 0x10) != 0) {
                    if (end - p < 5) {
                        return fail(Status::Malformed,
                                    "a PES header on stream 0x" + hex2(code) + " at offset " +
                                        std::to_string(pos) + " is truncated");
                    }
                    if (!decode_stamp(data + p, sample.dts)) {
                        return fail(Status::Malformed,
                                    "a DTS stamp on stream 0x" + hex2(code) + " is not a stamp");
                    }
                    sample.has_dts = true;
                    p += 5;
                }
            } else if (header_byte == 0x0F) {
                ++p;
            } else {
                return fail(Status::Malformed,
                            "a PES header on stream 0x" + hex2(code) + " at offset " +
                                std::to_string(pos) + " does not open with a recognised header byte");
            }
            payload_begin = p;
        }
        if (!unbounded) {
            sample.pes_size = static_cast<uint32_t>(end - pos);
            sample.payload_size = static_cast<uint32_t>(end - payload_begin);
            track_for(code)->samples.push_back(sample);
            pos = end;
        } else {
            // The payload continues across pack headers: each segment
            // runs to the next pack header whose identifier byte opens
            // a pack, and after that pack header the payload goes on
            // unless a new top-level item opens there, which ends
            // this PES packet at that pack header.
            std::size_t payload_total = 0;
            std::size_t cursor = payload_begin;
            std::size_t pes_end = size;
            for (;;) {
                std::size_t pack_at = size;
                for (std::size_t i = cursor; i + 4 <= size; ++i) {
                    if (data[i] == 0x00 && data[i + 1] == 0x00 && data[i + 2] == 0x01 &&
                        data[i + 3] == 0xBA) {
                        if (i + 4 >= size) {
                            pack_at = i;
                            break;
                        }
                        const uint8_t next = data[i + 4];
                        if ((next & 0xC0) == 0x40 || (next & 0xF0) == 0x20) {
                            pack_at = i;
                            break;
                        }
                    }
                }
                if (pack_at == size) {
                    payload_total += size - cursor;
                    pes_end = size;
                    cursor = size;
                    break;
                }
                payload_total += pack_at - cursor;
                std::size_t pack_size = 0;
                if (!read_pack_header(pack_at, pack_size)) {
                    return fail(Status::Malformed, pack_error);
                }
                const std::size_t after = pack_at + pack_size;
                if (after >= size) {
                    pes_end = pack_at;
                    cursor = after;
                    break;
                }
                if (after + 3 < size && data[after] == 0x00 && data[after + 1] == 0x00 &&
                    data[after + 2] == 0x01 && is_top_level_start_code(data[after + 3])) {
                    pes_end = pack_at;
                    cursor = after;
                    break;
                }
                cursor = after;
            }
            sample.unbounded = true;
            sample.pes_size = static_cast<uint32_t>(pes_end - pos);
            sample.payload_size = static_cast<uint32_t>(payload_total);
            track_for(code)->samples.push_back(sample);
            pos = cursor;
        }
    }

    file.status = Status::Ok;
    file.error.clear();
    return file;
}

} // namespace litebird
