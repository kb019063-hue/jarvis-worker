#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

/// The WebM container — the EBML document around the coded frames, and not
/// the frames' codes.
///
/// A WebM file (RFC 8794's EBML carrying the Matroska profile, restricted
/// by the WebM specification) is a tree of elements, each an ID of one to
/// four bytes and a size of one to eight, both variable-length integers
/// whose length a leading-zero marker encodes:
///
///     EBML header    DocType (must say "webm"), the version written for
///     Segment
///       Info         TimecodeScale (nanoseconds per tick), Duration
///       Tracks
///         TrackEntry TrackNumber, TrackType (video or audio), CodecID
///                    ("V_VP8", "V_VP9", "V_AV1", "A_OPUS", "A_VORBIS"),
///                    Video (PixelWidth, PixelHeight) or Audio
///                    (SamplingFrequency, Channels)
///       Cluster      Timecode
///         SimpleBlock    track number, relative timecode, flags, frames
///         BlockGroup → Block   (the same, wrapped)
///       Void         skipped, as the specification allows
///
/// This module walks that tree with bounds checks at every step, verifies
/// the document says WebM, and answers, per track, the codec's ID and
/// details, and per block, where its bytes sit and what timestamp they
/// carry (cluster timecode plus the block's relative time, scaled). Blocks'
/// lacing — Xiph, fixed, and EBML — is read far enough to locate each
/// frame inside the block. It is deliberately not a decoder: every codec
/// WebM carries is compressed, and no compressed codec is decoded here, as
/// no codec was decoded by the MP4 and Ogg containers before it. It is
/// separate from the media element for the same reason the AVIF container
/// is separate from `ImageDecoder`.
class WebmContainer {
public:
    /// What `parse` concluded.
    enum class Status {
        Ok,            ///< a WebM document with at least one track and its blocks
        NotWebm,       ///< the bytes carry no EBML document, or not one of WebM
        Malformed,     ///< the tree does not hold (bounds, sizes, blocks)
        Unsupported,   ///< well formed, but a feature this parser does not read
    };

    struct Track {
        uint64_t number = 0;              ///< the number a block names
        bool is_audio = false;            ///< TrackType 2
        bool is_video = false;            ///< TrackType 1
        std::string codec_id;             ///< "V_VP8", "A_OPUS", …
        double sampling_frequency = 0.0;  ///< Audio, hertz
        uint32_t channels = 0;            ///< Audio
        uint32_t pixel_width = 0;         ///< Video
        uint32_t pixel_height = 0;        ///< Video
        std::size_t frame_count = 0;      ///< frames the clusters located
    };

    /// One located frame: where its bytes are, how long they run, what
    /// timestamp they carry in nanoseconds, and whether its block's flags
    /// said keyframe.
    struct Frame {
        uint64_t track_number = 0;
        uint64_t timestamp_ns = 0;
        uint64_t offset = 0;
        uint64_t size = 0;
        bool keyframe = false;
    };

    struct File {
        Status status = Status::NotWebm;
        std::string error;                ///< empty when status is Ok
        std::string doc_type;             ///< the EBML header's DocType
        uint32_t doc_type_version = 0;
        uint64_t timecode_scale_ns = 1000000;   ///< the default: one millisecond
        double duration_ns = 0.0;         ///< Info's Duration, when it is written
        std::vector<Track> tracks;
        std::vector<Frame> frames;        ///< file order, every track together

        /// The track a number names, or null.
        const Track* track_by_number(uint64_t number) const;
    };

    /// Walks the EBML tree with bounds checks at every step. Never throws,
    /// never reads past the buffer, and answers Malformed rather than
    /// guessing at a structure it does not understand.
    static File parse(const uint8_t* data, std::size_t size);

    /// True when the bytes open like an EBML document (the header ID).
    static bool looks_like_webm(const uint8_t* data, std::size_t size);

    /// The frames of one track, in file order.
    static std::vector<Frame> frames_of_track(const File& file, uint64_t number);
};

} // namespace litebird
