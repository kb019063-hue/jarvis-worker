#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

struct WavAudio;   ///< `MediaAudioCodecs.hpp`: the planar-float answer a PCM decode fills

/// The MP4 container — the sample tables around the coded samples, and not
/// the samples' codes.
///
/// An MP4 file (ISO/IEC 14496-12, plus QuickTime's own dialect) puts its
/// metadata in a `moov` box beside the sample bytes in `mdat`:
///
///     ftyp   the brand (isom, mp42, qt, …)
///     moov
///       mvhd   the movie's own timescale and duration
///       trak
///         tkhd   the track's header
///         mdia
///           mdhd   the track's timescale and duration
///           hdlr   the track's kind (`soun`, `vide`, …)
///           minf / stbl
///             stsd   the sample description: the codec's fourcc and, for
///                    sound, its channels, sample size and rate
///             stts   the time-to-sample runs: each sample's duration
///             stsc   the sample-to-chunk runs: how many samples a chunk holds
///             stsz   each sample's size (one uniform, or a table)
///             stco   each chunk's file offset (co64: the same in 64 bits)
///             ctts   the composition time offsets (optional)
///     mdat   the sample bytes, where the sample table says they are
///
/// This module walks that structure and hands back, per track, the codec's
/// fourcc, the timescale, and the sample table — where each sample starts,
/// how long its bytes run and how long it lasts. It is deliberately not a
/// decoder: samples whose codec is not plain PCM are located and counted but
/// never decoded, and every compressed codec is refused with its recorded
/// reason. It is separate from the media element for the reason the AVIF
/// container is separate from `ImageDecoder`: a container is a few hundred
/// lines of bounds-checked box walking with a lot of ways to be wrong at a
/// hostile file's hand, and it is worth testing on its own before anything
/// codes samples.
class Mp4Container {
public:
    /// What `parse` concluded.
    enum class Status {
        Ok,              ///< a `moov` with at least one track was found and located
        NotMp4,          ///< the bytes carry no ISO base media structure at all
        Malformed,       ///< the structure does not hold (bounds, sizes, tables)
        Unsupported,     ///< well formed, but a feature this parser does not read
    };

    /// One located sample: where its bytes are, how long they run, how long
    /// it lasts in the track's timescale, and its composition offset if the
    /// file carries `ctts`.
    struct Sample {
        uint64_t offset = 0;
        uint32_t size = 0;
        uint32_t duration = 0;
        int32_t composition_offset = 0;   ///< 0 when there is no `ctts`
    };

    struct Track {
        uint32_t track_id = 0;
        bool is_audio = false;            ///< `hdlr` says `soun`
        bool is_video = false;            ///< `hdlr` says `vide`
        std::string handler_type;         ///< the `hdlr` handler as fourcc
        std::string codec_fourcc;         ///< the `stsd` entry's type
        uint32_t timescale = 0;           ///< `mdhd`
        uint64_t duration_in_timescale = 0;
        /// Sound sample description fields, when the entry carries them.
        uint16_t num_channels = 0;
        uint16_t bits_per_sample = 0;
        uint32_t sample_rate = 0;         ///< the integer rate (16.16 shifted down)
        /// The `pcmC` box of an `ipcm`/`fpcm` entry, when present:
        /// 0 = little-endian, 1 = big-endian.
        bool has_pcm_c = false;
        bool pcm_big_endian = false;
        uint16_t pcm_sample_size = 0;
        std::vector<Sample> samples;
        /// True when `decode_pcm_track` can decode this track's samples.
        bool is_pcm() const;
    };

    /// The parsed file: the movie header's own answer, and every track.
    struct File {
        Status status = Status::NotMp4;
        std::string error;                ///< empty when status is Ok
        std::string major_brand;
        uint32_t timescale = 0;           ///< `mvhd`
        uint64_t duration_in_timescale = 0;
        std::vector<Track> tracks;

        /// The track whose handler is `soun`, when there is exactly one.
        const Track* audio_track() const;
    };

    /// Walks the boxes with bounds checks at every step. Never throws, never
    /// reads past the buffer, and answers Malformed rather than guessing at a
    /// structure it does not understand.
    static File parse(const uint8_t* data, std::size_t size);

    /// True when the bytes start like an ISO base media file (`ftyp`, or a
    /// QuickTime dialect without one).
    static bool looks_like_mp4(const uint8_t* data, std::size_t size);

    /// Decodes a track whose samples are plain PCM into planar float samples
    /// in [-1.0, 1.0] — the same answer `decode_wav` gives a WAVE file. The
    /// codec's endianness and width are the sample description's own: `twos`
    /// is big-endian 16-bit, `sowt` little-endian, `raw ` unsigned 8-bit,
    /// `lpcm` per its flags, `ipcm`/`fpcm` per its `pcmC`. Refuses everything
    /// else with the reason.
    static bool decode_pcm_track(const Track& track, const uint8_t* data,
                                 std::size_t size, WavAudio& out,
                                 std::string& error);
};

} // namespace litebird
