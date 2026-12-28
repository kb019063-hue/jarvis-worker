#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// The MP3 container — the MPEG audio stream as its own container: ID3v2
/// preamble, frame headers, and the frame table. Not the codes.
///
/// An MP3 file carries no box structure and no pages; it is a stream of
/// MPEG audio frames, each self-describing in a four-byte header
/// (ISO/IEC 11172-3 for MPEG-1, 13818-3 for MPEG-2, the 2.5 extension by
/// convention), often behind an ID3v2 tag (the ID3 tag specification):
///
///     ID3v2    "ID3", version, flags, a syncsafe size; the tags, skipped
///     frame    sync (11 bits), version, layer, protection, bitrate index,
///              samplerate index, padding, channel mode
///              (a CRC-16 follows the header when protection says so)
///     Xing     "Xing"/"Info" in the first frame: the frame and byte
///              counts, a TOC, the quality; "VBRI" likewise, its own way
///
/// This module walks the stream frame by frame — every header read
/// individually, so a variable-bitrate stream is read as it is, not
/// averaged — and answers, per frame, where its bytes sit and what
/// timestamp they carry (sample-accurate: the frame's sample index over
/// the header's samplerate), plus the counts the Xing/VBRI headers give.
/// A stream whose headers disagree about version, layer or samplerate is
/// refused; free-format bitrate and reserved table entries are refused
/// with their recorded reasons. It is deliberately not a decoder: every
/// layer MPEG audio carries is compressed, and no compressed codec is
/// decoded here, as no codec was decoded by the MP4, Ogg and WebM
/// containers before it.
class Mp3Container {
public:
    /// What `parse` concluded.
    enum class Status {
        Ok,             ///< a frame table was located
        NotMp3,         ///< no ID3 preamble and no frame sync anywhere
        Malformed,      ///< the stream does not hold (bounds, header tables)
        Unsupported,    ///< well formed, but a feature this parser does not read
    };

    struct Frame {
        uint64_t offset = 0;
        uint32_t size = 0;
        uint64_t sample_index = 0;     ///< the first sample the frame holds
        bool keyframe = false;         ///< every MPEG audio frame is one
    };

    struct File {
        Status status = Status::NotMp3;
        std::string error;             ///< empty when status is Ok
        std::size_t id3_size = 0;      ///< the ID3v2 preamble's whole span
        std::string id3_version;       ///< "2.2", "2.3", "2.4" when present
        bool has_id3 = false;
        std::string version_name;      ///< "MPEG1", "MPEG2", "MPEG2.5"
        unsigned layer = 0;            ///< 1, 2 or 3
        uint32_t bitrate_kbps = 0;     ///< the first frame's bitrate
        uint32_t sample_rate = 0;
        uint16_t num_channels = 0;     ///< 1 mono, 2 the stereo modes
        std::string channel_mode;      ///< "stereo", "joint stereo", "dual channel", "mono"
        uint32_t samples_per_frame = 0;
        std::vector<Frame> frames;
        uint64_t duration_ns = 0;      ///< frames × samples per frame / rate
        bool has_xing = false;         ///< the Xing/Info header's own counts
        uint32_t xing_frames = 0;
        uint32_t xing_bytes = 0;
        bool has_vbri = false;
        uint32_t vbri_frames = 0;
    };

    /// Walks the stream with bounds checks at every step. Never throws,
    /// never reads past the buffer, and answers Malformed rather than
    /// guessing at a structure it does not understand.
    static File parse(const uint8_t* data, std::size_t size);

    /// True when the bytes open like an MP3 (an ID3v2 tag, or a frame sync).
    static bool looks_like_mp3(const uint8_t* data, std::size_t size);
};

} // namespace litebird
