#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// The MPEG program stream — the packs around the coded samples, and
/// not the samples' codes.
///
/// A programme is multiplexed as pack headers and PES packets back to
/// back (ISO/IEC 13818-1 §2.5 for MPEG-2 packs, ISO/IEC 11172-1 §2.3
/// for the older MPEG-1 ones a generic muxer still writes):
///
///     pack header  a start code, the system clock reference (SCR) and
///                  the programme mux rate; an MPEG-2 pack also carries
///                  the SCR clock extension and a stuffing length, an
///                  MPEG-1 pack neither
///     system       right after a pack header: the stream's rate bound,
///     header       audio/video bounds, and one buffer-bound entry per
///                  stream id
///     PSM          the program stream map: a stream_type told to every
///                  stream id (this stream's PMT — there is no PID and
///                  no PAT)
///     PES packet   start code, stream id, a 16-bit packet length, and
///                  a header (MPEG-2: flags and header-data length;
///                  MPEG-1: stuffing bytes, an optional buffer-size
///                  field, then PTS/DTS or the 0x0F terminator), then
///                  the coded bytes
///     padding      a stream of stuffing bytes between PES packets,
///                  counted and skipped
///
/// This module walks packs, system headers, maps and PES packets by
/// their lengths and hands back the pack census (SCR first and last,
/// mux rate), the system bounds, and per stream id the PES samples —
/// where each sample's bytes sit in the file, how long its PES runs
/// and how much of that is coded payload, and its PTS/DTS stamps. It
/// is deliberately not a decoder: samples are located and counted but
/// never decoded, and every compressed codec is refused at decode
/// with its recorded reason, as no codec was decoded by the MP4, Ogg,
/// WebM, MP3 and TS containers before it. It is separate from the
/// media element for the same reason those are: a container is a few
/// hundred lines of bounds-checked walking with a lot of ways to be
/// wrong at a hostile file's hand, and it is worth testing on its own
/// before anything codes samples.
///
/// A PES packet whose length is 0 is the unbounded form: its header
/// sits in one pack and its coded payload continues across the pack
/// headers that follow, so the sample is reassembled across packs —
/// `payload_size` counts coded bytes only (the pack headers inside
/// the span and their stuffing are not payload), while `pes_size`
/// spans from the PES start code to the pack header that ends it.
/// The format gives pack boundaries as the only signal: a segment
/// runs to the next pack header (or the file's end), and after a
/// pack header the payload continues unless a new top-level item
/// opens there. The PSM's CRC is read past, not checked: FFmpeg's
/// demuxer does the same, and this parser's copies of the map agree
/// with its bytes either way.
class MpegPsContainer {
public:
    /// What `parse` concluded.
    enum class Status {
        Ok,             ///< packs with located PES samples were found
        NotMpegPs,      ///< the bytes do not open with a pack header at all
        Malformed,      ///< the structure does not hold (markers, bounds, lengths)
        Unsupported,    ///< well formed, but a feature this parser does not read
    };

    /// What a stream id carries, from the PSM's stream_type when a map
    /// names one, else from the id's own range.
    enum class TrackKind {
        Video,
        Audio,
        Data,
    };

    /// One PES packet located by its length: where its start code sits
    /// in the file, how long the whole PES runs (its header included),
    /// how much of that is coded payload, and the stamps its header
    /// carries. A program stream carries no per-sample duration field,
    /// so none is invented here.
    struct Sample {
        uint64_t offset = 0;        ///< file offset of the PES start code
        uint32_t pes_size = 0;      ///< start code + length + header + coded payload
        uint32_t payload_size = 0;  ///< coded payload only (after the PES header)
        uint8_t stream_id = 0;      ///< `0xC0`.. audio, `0xE0`.. video, `0xBD` private 1
        bool unbounded = false;     ///< PES_packet_length was 0: payload spans packs
        bool has_pts = false;
        uint64_t pts = 0;           ///< in 90 kHz units, when `has_pts`
        bool has_dts = false;
        uint64_t dts = 0;           ///< in 90 kHz units, when `has_dts`
    };

    /// One stream id: the kind and codec name its PSM entry or its id
    /// range gives, the buffer bound a system header told for it, and
    /// the PES samples it carried.
    struct Track {
        uint8_t stream_id = 0;
        TrackKind kind = TrackKind::Data;
        std::string codec_name;
        bool has_buffer_bound = false;
        unsigned buffer_bound_scale = 0;   ///< the entry's scale bit (size is ×512 or ×1024)
        uint32_t buffer_size_bound = 0;    ///< the entry's 13-bit bound, as written
        std::vector<Sample> samples;
    };

    /// The parsed file: the pack census, the last system header's
    /// bounds, whether a current program stream map was read, and
    /// every track by stream id.
    struct File {
        Status status = Status::NotMpegPs;
        std::string error;          ///< empty when status is Ok
        std::size_t pack_count = 0;
        std::size_t pack_count_mpeg1 = 0;
        std::size_t pack_count_mpeg2 = 0;
        std::size_t system_header_count = 0;
        uint64_t padding_bytes = 0; ///< coded bytes in padding streams, as written
        uint32_t mux_rate = 0;      ///< the first pack's program_mux_rate field value
        bool has_first_scr = false;
        uint64_t first_scr = 0;     ///< the first pack's 33-bit SCR base (90 kHz)
        uint64_t last_scr = 0;      ///< the last pack's, when a second pack is parsed
        uint32_t system_rate_bound = 0;  ///< the last system header's, as written
        unsigned audio_bound = 0;
        unsigned video_bound = 0;
        bool has_psm = false;       ///< a current-next program stream map was read
        int psm_version = -1;
        std::vector<Track> tracks;
    };

    /// Walks the packs with bounds checks at every step. Never throws,
    /// never reads past the buffer, and answers Malformed rather than
    /// guessing at a structure it does not understand.
    static File parse(const uint8_t* data, std::size_t size);

    /// True when the bytes open like a program stream: a pack start
    /// code whose next byte discriminates an MPEG-2 (`01`) or an
    /// MPEG-1 (`0010`) pack header.
    static bool looks_like_mpegps(const uint8_t* data, std::size_t size);
};

} // namespace litebird
