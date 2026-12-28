#include "litebird/render/Mp4Container.hpp"
#include "litebird/render/MediaAudioCodecs.hpp"

#include <cmath>
#include <cstring>

namespace litebird {
namespace {

constexpr uint32_t kMaxTracks = 64;
constexpr std::size_t kMaxSamples = 8u * 1024u * 1024u;   // per track
constexpr std::size_t kMaxSampleTableBytes = 256u * 1024u * 1024u;
constexpr std::size_t kMaxPcmFrames = 64u * 1024u * 1024u;
constexpr std::size_t kMaxSttsEntries = 1u << 20;
constexpr std::size_t kMaxStscEntries = 1u << 20;
constexpr std::size_t kMaxStcoEntries = 1u << 20;
constexpr std::size_t kMaxStsdEntries = 64;

uint32_t be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

uint64_t be64(const uint8_t* p) {
    return (uint64_t(be32(p)) << 32) | be32(p + 4);
}

std::string fourcc(const uint8_t* p) {
    std::string s(reinterpret_cast<const char*>(p), 4);
    for (char& c : s) if (c == '\0') c = ' ';
    return s;
}

/// A walked box: type, and the payload span. Every field is checked against
/// the parent's bounds before the walk descends.
struct Box {
    std::string type;
    std::size_t payload = 0;   // absolute offset of the payload
    std::size_t size = 0;      // payload length
};

// Reads one box header at `pos` (absolute), within [0, end). `wide` accepts
// the QuickTime placeholder box (`wide` then a 32-bit size) that precedes a
// box whose writer expected to grow into a 64-bit size.
bool read_box(const uint8_t* data, std::size_t pos,
              std::size_t end, Box& out, std::string& error) {
    if (pos + 8 > end) {
        error = "a box header runs past its parent";
        return false;
    }
    std::size_t here = pos;
    // QuickTime writes a `wide` skip box (8 bytes) ahead of a box the writer
    // expected to outgrow 32-bit sizes; it carries nothing.
    if (fourcc(data + here + 4) == "wide") {
        here += 8;
        if (here + 8 > end) {
            error = "a box header runs past its parent behind a wide skip";
            return false;
        }
    }
    const uint32_t size32 = be32(data + here);
    const std::string type = fourcc(data + here + 4);
    std::size_t header = 8;
    std::size_t box_size = size32;
    if (size32 == 1) {
        if (here + 16 > end) {
            error = "a 64-bit box size runs past its parent";
            return false;
        }
        const uint64_t large = be64(data + here + 8);
        if (large < 16 || large > uint64_t(end - pos)) {
            error = "a 64-bit box size does not fit in its parent";
            return false;
        }
        box_size = std::size_t(large);
        header = 16;
    } else if (size32 == 0) {
        // Size 0: the box runs to the end of its enclosing space.
        box_size = std::size_t(end - here);
        if (box_size < header) {
            error = "a to-end box is smaller than its header";
            return false;
        }
    } else if (size32 < 8) {
        error = "a box is smaller than its own header";
        return false;
    }
    if (box_size < header || here + box_size > end) {
        error = "a box runs past its parent";
        return false;
    }
    out.type = type;
    out.payload = here + header;
    out.size = box_size - header;
    return true;
}

/// A byte reader over one box's payload, bounds-checked as it goes.
struct Reader {
    const uint8_t* data;
    std::size_t pos = 0;
    std::size_t end = 0;
    bool bad = false;

    uint8_t u8() { if (bad || pos + 1 > end) { bad = true; return 0; } return data[pos++]; }
    uint16_t u16() { if (bad || pos + 2 > end) { bad = true; return 0; } const uint16_t v = uint16_t(data[pos] << 8 | data[pos + 1]); pos += 2; return v; }
    uint32_t u32() { if (bad || pos + 4 > end) { bad = true; return 0; } const uint32_t v = be32(data + pos); pos += 4; return v; }
    uint64_t u64() { if (bad || pos + 8 > end) { bad = true; return 0; } const uint64_t v = be64(data + pos); pos += 8; return v; }
    void skip(std::size_t n) { if (bad || pos + n > end) { bad = true; pos = end; return; } pos += n; }
};

/// The decoded PCM kinds this parser reads, by fourcc. Everything else is
/// located and counted, and refused at decode with the reason.
bool pcm_codec_fourcc(const std::string& f) {
    return f == "twos" || f == "sowt" || f == "raw " ||
           f == "lpcm" || f == "ipcm" || f == "fpcm";
}

/// The sound sample description: channels, sample size and rate, whatever
/// version of it the entry carries. `payload` spans the entry box's payload
/// after its 6 reserved bytes and 2-byte data reference index.
bool read_sound_description(const uint8_t* data, std::size_t payload,
                            std::size_t size, const std::string& fourcc_name,
                            Mp4Container::Track& track) {
    Reader r{data, payload, payload + size};
    const uint16_t version = r.u16();
    r.skip(2);                                   // revision
    r.skip(4);                                   // vendor
    if (r.bad) return false;
    if (version <= 1) {
        track.num_channels = r.u16();
        track.bits_per_sample = r.u16();
        r.skip(2);                               // compression id
        r.skip(2);                               // packet size
        track.sample_rate = r.u32() >> 16;       // 16.16 fixed point
        if (version == 1) r.skip(16);            // samples/bytes per packet/frame/sample
    } else if (version == 2) {
        r.skip(2);                               // always 3
        r.skip(2);                               // always 16
        r.skip(2);                               // always -2 (0xfffe)
        r.skip(2);                               // always 0
        r.skip(4);                               // always 65536
        track.num_channels = r.u16();
        r.skip(2);                               // always 0
        const uint32_t bits = r.u32();
        r.skip(4);                               // format-specific flags
        const uint32_t pcm_kind = r.u32();       // 0: lpcm, 1: float
        track.sample_rate = r.u32() >> 16;
        track.bits_per_sample = uint16_t(bits);
        if (fourcc_name == "lpcm") track.has_pcm_c = false;
        if (fourcc_name == "lpcm" && pcm_kind == 1) {
            // Float `lpcm`: the decode step refuses it rather than misread it.
            track.bits_per_sample = 0;
        }
    } else {
        return false;
    }
    return !r.bad;
}

} // namespace

bool Mp4Container::Track::is_pcm() const {
    return pcm_codec_fourcc(codec_fourcc);
}

const Mp4Container::Track* Mp4Container::File::audio_track() const {
    const Track* found = nullptr;
    for (const auto& t : tracks) {
        if (t.is_audio) {
            if (found != nullptr) return nullptr;   // two audio tracks: no one answer
            found = &t;
        }
    }
    return found;
}

bool Mp4Container::looks_like_mp4(const uint8_t* data, std::size_t size) {
    if (size < 12) return false;
    if (std::memcmp(data + 4, "ftyp", 4) == 0) return true;
    // QuickTime dialects may open with `moov`, `mdat`, `free` or `skip`.
    return std::memcmp(data + 4, "moov", 4) == 0 ||
           std::memcmp(data + 4, "mdat", 4) == 0 ||
           std::memcmp(data + 4, "free", 4) == 0 ||
           std::memcmp(data + 4, "skip", 4) == 0;
}

Mp4Container::File Mp4Container::parse(const uint8_t* data, std::size_t size) {
    File file;
    if (!looks_like_mp4(data, size)) {
        file.status = Status::NotMp4;
        file.error = "the bytes carry no ISO base media structure";
        return file;
    }

    bool have_moov = false;
    bool have_fragment = false;

    // --- the top-level boxes: ftyp, moov, mdat, and whatever else walks by
    std::size_t pos = 0;
    while (pos < size) {
        Box box;
        std::string err;
        if (!read_box(data, pos, size, box, err)) {
            file.status = Status::Malformed;
            file.error = err;
            return file;
        }
        if (box.type == "ftyp") {
            file.major_brand = fourcc(data + box.payload);
        } else if (box.type == "moof" || box.type == "mfra") {
            have_fragment = true;
        } else if (box.type == "moov") {
            have_moov = true;
            // --- the movie header and the tracks
            std::size_t mpos = box.payload;
            std::size_t mend = box.payload + box.size;
            while (mpos < mend) {
                Box m;
                std::string merr;
                if (!read_box(data, mpos, mend, m, merr)) {
                    file.status = Status::Malformed;
                    file.error = "moov: " + merr;
                    return file;
                }
                if (m.type == "mvhd") {
                    Reader r{data, m.payload, m.payload + m.size};
                    const uint8_t version = r.u8();
                    r.skip(3);                       // flags
                    if (version == 1) {
                        r.skip(16);                  // creation, modification
                        file.timescale = r.u32();
                        file.duration_in_timescale = r.u64();
                    } else {
                        r.skip(8);
                        file.timescale = r.u32();
                        file.duration_in_timescale = r.u32();
                    }
                    if (r.bad) {
                        file.status = Status::Malformed;
                        file.error = "mvhd runs out of bytes";
                        return file;
                    }
                } else if (m.type == "trak") {
                    if (file.tracks.size() >= kMaxTracks) {
                        file.status = Status::Unsupported;
                        file.error = "the file holds more tracks than this parser reads";
                        return file;
                    }
                    Track track;
                    // --- one track: tkhd, then mdia
                    std::size_t tpos = m.payload;
                    std::size_t tend = m.payload + m.size;
                    bool have_mdhd = false, have_hdlr = false, have_stsd = false;
                    // Sample table pieces; assembled after the walk.
                    struct SttsEntry { uint32_t count; uint32_t delta; };
                    struct StscEntry { uint32_t first_chunk; uint32_t samples_per_chunk; };
                    std::vector<SttsEntry> stts;
                    std::vector<StscEntry> stsc;
                    std::vector<uint64_t> chunk_offsets;
                    uint32_t uniform_sample_size = 0;
                    uint32_t declared_sample_count = 0;
                    std::vector<uint32_t> sample_sizes;
                    struct CttsEntry { uint32_t count; int32_t offset; };
                    std::vector<CttsEntry> ctts;
                    std::size_t stsd_entry_payload = 0, stsd_entry_size = 0;
                    std::string stsd_entry_type;
                    int trak_depth = 0;
                    (void)trak_depth;
                    while (tpos < tend) {
                        Box t;
                        std::string terr;
                        if (!read_box(data, tpos, tend, t, terr)) {
                            file.status = Status::Malformed;
                            file.error = "trak: " + terr;
                            return file;
                        }
                        if (t.type == "tkhd") {
                            Reader r{data, t.payload, t.payload + t.size};
                            const uint8_t version = r.u8();
                            r.skip(3);
                            r.skip(version == 1 ? 16 : 8);   // creation, modification
                            track.track_id = r.u32();
                        } else if (t.type == "mdia") {
                            // --- mdia: mdhd, hdlr, minf/stbl
                            std::size_t dpos = t.payload;
                            std::size_t dend = t.payload + t.size;
                            while (dpos < dend) {
                                Box d;
                                std::string derr;
                                if (!read_box(data, dpos, dend, d, derr)) {
                                    file.status = Status::Malformed;
                                    file.error = "mdia: " + derr;
                                    return file;
                                }
                                if (d.type == "mdhd") {
                                    Reader r{data, d.payload, d.payload + d.size};
                                    const uint8_t version = r.u8();
                                    r.skip(3);
                                    if (version == 1) {
                                        r.skip(16);
                                        track.timescale = r.u32();
                                        track.duration_in_timescale = r.u64();
                                    } else {
                                        r.skip(8);
                                        track.timescale = r.u32();
                                        track.duration_in_timescale = r.u32();
                                    }
                                    r.skip(4);           // language, pre_defined
                                    have_mdhd = !r.bad;
                                } else if (d.type == "hdlr") {
                                    Reader r{data, d.payload, d.payload + d.size};
                                    r.u8(); r.skip(3);   // version, flags
                                    r.skip(4);           // pre_defined
                                    track.handler_type = fourcc(data + r.pos);
                                    r.skip(4);
                                    track.is_audio = track.handler_type == "soun";
                                    track.is_video = track.handler_type == "vide";
                                    have_hdlr = true;
                                } else if (d.type == "minf") {
                                    // --- minf: the sample table lives under stbl
                                    std::size_t ipos = d.payload;
                                    std::size_t iend = d.payload + d.size;
                                    while (ipos < iend) {
                                        Box i;
                                        std::string ierr;
                                        if (!read_box(data, ipos, iend, i, ierr)) {
                                            file.status = Status::Malformed;
                                            file.error = "minf: " + ierr;
                                            return file;
                                        }
                                        if (i.type == "stbl") {
                                            std::size_t spos = i.payload;
                                            std::size_t send = i.payload + i.size;
                                            while (spos < send) {
                                                Box s;
                                                std::string serr;
                                                if (!read_box(data, spos, send, s, serr)) {
                                                    file.status = Status::Malformed;
                                                    file.error = "stbl: " + serr;
                                                    return file;
                                                }
                                                if (s.type == "stsd") {
                                                    Reader r{data, s.payload, s.payload + s.size};
                                                    r.u8(); r.skip(3);    // version, flags
                                                    const uint32_t entries = r.u32();
                                                    if (entries == 0 || entries > kMaxStsdEntries) {
                                                        file.status = Status::Malformed;
                                                        file.error = "stsd holds no readable sample description";
                                                        return file;
                                                    }
                                                    // The first entry is the codec.
                                                    Box e;
                                                    if (!read_box(data, r.pos, s.payload + s.size, e, serr)) {
                                                        file.status = Status::Malformed;
                                                        file.error = "stsd: " + serr;
                                                        return file;
                                                    }
                                                    stsd_entry_type = e.type;
                                                    stsd_entry_payload = e.payload;
                                                    stsd_entry_size = e.size;
                                                    have_stsd = true;
                                                } else if (s.type == "stts") {
                                                    Reader r{data, s.payload, s.payload + s.size};
                                                    r.u8(); r.skip(3);
                                                    const uint32_t n = r.u32();
                                                    if (n > kMaxSttsEntries) {
                                                        file.status = Status::Unsupported;
                                                        file.error = "stts holds more runs than this parser reads";
                                                        return file;
                                                    }
                                                    for (uint32_t k = 0; k < n && !r.bad; ++k) {
                                                        const uint32_t count = r.u32();
                                                        const uint32_t delta = r.u32();
                                                        if (count == 0) {
                                                            file.status = Status::Malformed;
                                                            file.error = "stts has a run of zero samples";
                                                            return file;
                                                        }
                                                        stts.push_back({count, delta});
                                                    }
                                                    if (r.bad) {
                                                        file.status = Status::Malformed;
                                                        file.error = "stts runs out of bytes";
                                                        return file;
                                                    }
                                                } else if (s.type == "stsc") {
                                                    Reader r{data, s.payload, s.payload + s.size};
                                                    r.u8(); r.skip(3);
                                                    const uint32_t n = r.u32();
                                                    if (n > kMaxStscEntries) {
                                                        file.status = Status::Unsupported;
                                                        file.error = "stsc holds more runs than this parser reads";
                                                        return file;
                                                    }
                                                    uint32_t last_first = 0;
                                                    for (uint32_t k = 0; k < n && !r.bad; ++k) {
                                                        const uint32_t first = r.u32();
                                                        const uint32_t per = r.u32();
                                                        r.skip(4);           // sample description index
                                                        if (per == 0) {
                                                            file.status = Status::Malformed;
                                                            file.error = "stsc has a run of zero samples per chunk";
                                                            return file;
                                                        }
                                                        if (first <= last_first) {
                                                            file.status = Status::Malformed;
                                                            file.error = "stsc runs are not increasing";
                                                            return file;
                                                        }
                                                        last_first = first;
                                                        stsc.push_back({first, per});
                                                    }
                                                    if (r.bad) {
                                                        file.status = Status::Malformed;
                                                        file.error = "stsc runs out of bytes";
                                                        return file;
                                                    }
                                                } else if (s.type == "stsz") {
                                                    Reader r{data, s.payload, s.payload + s.size};
                                                    r.u8(); r.skip(3);
                                                    uniform_sample_size = r.u32();
                                                    declared_sample_count = r.u32();
                                                    if (uniform_sample_size == 0 && declared_sample_count > kMaxSamples) {
                                                        file.status = Status::Unsupported;
                                                        file.error = "stsz holds more samples than this parser reads";
                                                        return file;
                                                    }
                                                    if (uniform_sample_size == 0) {
                                                        sample_sizes.reserve(declared_sample_count);
                                                        for (uint32_t k = 0; k < declared_sample_count && !r.bad; ++k) {
                                                            const uint32_t sz = r.u32();
                                                            if (sz == 0) {
                                                                file.status = Status::Malformed;
                                                                file.error = "stsz holds a zero-sized sample";
                                                                return file;
                                                            }
                                                            sample_sizes.push_back(sz);
                                                        }
                                                        if (r.bad) {
                                                            file.status = Status::Malformed;
                                                            file.error = "stsz runs out of bytes";
                                                            return file;
                                                        }
                                                    }
                                                } else if (s.type == "stco" || s.type == "co64") {
                                                    Reader r{data, s.payload, s.payload + s.size};
                                                    r.u8(); r.skip(3);
                                                    const uint32_t n = r.u32();
                                                    if (n > kMaxStcoEntries) {
                                                        file.status = Status::Unsupported;
                                                        file.error = "the chunk offset table holds more entries than this parser reads";
                                                        return file;
                                                    }
                                                    for (uint32_t k = 0; k < n && !r.bad; ++k) {
                                                        const uint64_t off = (s.type == "co64") ? r.u64() : r.u32();
                                                        chunk_offsets.push_back(off);
                                                    }
                                                    if (r.bad) {
                                                        file.status = Status::Malformed;
                                                        file.error = "the chunk offset table runs out of bytes";
                                                        return file;
                                                    }
                                                } else if (s.type == "ctts") {
                                                    Reader r{data, s.payload, s.payload + s.size};
                                                    const uint8_t version = r.u8();
                                                    r.skip(3);
                                                    const uint32_t n = r.u32();
                                                    if (n > kMaxSttsEntries) {
                                                        file.status = Status::Unsupported;
                                                        file.error = "ctts holds more runs than this parser reads";
                                                        return file;
                                                    }
                                                    for (uint32_t k = 0; k < n && !r.bad; ++k) {
                                                        const uint32_t count = r.u32();
                                                        int32_t offset;
                                                        if (version == 0) {
                                                            offset = int32_t(r.u32());
                                                        } else {
                                                            offset = int32_t(r.u32());  // signed in v1
                                                        }
                                                        if (count == 0) {
                                                            file.status = Status::Malformed;
                                                            file.error = "ctts has a run of zero samples";
                                                            return file;
                                                        }
                                                        ctts.push_back({count, offset});
                                                    }
                                                    if (r.bad) {
                                                        file.status = Status::Malformed;
                                                        file.error = "ctts runs out of bytes";
                                                        return file;
                                                    }
                                                }
                                                spos = s.payload + s.size;
                                            }
                                        }
                                        ipos = i.payload + i.size;
                                    }
                                }
                                dpos = d.payload + d.size;
                            }
                        }
                        tpos = t.payload + t.size;
                    }

                    // --- the sample description's fields, once the walk is done
                    if (have_stsd) {
                        track.codec_fourcc = stsd_entry_type;
                        if (track.is_audio) {
                            // 6 reserved bytes + 2-byte data reference index,
                            // then the sound sample description proper.
                            if (stsd_entry_size < 8 + 6 + 2) {
                                file.status = Status::Malformed;
                                file.error = "the sound sample description is too small to hold its own header";
                                return file;
                            }
                            if (!read_sound_description(data, stsd_entry_payload + 8,
                                                        stsd_entry_size - 8, stsd_entry_type, track)) {
                                file.status = Status::Malformed;
                                file.error = "the sound sample description does not hold its declared fields";
                                return file;
                            }
                            // The `pcmC` box, for `ipcm`/`fpcm`.
                            if (stsd_entry_type == "ipcm" || stsd_entry_type == "fpcm") {
                                std::size_t ppos = stsd_entry_payload + 8 + 20;  // after the sound description's fields
                                while (ppos + 8 <= stsd_entry_payload + stsd_entry_size) {
                                    Box p;
                                    std::string perr;
                                    if (!read_box(data, ppos, stsd_entry_payload + stsd_entry_size, p, perr)) break;
                                    if (p.type == "pcmC") {
                                        Reader r{data, p.payload, p.payload + p.size};
                                        r.u8(); r.skip(3);
                                        track.pcm_big_endian = (r.u8() & 1) != 0;
                                        track.pcm_sample_size = r.u8();
                                        track.has_pcm_c = !r.bad;
                                        break;
                                    }
                                    ppos = p.payload + p.size;
                                }
                            }
                        }
                    }

                    // --- assemble the sample table
                    if (have_mdhd && have_hdlr && have_stsd &&
                        (!chunk_offsets.empty() || (!stsc.empty() && uniform_sample_size != 0))) {
                        if (chunk_offsets.empty()) {
                            file.status = Status::Malformed;
                            file.error = "the track has a sample table but no chunk offsets";
                            return file;
                        }
                        if (stsc.empty()) {
                            file.status = Status::Malformed;
                            file.error = "the track has a sample table but no sample-to-chunk runs";
                            return file;
                        }
                        // Samples per chunk, run by run.
                        std::size_t sample_index = 0;
                        std::size_t total_bytes = 0;
                        std::size_t stts_run = 0, stts_left = 0;
                        uint32_t stts_delta = 0;
                        std::size_t ctts_run = 0, ctts_left = 0;
                        int32_t ctts_offset = 0;
                        for (std::size_t c = 0; c < chunk_offsets.size(); ++c) {
                            // The stsc run this chunk belongs to.
                            std::size_t per = 0;
                            for (std::size_t k = stsc.size(); k > 0; --k) {
                                if (stsc[k - 1].first_chunk <= c + 1) { per = stsc[k - 1].samples_per_chunk; break; }
                            }
                            if (per == 0) {
                                file.status = Status::Malformed;
                                file.error = "a chunk is claimed by no sample-to-chunk run";
                                return file;
                            }
                            uint64_t offset = chunk_offsets[c];
                            for (uint32_t k = 0; k < per; ++k) {
                                uint32_t sz = uniform_sample_size;
                                if (sz == 0) {
                                    if (sample_index >= sample_sizes.size()) {
                                        file.status = Status::Malformed;
                                        file.error = "the sample table names more samples than stsz sizes";
                                        return file;
                                    }
                                    sz = sample_sizes[sample_index];
                                }
                                if (sz == 0) {
                                    file.status = Status::Malformed;
                                    file.error = "a sample holds no bytes";
                                    return file;
                                }
                                if (offset + sz > size) {
                                    file.status = Status::Malformed;
                                    file.error = "a sample's bytes run past the file";
                                    return file;
                                }
                                // Duration from the stts runs.
                                if (stts_left == 0) {
                                    if (stts_run >= stts.size()) {
                                        // Past the runs: ISO lets the last delta repeat.
                                        stts_delta = stts.empty() ? 0 : stts.back().delta;
                                    } else {
                                        stts_left = stts[stts_run].count;
                                        stts_delta = stts[stts_run].delta;
                                        ++stts_run;
                                    }
                                }
                                --stts_left;
                                // Composition offset from the ctts runs, when present.
                                if (!ctts.empty()) {
                                    if (ctts_left == 0) {
                                        if (ctts_run < ctts.size()) {
                                            ctts_left = ctts[ctts_run].count;
                                            ctts_offset = ctts[ctts_run].offset;
                                            ++ctts_run;
                                        }
                                    }
                                    if (ctts_left > 0) --ctts_left;
                                }
                                total_bytes += sz;
                                if (total_bytes > kMaxSampleTableBytes) {
                                    file.status = Status::Unsupported;
                                    file.error = "the track's samples hold more bytes than this parser reads";
                                    return file;
                                }
                                track.samples.push_back({offset, sz, stts_delta,
                                                         ctts.empty() ? 0 : ctts_offset});
                                ++sample_index;
                                if (sample_index > kMaxSamples) {
                                    file.status = Status::Unsupported;
                                    file.error = "the track holds more samples than this parser reads";
                                    return file;
                                }
                                offset += sz;
                            }
                        }
                        if (uniform_sample_size == 0 && sample_index != sample_sizes.size()) {
                            file.status = Status::Malformed;
                            file.error = "stsz sizes more samples than the chunks hold";
                            return file;
                        }
                        if (uniform_sample_size != 0 && sample_index != declared_sample_count) {
                            file.status = Status::Malformed;
                            file.error = "stsz declares a sample count the chunks do not hold";
                            return file;
                        }
                        file.tracks.push_back(std::move(track));
                    } else if (have_mdhd || have_hdlr || have_stsd) {
                        // A track whose sample table is incomplete: refused
                        // with the piece that is missing, not skipped.
                        file.status = Status::Malformed;
                        file.error = std::string("the track's sample table is incomplete (") +
                                     (have_mdhd ? "" : "no mdhd, ") +
                                     (have_hdlr ? "" : "no hdlr, ") +
                                     (have_stsd ? "" : "no stsd") + ")";
                        return file;
                    }
                }
                mpos = m.payload + m.size;
            }
        }
        pos = box.payload + box.size;
    }

    if (have_fragment) {
        file.status = Status::Unsupported;
        file.error = "the file carries movie fragments (moof), which this parser does not read";
        return file;
    }
    if (!have_moov) {
        file.status = Status::NotMp4;
        file.error = "the file carries no moov box, so no sample table exists";
        return file;
    }
    if (file.tracks.empty()) {
        file.status = Status::Malformed;
        file.error = "the moov holds no readable track";
        return file;
    }
    file.status = Status::Ok;
    return file;
}

bool Mp4Container::decode_pcm_track(const Track& track, const uint8_t* data,
                                    std::size_t size, WavAudio& out, std::string& error) {
    out = WavAudio{};
    if (!track.is_pcm()) {
        error = "the track's codec is '" + track.codec_fourcc +
                "', which is not plain PCM, and no compressed codec is read here";
        return false;
    }
    if (track.samples.empty()) {
        error = "the track holds no samples";
        return false;
    }
    uint16_t bits = track.bits_per_sample;
    bool big_endian = false;
    bool is_unsigned = false;
    if (track.codec_fourcc == "twos") { bits = 16; big_endian = true; }
    else if (track.codec_fourcc == "sowt") { bits = 16; }
    else if (track.codec_fourcc == "raw ") { bits = 8; is_unsigned = true; }
    else if (track.codec_fourcc == "lpcm") {
        if (bits == 0) {
            error = "the lpcm sample description names no readable width (float lpcm is not read here)";
            return false;
        }
        big_endian = true;   // QuickTime lpcm is big-endian unless flagged otherwise
    } else if (track.codec_fourcc == "ipcm" || track.codec_fourcc == "fpcm") {
        if (!track.has_pcm_c) {
            error = "the ipcm entry carries no pcmC box, so its width and endianness are nowhere";
            return false;
        }
        bits = track.pcm_sample_size;
        big_endian = track.pcm_big_endian;
    }
    if (bits != 8 && bits != 16 && bits != 24 && bits != 32) {
        error = "the PCM width " + std::to_string(bits) + " is not one this parser reads";
        return false;
    }
    const std::size_t bytes_per_sample = std::size_t(bits / 8);
    const uint16_t channels = track.num_channels ? track.num_channels : 1;
    if (channels > 32) {
        error = "the track holds more channels than this parser reads";
        return false;
    }
    const std::size_t frames = track.samples.size();
    if (frames > kMaxPcmFrames / channels) {
        error = "the track's samples exceed the sample budget";
        return false;
    }
    out.sample_rate = track.sample_rate ? track.sample_rate : track.timescale;
    out.num_channels = channels;
    out.bits_per_sample = bits;
    out.num_frames = frames;
    out.duration_seconds = track.timescale
        ? double(track.duration_in_timescale) / double(track.timescale)
        : 0.0;
    out.channels.assign(channels, std::vector<float>(frames, 0.0f));
    std::size_t i = 0;
    for (const auto& s : track.samples) {
        if (s.offset + std::size_t(bytes_per_sample) * channels > size) {
            error = "a sample's bytes run past the file";
            return false;
        }
        const uint8_t* p = data + s.offset;
        for (uint16_t ch = 0; ch < channels; ++ch, p += bytes_per_sample) {
            uint32_t v = 0;
            for (std::size_t b = 0; b < bytes_per_sample; ++b) {
                v = (v << 8) | (big_endian ? p[b] : p[bytes_per_sample - 1 - b]);
            }
            float f;
            if (bits == 8) {
                f = (is_unsigned ? (int(v) - 128) : int(v)) / 128.0f;
            } else if (bits == 16) {
                const int16_t sv = int16_t(uint16_t(v & 0xFFFF));
                f = float(sv) / 32768.0f;
            } else if (bits == 24) {
                const int32_t sv = int32_t(v & 0xFFFFFF) - (int32_t(v & 0x800000) ? 0x1000000 : 0);
                f = float(sv) / 8388608.0f;
            } else {
                const int32_t sv = int32_t(v);
                f = float(sv) / 2147483648.0f;
            }
            out.channels[ch][i] = std::isfinite(f) ? f : 0.0f;
        }
        ++i;
    }
    return true;
}

} // namespace litebird
