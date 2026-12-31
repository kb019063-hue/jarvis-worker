#include "litebird/render/MpegTsContainer.hpp"

#include <map>
#include <utility>

namespace litebird {
namespace {

constexpr std::size_t kPacketSize = 188;
constexpr std::size_t kMaxProgrammes = 4096;
constexpr std::size_t kMaxTracksPerProgramme = 4096;

/// The MPEG CRC-32 (ISO/IEC 13818-1 §2.4.4): polynomial 0x04C11DB7,
/// initial value all ones, no reflection, no final XOR. The check value
/// for the ASCII string "123456789" is 0x0376E6E7.
uint32_t crc32_mpeg(const uint8_t* data, std::size_t size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= static_cast<uint32_t>(data[i]) << 24;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : crc << 1;
        }
    }
    return crc;
}

uint16_t be16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<unsigned>(p[0]) << 8) | p[1]);
}

/// The descriptor a PAT/PMT entry's PID field carries: five reserved
/// bits over the thirteen PID bits.
uint16_t pid13(const uint8_t* p) {
    return static_cast<uint16_t>(((p[0] & 0x1F) << 8) | p[1]);
}

const char* codec_name_for(uint8_t stream_type, MpegTsContainer::TrackKind& kind) {
    kind = MpegTsContainer::TrackKind::Data;
    switch (stream_type) {
        case 0x01: kind = MpegTsContainer::TrackKind::Video; return "MPEG-1 video";
        case 0x02: kind = MpegTsContainer::TrackKind::Video; return "MPEG-2 video";
        case 0x03: kind = MpegTsContainer::TrackKind::Audio; return "MPEG-1 audio";
        case 0x04: kind = MpegTsContainer::TrackKind::Audio; return "MPEG-2 audio";
        case 0x05: return "private sections";
        case 0x06: return "private PES data";
        case 0x0F: kind = MpegTsContainer::TrackKind::Audio; return "AAC audio (ADTS)";
        case 0x10: kind = MpegTsContainer::TrackKind::Video; return "MPEG-4 Part 2 video";
        case 0x11: kind = MpegTsContainer::TrackKind::Audio; return "AAC audio (LATM)";
        case 0x1B: kind = MpegTsContainer::TrackKind::Video; return "H.264 video";
        case 0x24: kind = MpegTsContainer::TrackKind::Video; return "HEVC video";
        default: return nullptr;
    }
}

std::string unknown_stream_type_name(uint8_t stream_type) {
    const char* hex = "0123456789ABCDEF";
    std::string name = "unknown stream type 0x";
    name += hex[(stream_type >> 4) & 0x0F];
    name += hex[stream_type & 0x0F];
    return name;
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

/// A PES packet being reassembled on one elementary PID.
struct CurrentSample {
    std::size_t programme_index = 0;
    std::size_t track_index = 0;
    MpegTsContainer::Sample sample;
};

} // namespace

bool MpegTsContainer::looks_like_mpegts(const uint8_t* data, std::size_t size) {
    if (size < kPacketSize || data[0] != 0x47) return false;
    if (size >= 2 * kPacketSize && data[kPacketSize] != 0x47) return false;
    if (size >= 3 * kPacketSize && data[2 * kPacketSize] != 0x47) return false;
    return true;
}

MpegTsContainer::File MpegTsContainer::parse(const uint8_t* data, std::size_t size) {
    File file;
    if (!looks_like_mpegts(data, size)) {
        file.status = Status::NotMpegTs;
        file.error = "the bytes open with no TS sync byte at the head of their packets";
        return file;
    }
    if (size % kPacketSize != 0) {
        file.status = Status::Malformed;
        file.error = "the last TS packet is truncated: the file is not a whole number of 188-byte packets";
        return file;
    }
    file.packet_count = size / kPacketSize;

    auto fail = [&](Status status, std::string error) {
        file.status = status;
        file.error = std::move(error);
        return file;
    };
    auto programme_by_number = [&](uint16_t number) -> Programme* {
        for (auto& programme : file.programmes) {
            if (programme.program_number == number) return &programme;
        }
        return nullptr;
    };

    bool seen_pat = false;
    // Continuity counters: the next counter expected on a PID that
    // carries payload (ISO/IEC 13818-1 §2.4.3.2). Null packets (PID
    // 0x1FFF) carry no counter anyone may hold them to.
    std::map<uint16_t, unsigned> expected_cc;
    // PES reassembly, one current sample per elementary PID.
    std::map<uint16_t, CurrentSample> currents;

    auto finish_sample = [&](uint16_t pid) {
        auto it = currents.find(pid);
        if (it == currents.end()) return;
        if (it->second.programme_index < file.programmes.size()) {
            auto& tracks = file.programmes[it->second.programme_index].tracks;
            if (it->second.track_index < tracks.size()) {
                tracks[it->second.track_index].samples.push_back(it->second.sample);
            }
        }
        currents.erase(it);
    };
    auto find_track = [&](uint16_t pid, std::size_t& programme_index, std::size_t& track_index) {
        for (std::size_t pi = 0; pi < file.programmes.size(); ++pi) {
            auto& tracks = file.programmes[pi].tracks;
            for (std::size_t ti = 0; ti < tracks.size(); ++ti) {
                if (tracks[ti].pid == pid) {
                    programme_index = pi;
                    track_index = ti;
                    return true;
                }
            }
        }
        return false;
    };

    for (std::size_t packet_index = 0; packet_index < file.packet_count; ++packet_index) {
        const std::size_t base = packet_index * kPacketSize;
        const uint8_t* packet = data + base;
        if (packet[0] != 0x47) {
            return fail(Status::Malformed,
                        "sync lost at packet " + std::to_string(packet_index) + " (offset " +
                            std::to_string(base) + " does not hold a sync byte)");
        }
        const bool payload_unit_start = (packet[1] & 0x40) != 0;
        const uint16_t pid = pid13(packet + 1);
        const unsigned scrambling = (packet[3] >> 6) & 0x03;
        const unsigned adaptation_control = (packet[3] >> 4) & 0x03;
        const unsigned continuity = packet[3] & 0x0F;
        if (scrambling != 0) {
            return fail(Status::Unsupported,
                        "packet " + std::to_string(packet_index) + " on PID " +
                            std::to_string(pid) + " is scrambled, which this parser does not read");
        }
        if (adaptation_control == 0) {
            return fail(Status::Malformed,
                        "packet " + std::to_string(packet_index) + " names the reserved adaptation_field_control value");
        }
        std::size_t payload_offset = 4;
        std::size_t payload_size = kPacketSize - 4;
        bool discontinuity = false;
        if (adaptation_control == 2 || adaptation_control == 3) {
            const std::size_t adaptation_length = packet[4];
            if (4 + 1 + adaptation_length > kPacketSize) {
                return fail(Status::Malformed,
                            "the adaptation field of packet " + std::to_string(packet_index) +
                                " runs past the packet");
            }
            if (adaptation_length >= 1) {
                discontinuity = (packet[5] & 0x80) != 0;
            }
            payload_offset = 4 + 1 + adaptation_length;
            payload_size = kPacketSize - payload_offset;
            if (adaptation_control == 2) payload_size = 0;
        }
        if (pid != 0x1FFF) {
            if (discontinuity) {
                expected_cc.erase(pid);
            } else if (payload_size > 0) {
                auto it = expected_cc.find(pid);
                if (it != expected_cc.end() && it->second != continuity) {
                    return fail(Status::Malformed,
                                "the continuity counter jumps on PID " + std::to_string(pid) +
                                    " at packet " + std::to_string(packet_index));
                }
                expected_cc[pid] = (continuity + 1) & 0x0F;
            } else {
                // An adaptation-field-only packet repeats the counter of
                // the payload packet before it.
                auto it = expected_cc.find(pid);
                if (it != expected_cc.end() && it->second != ((continuity + 1) & 0x0F)) {
                    return fail(Status::Malformed,
                                "the continuity counter jumps on PID " + std::to_string(pid) +
                                    " at packet " + std::to_string(packet_index));
                }
            }
        }
        if (payload_size == 0) continue;
        const uint8_t* payload = packet + payload_offset;

        if (pid == 0x0000 && payload_unit_start) {
            const std::size_t pointer = payload[0];
            const std::size_t table = 1 + pointer;
            if (table >= payload_size) {
                return fail(Status::Malformed, "a PAT pointer_field runs past its packet");
            }
            if (table + 3 > payload_size) {
                return fail(Status::Malformed, "a PAT section header runs past its packet");
            }
            if (payload[table] != 0x00) continue; // another table on PID 0, not ours
            const std::size_t section_length = ((payload[table + 1] & 0x0F) << 8) | payload[table + 2];
            const std::size_t end = table + 3 + section_length;
            if (section_length < 9) {
                return fail(Status::Malformed, "a PAT section is shorter than its own header and CRC");
            }
            if (end > payload_size) {
                return fail(Status::Unsupported,
                            "a PAT section spans TS packets, which this parser does not read");
            }
            const uint32_t stored_crc = (static_cast<uint32_t>(payload[end - 4]) << 24) |
                                        (static_cast<uint32_t>(payload[end - 3]) << 16) |
                                        (static_cast<uint32_t>(payload[end - 2]) << 8) |
                                        static_cast<uint32_t>(payload[end - 1]);
            if (crc32_mpeg(payload + table, section_length - 1) != stored_crc) {
                return fail(Status::Malformed, "a PAT section's CRC32 does not match its bytes");
            }
            seen_pat = true;
            for (std::size_t at = table + 8; at + 4 <= end - 4; at += 4) {
                const uint16_t program_number = be16(payload + at);
                const uint16_t pmt_pid = pid13(payload + at + 2);
                if (program_number == 0) continue; // the network PID entry, not a programme
                Programme* programme = programme_by_number(program_number);
                if (programme == nullptr) {
                    if (file.programmes.size() >= kMaxProgrammes) {
                        return fail(Status::Unsupported,
                                    "the stream names more programmes than this parser reads");
                    }
                    file.programmes.push_back(Programme());
                    programme = &file.programmes.back();
                    programme->program_number = program_number;
                }
                programme->pmt_pid = pmt_pid;
            }
            continue;
        }

        // A PMT is the packet on a PID some PAT entry named.
        bool is_pmt_pid = false;
        for (const auto& programme : file.programmes) {
            if (pid == programme.pmt_pid) {
                is_pmt_pid = true;
                break;
            }
        }
        if (is_pmt_pid && payload_unit_start) {
            const std::size_t pointer = payload[0];
            const std::size_t table = 1 + pointer;
            if (table >= payload_size) {
                return fail(Status::Malformed, "a PMT pointer_field runs past its packet");
            }
            if (table + 3 > payload_size) {
                return fail(Status::Malformed, "a PMT section header runs past its packet");
            }
            if (payload[table] != 0x02) continue; // not a PMT section
            const std::size_t section_length = ((payload[table + 1] & 0x0F) << 8) | payload[table + 2];
            const std::size_t end = table + 3 + section_length;
            if (section_length < 13) {
                return fail(Status::Malformed, "a PMT section is shorter than its own fixed part and CRC");
            }
            if (end > payload_size) {
                return fail(Status::Unsupported,
                            "a PMT section spans TS packets, which this parser does not read");
            }
            const uint32_t stored_crc = (static_cast<uint32_t>(payload[end - 4]) << 24) |
                                        (static_cast<uint32_t>(payload[end - 3]) << 16) |
                                        (static_cast<uint32_t>(payload[end - 2]) << 8) |
                                        static_cast<uint32_t>(payload[end - 1]);
            if (crc32_mpeg(payload + table, section_length - 1) != stored_crc) {
                return fail(Status::Malformed, "a PMT section's CRC32 does not match its bytes");
            }
            const uint16_t program_number = be16(payload + table + 3);
            Programme* programme = programme_by_number(program_number);
            if (programme == nullptr) {
                if (file.programmes.size() >= kMaxProgrammes) {
                    return fail(Status::Unsupported,
                                "the stream names more programmes than this parser reads");
                }
                file.programmes.push_back(Programme());
                programme = &file.programmes.back();
                programme->program_number = program_number;
                programme->pmt_pid = pid;
            }
            programme->pcr_pid = pid13(payload + table + 8);
            const std::size_t program_info_length =
                ((payload[table + 10] & 0x0F) << 8) | payload[table + 11];
            std::size_t at = table + 12 + program_info_length;
            const std::size_t entries_end = end - 4;
            if (at > entries_end) {
                return fail(Status::Malformed, "a PMT's program descriptors run past its section");
            }
            while (at < entries_end) {
                if (at + 5 > entries_end) {
                    return fail(Status::Malformed, "a PMT elementary-stream entry runs past its section");
                }
                const uint8_t stream_type = payload[at];
                const uint16_t elementary_pid = pid13(payload + at + 1);
                const std::size_t es_info_length =
                    ((payload[at + 3] & 0x0F) << 8) | payload[at + 4];
                at += 5;
                if (at + es_info_length > entries_end) {
                    return fail(Status::Malformed, "a PMT elementary-stream entry runs past its section");
                }
                at += es_info_length;
                TrackKind kind;
                const char* known_name = codec_name_for(stream_type, kind);
                // A repeated PMT updates its track in place and keeps
                // the samples that PID has already been handed.
                Track* track = nullptr;
                for (auto& existing : programme->tracks) {
                    if (existing.pid == elementary_pid) {
                        track = &existing;
                        break;
                    }
                }
                if (track == nullptr) {
                    if (programme->tracks.size() >= kMaxTracksPerProgramme) {
                        return fail(Status::Unsupported,
                                    "a programme names more tracks than this parser reads");
                    }
                    programme->tracks.push_back(Track());
                    track = &programme->tracks.back();
                    track->pid = elementary_pid;
                }
                track->stream_type = stream_type;
                track->kind = kind;
                track->codec_name =
                    known_name != nullptr ? known_name : unknown_stream_type_name(stream_type);
            }
            continue;
        }

        std::size_t programme_index = 0;
        std::size_t track_index = 0;
        if (!find_track(pid, programme_index, track_index)) {
            continue; // a PID no PMT has named (null packets included): counted, not recorded
        }
        if (!payload_unit_start) {
            auto it = currents.find(pid);
            if (it != currents.end()) {
                it->second.sample.pes_size += static_cast<uint32_t>(payload_size);
                it->second.sample.payload_size += static_cast<uint32_t>(payload_size);
            }
            // With no sample being reassembled this packet is the tail
            // of a PES that started before the PMT named the PID (or
            // before the buffer did): the next start unit opens one.
            continue;
        }
        finish_sample(pid);
        if (payload_size < 6 || payload[0] != 0x00 || payload[1] != 0x00 || payload[2] != 0x01) {
            return fail(Status::Malformed,
                        "no PES start code on PID " + std::to_string(pid) + " at packet " +
                            std::to_string(packet_index));
        }
        CurrentSample current;
        current.programme_index = programme_index;
        current.track_index = track_index;
        current.sample.offset = base + payload_offset;
        current.sample.stream_id = payload[3];
        current.sample.pes_size = static_cast<uint32_t>(payload_size);
        std::size_t header_size = 6;
        // Stream ids whose PES carries no optional header (§2.4.3.6):
        // program stream map, padding, private stream 2, ECM/EMM, the
        // program stream directory, DSM-CC and ITU-T H.222.1 type E.
        const uint8_t stream_id = payload[3];
        const bool no_optional_header =
            stream_id == 0xBC || stream_id == 0xBE || stream_id == 0xBF || stream_id == 0xF0 ||
            stream_id == 0xF1 || stream_id == 0xFF || stream_id == 0xF2 || stream_id == 0xF8;
        if (!no_optional_header) {
            if (payload_size < 9) {
                return fail(Status::Unsupported,
                            "a PES header on PID " + std::to_string(pid) +
                                " spans TS packets, which this parser does not read");
            }
            if ((payload[6] & 0xC0) != 0x80) {
                return fail(Status::Malformed,
                            "a PES header on PID " + std::to_string(pid) + " does not open with '10'");
            }
            const unsigned pts_dts_flags = (payload[7] >> 6) & 0x03;
            if (pts_dts_flags == 1) {
                return fail(Status::Malformed,
                            "a PES header on PID " + std::to_string(pid) +
                                " names the forbidden PTS_DTS flag value");
            }
            header_size = 9 + payload[8];
            if (header_size > payload_size) {
                return fail(Status::Unsupported,
                            "a PES header on PID " + std::to_string(pid) +
                                " spans TS packets, which this parser does not read");
            }
            if ((pts_dts_flags & 0x02) != 0) {
                uint64_t pts = 0;
                if (!decode_stamp(payload + 9, pts)) {
                    return fail(Status::Malformed,
                                "a PTS stamp on PID " + std::to_string(pid) + " is not a stamp");
                }
                current.sample.has_pts = true;
                current.sample.pts = pts;
                if (pts_dts_flags == 3) {
                    uint64_t dts = 0;
                    if (!decode_stamp(payload + 14, dts)) {
                        return fail(Status::Malformed,
                                    "a DTS stamp on PID " + std::to_string(pid) + " is not a stamp");
                    }
                    current.sample.has_dts = true;
                    current.sample.dts = dts;
                }
            }
        }
        current.sample.payload_size =
            static_cast<uint32_t>(payload_size - header_size);
        currents[pid] = current;
    }

    for (const auto& entry : currents) {
        const CurrentSample& current = entry.second;
        if (current.programme_index < file.programmes.size()) {
            auto& tracks = file.programmes[current.programme_index].tracks;
            if (current.track_index < tracks.size()) {
                tracks[current.track_index].samples.push_back(current.sample);
            }
        }
    }

    if (!seen_pat) {
        return fail(Status::Malformed, "no PAT (PID 0) packet was found in the stream");
    }
    file.status = Status::Ok;
    file.error.clear();
    return file;
}

} // namespace litebird
