#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// The MPEG transport stream — the packets around the coded samples, and
/// not the samples' codes.
///
/// A programme is carried as PSI tables and PES packets inside fixed-size
/// TS packets (ISO/IEC 13818-1):
///
///     TS packet   188 bytes: a sync byte, a 13-bit PID, an adaptation
///                 field and at most 184 bytes of payload
///     PAT (PID 0) the Programme Association Table: programme numbers
///                 told to the PMT PID that describes each programme
///     PMT         the Programme Map Table: the programme's PCR PID and
///                 its elementary streams — a `stream_type`, a PID and
///                 the kind of thing that PID carries
///     PES         on an elementary PID, a packetised elementary stream:
///                 a start code, a stream id, optional PTS/DTS stamps
///                 (90 kHz), then the coded bytes, across as many TS
///                 packets as they need
///
/// This module walks the packets and hands back, per programme, its
/// tracks, and per track the PES samples reassembled from that PID —
/// where each sample's bytes sit in the file, how long they run, and the
/// PTS/DTS the PES header stamps them with. It is deliberately not a
/// decoder: samples are located and counted but never decoded, and every
/// compressed codec is refused at decode with its recorded reason, as no
/// codec was decoded by the MP4, Ogg, WebM and MP3 containers before it.
/// It is separate from the media element for the same reason those are:
/// a container is a few hundred lines of bounds-checked packet walking
/// with a lot of ways to be wrong at a hostile file's hand, and it is
/// worth testing on its own before anything codes samples.
///
/// Bounded as written: PAT/PMT sections that span TS packets are refused
/// with their reason (they are small in every stream this parser has
/// been measured on, and reassembling their continuation packets is its
/// own increment); so are scrambled packets, whose payloads no demux
/// can use. PES headers are read from the TS packet that carries the
/// PES start.
class MpegTsContainer {
public:
    /// What `parse` concluded.
    enum class Status {
        Ok,             ///< programmes with tracks and PES samples were located
        NotMpegTs,      ///< the bytes carry no 188-byte TS packet sync at all
        Malformed,      ///< the packets do not hold (sync, bounds, CRC, counters)
        Unsupported,    ///< well formed, but a feature this parser does not read
    };

    /// What an elementary stream carries, from its `stream_type`.
    enum class TrackKind {
        Video,
        Audio,
        Data,
    };

    /// One PES packet reassembled from one elementary PID: where its
    /// header bytes sit in the file, how long the whole PES runs (the
    /// PES header included), how much of that is coded payload, and the
    /// stamps its header carries (a 33-bit PTS in 90 kHz units).
    struct Sample {
        uint64_t offset = 0;        ///< file offset of the PES start code
        uint32_t pes_size = 0;      ///< PES header + coded payload, as carried
        uint32_t payload_size = 0;  ///< coded payload only (after the PES header)
        uint8_t stream_id = 0;      ///< `0xE0`.. video, `0xC0`.. audio, and the rest
        bool has_pts = false;
        uint64_t pts = 0;           ///< in 90 kHz units, when `has_pts`
        bool has_dts = false;
        uint64_t dts = 0;           ///< in 90 kHz units, when `has_dts`
    };

    /// One elementary stream: a PMT entry and the PES samples its PID
    /// carried. A repeated PMT (broadcast streams repeat theirs many
    /// times a second) updates the entry in place and keeps the samples.
    struct Track {
        uint16_t pid = 0;           ///< the elementary PID
        uint8_t stream_type = 0;    ///< the PMT's `stream_type` byte
        TrackKind kind = TrackKind::Data;
        std::string codec_name;     ///< the name the stream_type table gives
        std::vector<Sample> samples;
    };

    /// One PAT programme: its number, the PMT PID that describes it, the
    /// PCR PID its PMT names, and its tracks.
    struct Programme {
        uint16_t program_number = 0;
        uint16_t pmt_pid = 0;       ///< from the PAT
        uint16_t pcr_pid = 0;       ///< from the PMT, 0 until one is parsed
        std::vector<Track> tracks;
    };

    /// The parsed file: every programme, and how many complete 188-byte
    /// packets it held.
    struct File {
        Status status = Status::NotMpegTs;
        std::string error;          ///< empty when status is Ok
        std::size_t packet_count = 0;
        std::vector<Programme> programmes;
    };

    /// Walks the packets with bounds checks at every step. Never throws,
    /// never reads past the buffer, and answers Malformed rather than
    /// guessing at a structure it does not understand.
    static File parse(const uint8_t* data, std::size_t size);

    /// True when the bytes open like a transport stream: a sync byte at
    /// the head of each of the first packets the buffer holds.
    static bool looks_like_mpegts(const uint8_t* data, std::size_t size);
};

} // namespace litebird
