// Phase 1591: the MPEG program stream demuxes to packs, streams and
// PES samples.
//
// Two fixtures are real ffmpeg-muxed bytes (generated with PyAV's
// bundled ffmpeg, trimmed to their first pack, graded here against
// the pts/dts/positions that ffmpeg's own demuxer reports for them):
// an MPEG-1-pack stream (`mpeg` format) and an MPEG-2-pack one
// (`vob` format) — the pack and PES header dialects differ and both
// are read. The rest are built here from the specification's tables
// (ISO/IEC 13818-1 §2.5 and ISO/IEC 11172-1 §2.3/§2.4): pack headers
// by bit, a system header, a program stream map, MPEG-1 and MPEG-2
// PES headers, padding and private-stream packets, and the refusals
// a damaged stream meets. The unit suites read no files.
namespace {

using PsBytes = std::vector<uint8_t>;

uint32_t crc32_mpeg_ps(const uint8_t* data, std::size_t size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= static_cast<uint32_t>(data[i]) << 24;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : crc << 1;
        }
    }
    return crc;
}

void append_u16_ps(PsBytes& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value & 0xFF));
}

void append_u32_ps(PsBytes& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>(value >> 24));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(value & 0xFF));
}

void append_pts_ps(PsBytes& out, uint8_t prefix, uint64_t value) {
    out.push_back(static_cast<uint8_t>((prefix << 4) | (((value >> 30) & 0x07) << 1) | 0x01));
    out.push_back(static_cast<uint8_t>((value >> 22) & 0xFF));
    out.push_back(static_cast<uint8_t>(((value >> 15) & 0x7F) << 1 | 0x01));
    out.push_back(static_cast<uint8_t>((value >> 7) & 0xFF));
    out.push_back(static_cast<uint8_t>(((value & 0x7F) << 1) | 0x01));
}

/// MSB-first bit writer for the pack and system headers, whose fields
/// are not byte-aligned.
struct BitWriterPs {
    PsBytes out;
    uint32_t acc = 0;
    unsigned nbits = 0;
    void put(uint32_t value, unsigned count) {
        for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
            acc = (acc << 1) | ((value >> i) & 1u);
            ++nbits;
            if (nbits == 8) {
                out.push_back(static_cast<uint8_t>(acc));
                acc = 0;
                nbits = 0;
            }
        }
    }
    void flush() {
        if (nbits != 0) {
            out.push_back(static_cast<uint8_t>(acc << (8 - nbits)));
            acc = 0;
            nbits = 0;
        }
    }
};

PsBytes pack_mpeg2_ps(uint64_t scr, uint32_t scr_ext, uint32_t mux_rate, uint32_t stuffing) {
    BitWriterPs w;
    w.put(0x000001BA, 32);
    w.put(0x1, 2);
    w.put(static_cast<uint32_t>(scr >> 30) & 0x07, 3);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr >> 15) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(scr_ext & 0x1FF, 9);
    w.put(1, 1);
    w.put(mux_rate & 0x3FFFFF, 22);
    w.put(1, 1);
    w.put(1, 1);
    w.put(0x1F, 5);
    w.put(stuffing & 0x07, 3);
    w.flush();
    for (uint32_t i = 0; i < stuffing; ++i) w.out.push_back(0xFF);
    return w.out;
}

PsBytes pack_mpeg1_ps(uint64_t scr, uint32_t mux_rate) {
    BitWriterPs w;
    w.put(0x000001BA, 32);
    w.put(0x2, 4);
    w.put(static_cast<uint32_t>(scr >> 30) & 0x07, 3);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr >> 15) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(static_cast<uint32_t>(scr) & 0x7FFF, 15);
    w.put(1, 1);
    w.put(1, 1);
    w.put(mux_rate & 0x3FFFFF, 22);
    w.put(1, 1);
    w.flush();
    return w.out;
}

struct SystemEntryPs {
    uint8_t stream_id;
    uint32_t scale;
    uint32_t size;
};

PsBytes system_header_ps(uint32_t rate_bound, unsigned audio_bound, unsigned video_bound,
                         const std::vector<SystemEntryPs>& entries) {
    const std::size_t body_bytes = 6 + 3 * entries.size();
    BitWriterPs w;
    w.put(0x000001BB, 32);
    w.put(static_cast<uint32_t>(body_bytes), 16);
    w.put(1, 1);
    w.put(rate_bound & 0x3FFFFF, 22);
    w.put(1, 1);
    w.put(audio_bound & 0x3F, 6);
    w.put(0, 1); // fixed flag
    w.put(0, 1); // CSPS flag
    w.put(0, 1); // audio lock
    w.put(0, 1); // video lock
    w.put(1, 1);
    w.put(video_bound & 0x1F, 5);
    w.put(0, 1); // packet rate restriction
    w.put(0x7F, 7);
    for (const auto& entry : entries) {
        w.put(entry.stream_id, 8);
        w.put(3, 2);
        w.put(entry.scale & 1, 1);
        w.put(entry.size & 0x1FFF, 13);
    }
    w.flush();
    return w.out;
}

PsBytes psm_ps(const std::vector<std::pair<uint8_t, uint8_t>>& entries, int version, bool current) {
    PsBytes body;
    body.push_back(static_cast<uint8_t>((current ? 0x80 : 0x00) | (version & 0x1F)));
    body.push_back(0xFF); // reserved bits and the marker bit
    append_u16_ps(body, 0); // program stream info length: none
    append_u16_ps(body, static_cast<uint16_t>(entries.size() * 4));
    for (const auto& entry : entries) {
        body.push_back(entry.first);
        body.push_back(entry.second);
        append_u16_ps(body, 0); // elementary stream info length: none
    }
    PsBytes section = {0x00, 0x00, 0x01, 0xBC};
    append_u16_ps(section, static_cast<uint16_t>(body.size() + 4));
    const std::size_t crc_begin = section.size();
    section.insert(section.end(), body.begin(), body.end());
    append_u32_ps(section, crc32_mpeg_ps(section.data() + crc_begin - 2, section.size() - (crc_begin - 2)));
    return section;
}

PsBytes pes_mpeg2_ps(uint8_t stream_id, const PsBytes& coded, bool has_pts, uint64_t pts,
                     bool has_dts, uint64_t dts) {
    PsBytes stamps;
    if (has_pts) append_pts_ps(stamps, has_dts ? 0x3 : 0x2, pts);
    if (has_dts) append_pts_ps(stamps, 0x1, dts);
    PsBytes pes = {0x00, 0x00, 0x01, stream_id};
    append_u16_ps(pes, static_cast<uint16_t>(3 + stamps.size() + coded.size()));
    pes.push_back(0x80);
    pes.push_back(static_cast<uint8_t>((has_pts ? 0x80 : 0x00) | (has_dts ? 0x40 : 0x00)));
    pes.push_back(static_cast<uint8_t>(stamps.size()));
    pes.insert(pes.end(), stamps.begin(), stamps.end());
    pes.insert(pes.end(), coded.begin(), coded.end());
    return pes;
}

PsBytes pes_mpeg1_ps(uint8_t stream_id, const PsBytes& coded, bool has_pts, uint64_t pts,
                     bool has_dts, uint64_t dts, unsigned stuffing, bool buffer_field) {
    PsBytes pes = {0x00, 0x00, 0x01, stream_id};
    PsBytes header;
    for (unsigned i = 0; i < stuffing; ++i) header.push_back(0xFF);
    if (buffer_field) {
        header.push_back(0x40); // '01', scale 0, buffer size high bits 0
        header.push_back(0x00);
    }
    if (has_pts) {
        append_pts_ps(header, has_dts ? 0x3 : 0x2, pts);
        if (has_dts) append_pts_ps(header, 0x1, dts);
    } else {
        header.push_back(0x0F);
    }
    append_u16_ps(pes, static_cast<uint16_t>(header.size() + coded.size()));
    pes.insert(pes.end(), header.begin(), header.end());
    pes.insert(pes.end(), coded.begin(), coded.end());
    return pes;
}

PsBytes padding_ps(std::size_t length) {
    PsBytes packet = {0x00, 0x00, 0x01, 0xBE};
    append_u16_ps(packet, static_cast<uint16_t>(length));
    packet.insert(packet.end(), length, 0xFF);
    return packet;
}

PsBytes private2_ps(const PsBytes& data) {
    PsBytes packet = {0x00, 0x00, 0x01, 0xBF};
    append_u16_ps(packet, static_cast<uint16_t>(data.size()));
    packet.insert(packet.end(), data.begin(), data.end());
    return packet;
}

PsBytes unhex_ps(const char* hex) {
    const size_t n = std::strlen(hex);
    PsBytes out;
    out.reserve(n / 2);
    for (size_t i = 0; i + 1 < n; i += 2) {
        auto value = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            return c - 'A' + 10;
        };
        out.push_back(static_cast<uint8_t>((value(hex[i]) << 4) | value(hex[i + 1])));
    }
    return out;
}

// ffmpeg-muxed (PyAV, `mpeg` format with an MPEG-1 video stream):
// the first pack — pack header, system header, the first video PES
// packet whole (length 1414). FFmpeg's demuxer reads that PES at
// offset 30 with pts 48600 and dts 45000.
static const char kRefMpeg1Pack[] =
    "000001ba2100010001a1a1ad000001bb000ca1a1ad0421ffe0e0e6c0c020000001e005863100037bb11100035f910000"
    "01b308006013ffffe048000001b80008004000000100000ffff80000010113e1d29488b94a5222e529488b94a5222e52"
    "9488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222000000103"
    "13e1d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e52"
    "9488b94a5222e529488b94a522200000010513e1d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a5"
    "222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a52220000001000057fff88000000101127063"
    "8000000103127063800000010512706380000001000097fff88000000101127063800000010312706380000001051270"
    "63800000010000d7fff880000001011270638000000103127063800000010512706380000001000117fff88000000101"
    "1270638000000103127063800000010512706380000001000157fff88000000101127063800000010312706380000001"
    "0512706380000001000197fff8800000010112706380000001031270638000000105127063800000010001d7fff88000"
    "0001011270638000000103127063800000010512706380000001000217fff88000000101127063800000010312706380"
    "0000010512706380000001000257fff880000001011270638000000103127063800000010512706380000001000297ff"
    "f8800000010112706380000001031270638000000105127063800000010002d7fff88000000101127063800000010312"
    "7063800000010512706380000001b308006013ffffe048000001b80008060000000100000ffff80000010113e1d29488"
    "b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a52"
    "22e529488b94a522200000010313e1d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488"
    "b94a5222e529488b94a5222e529488b94a5222e529488b94a522200000010513e1d29488b94a5222e529488b94a5222e"
    "529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a52220000001"
    "000057fff880000001011270638000000103127063800000010512706380000001000097fff880000001011270638000"
    "0001031270638000000105127063800000010000d7fff880000001011270638000000103127063800000010512706380"
    "000001000117fff880000001011270638000000103127063800000010512706380000001000157fff880000001011270"
    "638000000103127063800000010512706380000001000197fff880000001011270638000000103127063800000010512"
    "7063800000010001d7fff880000001011270638000000103127063800000010512706380000001000217fff880000001"
    "011270638000000103127063800000010512706380000001000257fff880000001011270638000000103127063800000"
    "010512706380000001000297fff8800000010112706380000001031270638000000105127063800000010002d7fff880"
    "000001011270638000000103127063800000010512706380000001b308006013ffffe048000001b800080c0000000100"
    "000ffff80000010113e1d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e5"
    "29488b94a5222e529488b94a5222e529488b94a522200000010313e1d29488b94a5222e529488b94a5222e529488b94a"
    "5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a522200000010513e1d294"
    "88b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a5222e529488b94a"
    "5222e529488b94a52220"
;
// ffmpeg-muxed (PyAV, `vob` format with an MPEG-2 video stream): the
// first pack likewise — MPEG-2 pack header, system header, the first
// video PES whole (length 820). FFmpeg's demuxer reads it at offset
// 32 with pts 48600 and dts 45000.
static const char kRefMpeg2Pack[] =
    "000001ba44000400040143378bf8000001bb000ca19bc50421ffe0e0e6bdc020000001e0033480c10e3100037bb11100"
    "035f911060e6ff000001b308006023ffffe048000001b5148a00010000000001b80008004000000100000ffff8000001"
    "b58ffff341800000010113e1d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a522200000010213e1"
    "d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a522200000010313e1d29488b94a5222e529488b94"
    "a5222e529488b94a5222e529488b94a522200000010413e1d29488b94a5222e529488b94a5222e529488b94a5222e529"
    "488b94a522200000010513e1d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a522200000010613e1"
    "d29488b94a5222e529488b94a5222e529488b94a5222e529488b94a52220000001000057fffb80000001b5811ff34180"
    "0000010112711c0000010212711c0000010312711c0000010412711c0000010512711c0000010612711c000001000097"
    "fffb80000001b5811ff341800000010112711c0000010212711c0000010312711c0000010412711c0000010512711c00"
    "00010612711c0000010000d7fffb80000001b5811ff341800000010112711c0000010212711c0000010312711c000001"
    "0412711c0000010512711c0000010612711c000001000117fffb80000001b5811ff341800000010112711c0000010212"
    "711c0000010312711c0000010412711c0000010512711c0000010612711c000001000157fffb80000001b5811ff34180"
    "0000010112711c0000010212711c0000010312711c0000010412711c0000010512711c0000010612711c000001000197"
    "fffb80000001b5811ff341800000010112711c0000010212711c0000010312711c0000010412711c0000010512711c00"
    "00010612711c0000010001d7fffb80000001b5811ff341800000010112711c0000010212711c0000010312711c000001"
    "0412711c0000010512711c0000010612711c000001000217fffb80000001b5811ff341800000010112711c0000010212"
    "711c0000010312711c0000010412711c0000010512711c0000010612711c000001000257fffb80000001b5811ff34180"
    "0000010112711c0000010212711c0000010312711c0000010412711c0000010512711c0000010612711c"
;

} // namespace

TEST(the_mpeg_program_stream_demuxes_to_packs_streams_and_pes_samples) {
    using namespace litebird;

    const char* check = "123456789";
    assert(crc32_mpeg_ps(reinterpret_cast<const uint8_t*>(check), 9) == 0x0376E6E7u);

    // The two real packs, one per pack dialect.
    {
        const auto bytes = unhex_ps(kRefMpeg1Pack);
        assert(MpegPsContainer::looks_like_mpegps(bytes.data(), bytes.size()));
        const auto file = MpegPsContainer::parse(bytes.data(), bytes.size());
        assert(file.status == MpegPsContainer::Status::Ok);
        assert(file.pack_count == 1 && file.pack_count_mpeg1 == 1 && file.pack_count_mpeg2 == 0);
        assert(file.mux_rate == 1102038);
        assert(file.has_first_scr && file.first_scr == 0 && file.last_scr == 0);
        assert(file.system_header_count == 1);
        assert(file.system_rate_bound == 1102038);
        assert(file.audio_bound == 1 && file.video_bound == 1);
        assert(!file.has_psm);
        assert(file.tracks.size() == 1);
        const auto& track = file.tracks[0];
        assert(track.stream_id == 0xE0);
        assert(track.kind == MpegPsContainer::TrackKind::Video);
        assert(track.codec_name == "video stream");
        assert(track.has_buffer_bound && track.buffer_bound_scale == 1 && track.buffer_size_bound == 230);
        assert(track.samples.size() == 1);
        assert(track.samples[0].offset == 30);
        assert(track.samples[0].pes_size == 1420);
        assert(track.samples[0].payload_size == 1404);
        assert(track.samples[0].has_pts && track.samples[0].pts == 48600);
        assert(track.samples[0].has_dts && track.samples[0].dts == 45000);
    }
    {
        const auto bytes = unhex_ps(kRefMpeg2Pack);
        assert(MpegPsContainer::looks_like_mpegps(bytes.data(), bytes.size()));
        const auto file = MpegPsContainer::parse(bytes.data(), bytes.size());
        assert(file.status == MpegPsContainer::Status::Ok);
        assert(file.pack_count == 1 && file.pack_count_mpeg1 == 0 && file.pack_count_mpeg2 == 1);
        assert(file.mux_rate == 1101282);
        assert(file.system_rate_bound == 1101282);
        assert(file.audio_bound == 1 && file.video_bound == 1);
        assert(file.tracks.size() == 1);
        const auto& track = file.tracks[0];
        assert(track.stream_id == 0xE0);
        assert(track.kind == MpegPsContainer::TrackKind::Video);
        assert(track.has_buffer_bound && track.buffer_bound_scale == 1 && track.buffer_size_bound == 230);
        assert(track.samples.size() == 1);
        assert(track.samples[0].offset == 32);
        assert(track.samples[0].pes_size == 826);
        assert(track.samples[0].payload_size == 803);
        assert(track.samples[0].has_pts && track.samples[0].pts == 48600);
        assert(track.samples[0].has_dts && track.samples[0].dts == 45000);
    }

    // A crafted MPEG-2 stream: pack, system header, PSM, an MPEG-2
    // video PES, padding, an MPEG-1 audio PES (stuffing and a buffer
    // field before its PTS), a private stream 2 packet skipped, an
    // MPEG-1 private-stream-1 PES with the 0x0F terminator, a second
    // pack, a stamp-less audio PES, and the program end code.
    PsBytes stream;
    auto append_at = [&](const PsBytes& chunk) {
        const uint64_t offset = stream.size();
        stream.insert(stream.end(), chunk.begin(), chunk.end());
        return offset;
    };
    append_at(pack_mpeg2_ps(90000, 0, 100000, 3));
    append_at(system_header_ps(100000, 1, 1, {{0xE0, 1, 230}, {0xC0, 0, 32}}));
    append_at(psm_ps({{0x1B, 0xE0}, {0x03, 0xC0}}, 0, true));
    const uint64_t video_offset = append_at(pes_mpeg2_ps(0xE0, PsBytes(40, 0xAB), true, 180000, true, 180000));
    append_at(padding_ps(7));
    const uint64_t audio_offset = append_at(pes_mpeg1_ps(0xC0, PsBytes(20, 0xCD), true, 179000, false, 0, 2, true));
    append_at(private2_ps(PsBytes(5, 0x77)));
    const uint64_t private_offset = append_at(pes_mpeg1_ps(0xBD, PsBytes(4, 0xEF), false, 0, false, 0, 0, false));
    append_at(pack_mpeg2_ps(270000, 0, 100000, 0));
    const uint64_t audio2_offset = append_at(pes_mpeg2_ps(0xC0, PsBytes(10, 0x42), false, 0, false, 0));
    append_at(PsBytes({0x00, 0x00, 0x01, 0xB9}));

    const auto file = MpegPsContainer::parse(stream.data(), stream.size());
    assert(file.status == MpegPsContainer::Status::Ok);
    assert(file.pack_count == 2 && file.pack_count_mpeg2 == 2 && file.pack_count_mpeg1 == 0);
    assert(file.mux_rate == 100000);
    assert(file.has_first_scr && file.first_scr == 90000 && file.last_scr == 270000);
    assert(file.system_header_count == 1);
    assert(file.system_rate_bound == 100000 && file.audio_bound == 1 && file.video_bound == 1);
    assert(file.padding_bytes == 7);
    assert(file.has_psm && file.psm_version == 0);
    assert(file.tracks.size() == 3);

    const auto& video = file.tracks[0];
    assert(video.stream_id == 0xE0);
    assert(video.kind == MpegPsContainer::TrackKind::Video);
    assert(video.codec_name == "H.264 video");
    assert(video.has_buffer_bound && video.buffer_bound_scale == 1 && video.buffer_size_bound == 230);
    assert(video.samples.size() == 1);
    assert(video.samples[0].offset == video_offset);
    assert(video.samples[0].pes_size == 6 + 3 + 10 + 40);
    assert(video.samples[0].payload_size == 40);
    assert(video.samples[0].has_pts && video.samples[0].pts == 180000);
    assert(video.samples[0].has_dts && video.samples[0].dts == 180000);

    const auto& audio = file.tracks[1];
    assert(audio.stream_id == 0xC0);
    assert(audio.kind == MpegPsContainer::TrackKind::Audio);
    assert(audio.codec_name == "MPEG-1 audio");
    assert(audio.has_buffer_bound && audio.buffer_bound_scale == 0 && audio.buffer_size_bound == 32);
    assert(audio.samples.size() == 2);
    assert(audio.samples[0].offset == audio_offset);
    assert(audio.samples[0].pes_size == 6 + 2 + 2 + 5 + 20);
    assert(audio.samples[0].payload_size == 20);
    assert(audio.samples[0].has_pts && audio.samples[0].pts == 179000);
    assert(!audio.samples[0].has_dts);
    assert(audio.samples[1].offset == audio2_offset);
    assert(audio.samples[1].pes_size == 6 + 3 + 10);
    assert(audio.samples[1].payload_size == 10);
    assert(!audio.samples[1].has_pts && !audio.samples[1].has_dts);

    const auto& private_stream = file.tracks[2];
    assert(private_stream.stream_id == 0xBD);
    assert(private_stream.kind == MpegPsContainer::TrackKind::Data);
    assert(private_stream.codec_name == "private stream 1");
    assert(private_stream.samples.size() == 1);
    assert(private_stream.samples[0].offset == private_offset);
    assert(private_stream.samples[0].pes_size == 6 + 1 + 4);
    assert(private_stream.samples[0].payload_size == 4);
    assert(!private_stream.samples[0].has_pts);

    // A crafted MPEG-1 pack with an MPEG-1 audio PES and no map: the
    // track is named by its stream id's range.
    {
        PsBytes mpeg1;
        const PsBytes mpeg1_pack = pack_mpeg1_ps(123456, 777);
        mpeg1.insert(mpeg1.end(), mpeg1_pack.begin(), mpeg1_pack.end());
        const PsBytes pes = pes_mpeg1_ps(0xC0, PsBytes(5, 0x11), true, 999, false, 0, 0, false);
        mpeg1.insert(mpeg1.end(), pes.begin(), pes.end());
        const auto parsed = MpegPsContainer::parse(mpeg1.data(), mpeg1.size());
        assert(parsed.status == MpegPsContainer::Status::Ok);
        assert(parsed.pack_count == 1 && parsed.pack_count_mpeg1 == 1);
        assert(parsed.mux_rate == 777 && parsed.first_scr == 123456);
        assert(parsed.tracks.size() == 1);
        assert(parsed.tracks[0].codec_name == "audio stream");
        assert(parsed.tracks[0].samples.size() == 1);
        assert(parsed.tracks[0].samples[0].has_pts && parsed.tracks[0].samples[0].pts == 999);
        assert(parsed.tracks[0].samples[0].payload_size == 5);
    }

    // A pack header with a cleared marker bit: Malformed.
    {
        PsBytes bad = pack_mpeg2_ps(90000, 0, 100000, 0);
        bad[4] = static_cast<uint8_t>(bad[4] & ~0x04);
        const auto parsed = MpegPsContainer::parse(bad.data(), bad.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("marker bit") != std::string::npos);
    }

    // A pack header cut short: Malformed.
    {
        PsBytes cut = pack_mpeg2_ps(90000, 0, 100000, 0);
        cut.resize(8);
        assert(MpegPsContainer::looks_like_mpegps(cut.data(), cut.size()));
        const auto parsed = MpegPsContainer::parse(cut.data(), cut.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("truncated") != std::string::npos);
    }

    // An unbounded PES (length 0) at the file's end: Phase 1636 reads
    // it as one sample with no coded payload past its header.
    {
        PsBytes unbounded = pack_mpeg2_ps(90000, 0, 100000, 0);
        const PsBytes pes = {0x00, 0x00, 0x01, 0xE0, 0x00, 0x00, 0x80, 0x00, 0x00};
        unbounded.insert(unbounded.end(), pes.begin(), pes.end());
        const auto parsed = MpegPsContainer::parse(unbounded.data(), unbounded.size());
        assert(parsed.status == MpegPsContainer::Status::Ok);
        assert(parsed.tracks.size() == 1);
        assert(parsed.tracks[0].samples.size() == 1);
        assert(parsed.tracks[0].samples[0].unbounded);
        assert(parsed.tracks[0].samples[0].offset == 14);
        assert(parsed.tracks[0].samples[0].pes_size == 9);
        assert(parsed.tracks[0].samples[0].payload_size == 0);
        assert(!parsed.tracks[0].samples[0].has_pts);
    }

    // A PES cut past the file: Malformed.
    {
        PsBytes cut = pack_mpeg2_ps(90000, 0, 100000, 0);
        const PsBytes pes = pes_mpeg2_ps(0xE0, PsBytes(40, 0xAB), true, 1, false, 0);
        cut.insert(cut.end(), pes.begin(), pes.end() - 3);
        const auto parsed = MpegPsContainer::parse(cut.data(), cut.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("runs past the file") != std::string::npos);
    }

    // An MPEG-2 PES whose header_data_length overruns its packet:
    // Malformed.
    {
        PsBytes lying = pack_mpeg2_ps(90000, 0, 100000, 0);
        PsBytes pes = {0x00, 0x00, 0x01, 0xE0};
        append_u16_ps(pes, 3 + 5 + 4);
        pes.push_back(0x80);
        pes.push_back(0x80); // PTS flag
        pes.push_back(200);  // header_data_length: far past the packet
        append_pts_ps(pes, 0x2, 90000);
        const PsBytes filler(4, 0x55);
        pes.insert(pes.end(), filler.begin(), filler.end());
        lying.insert(lying.end(), pes.begin(), pes.end());
        const auto parsed = MpegPsContainer::parse(lying.data(), lying.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("runs past its PES packet") != std::string::npos);
    }

    // A stray byte between items: Malformed at its offset.
    {
        PsBytes stray = pack_mpeg2_ps(90000, 0, 100000, 0);
        stray.insert(stray.end(), {0x55, 0x55, 0x55, 0x55});
        const auto parsed = MpegPsContainer::parse(stray.data(), stray.size());
        assert(parsed.status == MpegPsContainer::Status::Malformed);
        assert(parsed.error.find("expected a start code at offset 14") != std::string::npos);
    }

    // Not a program stream at all, including a pack start code whose
    // next byte is neither pack dialect's identifier.
    {
        const uint8_t not_ps[] = {'p', 'l', 'a', 'i', 'n', 'l', 'y', ' '};
        assert(!MpegPsContainer::looks_like_mpegps(not_ps, sizeof(not_ps)));
        assert(MpegPsContainer::parse(not_ps, sizeof(not_ps)).status ==
               MpegPsContainer::Status::NotMpegPs);
        const uint8_t wrong_dialect[] = {0x00, 0x00, 0x01, 0xBA, 0x00, 0x00, 0x00, 0x00};
        assert(!MpegPsContainer::looks_like_mpegps(wrong_dialect, sizeof(wrong_dialect)));
        assert(MpegPsContainer::parse(wrong_dialect, sizeof(wrong_dialect)).status ==
               MpegPsContainer::Status::NotMpegPs);
    }
}
