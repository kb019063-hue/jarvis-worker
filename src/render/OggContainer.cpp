#include "litebird/render/OggContainer.hpp"

#include <cstring>

namespace litebird {
namespace {

constexpr std::size_t kMaxPagePayload = 64u * 1024u;      // 650 segments * 255 + slack
constexpr std::size_t kMaxPages = 1u << 20;
constexpr std::size_t kMaxStreams = 64;
constexpr std::size_t kFirstPacketKeep = 512;

uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

int64_t le64s(const uint8_t* p) {
    const uint64_t v = uint64_t(le32(p)) | (uint64_t(le32(p + 4)) << 32);
    return int64_t(v);
}

/// The identification headers the references carry, by their first bytes.
std::string identify_first_packet(const uint8_t* p, std::size_t n) {
    if (n >= 7 && std::memcmp(p, "\x01vorbis", 7) == 0) return "vorbis";
    if (n >= 8 && std::memcmp(p, "OpusHead", 8) == 0) return "opus";
    if (n >= 5 && std::memcmp(p, "\x7f" "FLAC", 5) == 0) return "flac";
    if (n >= 7 && std::memcmp(p, "\x80theora", 7) == 0) return "theora";
    if (n >= 8 && std::memcmp(p, "Speex   ", 8) == 0) return "speex";
    return "";
}

} // namespace

bool OggContainer::looks_like_ogg(const uint8_t* data, std::size_t size) {
    return size >= 4 && std::memcmp(data, "OggS", 4) == 0;
}

uint32_t OggContainer::page_crc(const uint8_t* page, std::size_t size) {
    // RFC 3533 §3.2.1: the generator polynomial is x^32 + x^30 + x^29 + ...
    // (0x04c11db7), the register starts at zero, bytes go in MSB-first, and
    // no final inversion. The table is built once per call; pages are small.
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t r = i << 24;
            for (int bit = 0; bit < 8; ++bit) {
                r = (r & 0x80000000u) ? ((r << 1) ^ 0x04c11db7u) : (r << 1);
            }
            table[i] = r;
        }
        ready = true;
    }
    uint32_t crc = 0;
    for (std::size_t i = 0; i < size; ++i) {
        crc = (crc << 8) ^ table[((crc >> 24) ^ page[i]) & 0xFF];
    }
    return crc;
}

OggContainer::File OggContainer::parse(const uint8_t* data, std::size_t size) {
    File file;
    if (!looks_like_ogg(data, size)) {
        file.status = Status::NotOgg;
        file.error = "the bytes open with no Ogg page";
        return file;
    }

    std::size_t pos = 0;
    while (pos < size) {
        if (file.page_count >= kMaxPages) {
            file.status = Status::Unsupported;
            file.error = "the file holds more pages than this parser reads";
            return file;
        }
        // --- the page header
        if (pos + 27 > size) {
            file.status = Status::Malformed;
            file.error = "a page header runs past the file";
            return file;
        }
        if (std::memcmp(data + pos, "OggS", 4) != 0) {
            file.status = Status::Malformed;
            file.error = "a page's capture pattern is not OggS";
            return file;
        }
        const uint8_t version = data[pos + 4];
        if (version != 0) {
            file.status = Status::Malformed;
            file.error = "a page carries a stream structure version this parser does not read";
            return file;
        }
        const uint8_t header_type = data[pos + 5];
        const int64_t granule = le64s(data + pos + 6);
        const uint32_t serial = le32(data + pos + 14);
        const uint32_t sequence = le32(data + pos + 18);
        const uint32_t stored_crc = le32(data + pos + 22);
        const uint8_t segment_count = data[pos + 26];

        // CRC over the whole page, CRC field zeroed (RFC 3533 §3.2.1).
        if (pos + 27 + segment_count > size) {
            file.status = Status::Malformed;
            file.error = "a page's segment table runs past the file";
            return file;
        }
        std::size_t payload_size = 0;
        for (int i = 0; i < segment_count; ++i) {
            payload_size += data[pos + 27 + std::size_t(i)];
        }
        if (payload_size > kMaxPagePayload) {
            file.status = Status::Unsupported;
            file.error = "a page's payload is larger than this parser reads";
            return file;
        }
        if (pos + 27 + segment_count + payload_size > size) {
            file.status = Status::Malformed;
            file.error = "a page's payload runs past the file";
            return file;
        }
        Page page;
        page.header_type = header_type;
        page.granule_position = granule;
        page.serial = serial;
        page.sequence = sequence;
        page.stored_crc = stored_crc;
        page.payload_offset = pos + 27 + segment_count;
        page.payload_size = payload_size;
        {
            std::vector<uint8_t> zeroed(data + pos, data + pos + 27 + segment_count + payload_size);
            zeroed[22] = zeroed[23] = zeroed[24] = zeroed[25] = 0;
            page.computed_crc = page_crc(zeroed.data(), zeroed.size());
        }
        if (page.computed_crc != page.stored_crc) {
            file.status = Status::Malformed;
            file.error = "a page fails its own CRC";
            return file;
        }
        ++file.page_count;

        // --- the stream this page belongs to
        Stream* stream = nullptr;
        for (auto& s : file.streams) {
            if (s.serial == serial) { stream = &s; break; }
        }
        if (stream == nullptr) {
            if (file.streams.size() >= kMaxStreams) {
                file.status = Status::Unsupported;
                file.error = "the file holds more logical bitstreams than this parser reads";
                return file;
            }
            file.streams.emplace_back();
            stream = &file.streams.back();
            stream->serial = serial;
        }
        if ((header_type & 0x02) != 0) {
            stream->has_bos = true;
            if (!stream->pages.empty()) {
                file.status = Status::Malformed;
                file.error = "a stream's first-page flag arrives after its first page";
                return file;
            }
        } else if (stream->pages.empty() && !stream->has_bos) {
            file.status = Status::Malformed;
            file.error = "a stream's first page does not carry the first-page flag";
            return file;
        }
        if ((header_type & 0x04) != 0) {
            if (stream->has_eos) {
                file.status = Status::Malformed;
                file.error = "a stream carries a second last-page flag";
                return file;
            }
            stream->has_eos = true;
        }
        if (stream->has_eos && (header_type & 0x04) == 0) {
            file.status = Status::Malformed;
            file.error = "a stream carries pages after its last page";
            return file;
        }
        // A continued page must follow its predecessor's stream; the spec's
        // continued flag marks packets that run over, so a page that claims
        // continuation without a predecessor's unfinished packet is damaged.
        const bool continued = (header_type & 0x01) != 0;
        if (continued && !stream->packet_open) {
            file.status = Status::Malformed;
            file.error = "a page continues a packet no previous page opened";
            return file;
        }
        if (!continued && stream->packet_open) {
            file.status = Status::Malformed;
            file.error = "a stream's unfinished packet is never continued";
            return file;
        }
        if (!stream->pages.empty() && sequence != stream->pages.back().sequence + 1) {
            file.status = Status::Malformed;
            file.error = "a stream's page sequence breaks";
            return file;
        }
        stream->pages.push_back(page);
        stream->last_granule = granule == -1 ? stream->last_granule : granule;

        // --- reassemble packets as far as this page carries them
        std::size_t p = page.payload_offset;
        for (int i = 0; i < segment_count; ++i) {
            const uint8_t lacing = data[pos + 27 + std::size_t(i)];
            if (stream->first_packet.size() < kFirstPacketKeep) {
                const std::size_t take = std::min<std::size_t>(lacing, kFirstPacketKeep - stream->first_packet.size());
                stream->first_packet.insert(stream->first_packet.end(), data + p, data + p + take);
            }
            p += lacing;
            if (lacing < 255) {
                // The packet ends here; identify the stream from its first
                // packet, once the first page has delivered it whole.
                if (stream->pages.size() == 1 && stream->codec.empty() &&
                    stream->first_packet.size() <= kFirstPacketKeep) {
                    stream->codec = identify_first_packet(stream->first_packet.data(),
                                                          stream->first_packet.size());
                }
                stream->packet_open = false;
            } else {
                stream->packet_open = true;
            }
        }
        pos = page.payload_offset + payload_size;
    }

    for (const auto& s : file.streams) {
        if (s.codec.empty() && !s.first_packet.empty()) {
            // An unknown codec is a fact, not a refusal: the page layer is
            // codec-blind. The decode step is the one that refuses.
        }
        if (!s.has_eos) {
            file.status = Status::Malformed;
            file.error = "a stream never carries a last-page flag";
            return file;
        }
    }
    if (file.streams.empty()) {
        file.status = Status::Malformed;
        file.error = "the file carries no logical bitstream";
        return file;
    }
    file.status = Status::Ok;
    return file;
}

} // namespace litebird
