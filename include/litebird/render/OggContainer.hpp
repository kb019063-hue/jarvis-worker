#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// The Ogg container — the pages around the packets, and not the packets'
/// codes.
///
/// An Ogg file (RFC 3533) is a sequence of pages, each carrying packets of
/// one logical bitstream:
///
///     OggS  the capture pattern
///     0     the stream structure version
///     type  continued | first (bos) | last (eos) flags
///     granule position, serial number, page sequence, CRC
///     the segment table: 1..255 lacing values, each 0..255
///     the payload: the segments themselves
///
/// A packet ends where a lacing value smaller than 255 ends a segment, and
/// may span pages (the continued flag). This module verifies each page's CRC
/// (RFC 3533's own polynomial, not the one zip and gzip use), reassembles the
/// packets, and identifies each logical stream's codec from the first packet
/// — `\x01vorbis`, `OpusHead`, `\x7fFLAC`, `\x80theora`, `Speex   ` — and
/// stops there. It is deliberately not a decoder: every codec Ogg carries is
/// compressed, and no compressed codec is decoded here. It is separate from
/// the media element for the same reason the AVIF container is separate from
/// `ImageDecoder`: the container is bounds-checked page walking with a lot of
/// ways to be wrong at a hostile file's hand, worth testing before anything
/// codes samples.
class OggContainer {
public:
    /// What `parse` concluded.
    enum class Status {
        Ok,            ///< every page verified, every stream identified or unknown
        NotOgg,        ///< the bytes open with no Ogg page
        Malformed,     ///< a page fails its CRC, its bounds, or the stream structure
        Unsupported,   ///< well formed, but a feature this parser does not read
    };

    struct Page {
        uint8_t header_type = 0;          ///< 0x01 continued, 0x02 bos, 0x04 eos
        int64_t granule_position = 0;     ///< -1: no absolute position
        uint32_t serial = 0;
        uint32_t sequence = 0;
        uint32_t stored_crc = 0;
        uint32_t computed_crc = 0;
        std::size_t payload_offset = 0;   ///< where the payload sits in the file
        std::size_t payload_size = 0;
    };

    /// One logical bitstream: the pages of one serial number, in order, and
    /// the codec the first packet identifies.
    struct Stream {
        uint32_t serial = 0;
        std::string codec;                ///< "vorbis", "opus", "flac", "theora",
                                          ///< "speex", or "" when unknown
        std::vector<Page> pages;
        int64_t last_granule = 0;
        bool has_bos = false;
        bool has_eos = false;
        bool packet_open = false;   ///< a packet runs over into the next page
        /// The first packet's bytes (the identification header, up to 512).
        std::vector<uint8_t> first_packet;
    };

    struct File {
        Status status = Status::NotOgg;
        std::string error;                ///< empty when status is Ok
        std::vector<Stream> streams;
        /// Page count across all streams, in file order.
        std::size_t page_count = 0;
    };

    /// Walks the pages with bounds checks at every step, verifies every CRC,
    /// and reassembles each stream's first packet. Never reads past the
    /// buffer; answers Malformed rather than guessing at a damaged page.
    static File parse(const uint8_t* data, std::size_t size);

    /// True when the bytes open like an Ogg page.
    static bool looks_like_ogg(const uint8_t* data, std::size_t size);

    /// The CRC the specification defines: polynomial 0x04c11db7, no
    /// reflection, no final xor, starting from zero, over the whole page with
    /// the CRC field zeroed.
    static uint32_t page_crc(const uint8_t* page, std::size_t size);
};

} // namespace litebird
