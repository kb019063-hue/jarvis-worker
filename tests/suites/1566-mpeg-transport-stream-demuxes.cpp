// Phase 1566: the MPEG transport stream demuxes to programmes, tracks
// and PES samples.
//
// Fixtures are built here from the specification's own tables
// (ISO/IEC 13818-1): 188-byte packets, PAT/PMT sections with their
// CRC-32/MPEG, and PES packets with PTS/DTS stamps. The suite grades
// the packet layer alone — the programmes the tables name, the tracks
// their stream types identify, every PES sample located with its
// header and coded sizes and its stamps, a repeated PAT/PMT keeping
// the samples already handed to its tracks, and the refusals a damaged
// stream meets. The CRC builder is pinned to the algorithm's check
// value for "123456789" (0x0376E6E7), so the sections it hands the
// parser are the standard's bytes and not only this file's reading of
// them.
namespace {

using TsBytes = std::vector<uint8_t>;

uint32_t crc32_mpeg_ts(const uint8_t* data, std::size_t size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= static_cast<uint32_t>(data[i]) << 24;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : crc << 1;
        }
    }
    return crc;
}

void append_u16(TsBytes& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value & 0xFF));
}

/// One PSI section: table id, section length, the body the caller laid
/// down, and the CRC-32/MPEG over all of it.
TsBytes psi_section(uint8_t table_id, const TsBytes& body) {
    TsBytes section;
    section.push_back(table_id);
    const std::size_t section_length = body.size() + 4;
    section.push_back(static_cast<uint8_t>(0xC0 | ((section_length >> 8) & 0x0F)));
    section.push_back(static_cast<uint8_t>(section_length & 0xFF));
    section.insert(section.end(), body.begin(), body.end());
    const uint32_t crc = crc32_mpeg_ts(section.data(), section.size());
    section.push_back(static_cast<uint8_t>(crc >> 24));
    section.push_back(static_cast<uint8_t>((crc >> 16) & 0xFF));
    section.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));
    section.push_back(static_cast<uint8_t>(crc & 0xFF));
    return section;
}

void append_pts(TsBytes& out, uint8_t prefix, uint64_t value) {
    out.push_back(static_cast<uint8_t>((prefix << 4) | (((value >> 30) & 0x07) << 1) | 0x01));
    out.push_back(static_cast<uint8_t>((value >> 22) & 0xFF));
    out.push_back(static_cast<uint8_t>(((value >> 15) & 0x7F) << 1 | 0x01));
    out.push_back(static_cast<uint8_t>((value >> 7) & 0xFF));
    out.push_back(static_cast<uint8_t>(((value & 0x7F) << 1) | 0x01));
}

/// One PES packet: the start code, the stream id, the optional header
/// carrying whatever stamps were asked for, then the coded bytes.
TsBytes pes_packet(uint8_t stream_id, const TsBytes& coded, bool has_pts, uint64_t pts,
                   bool has_dts, uint64_t dts) {
    TsBytes stamps;
    if (has_pts) append_pts(stamps, has_dts ? 0x3 : 0x2, pts);
    if (has_dts) append_pts(stamps, 0x1, dts);
    TsBytes pes = {0x00, 0x00, 0x01, stream_id};
    const std::size_t length = 3 + stamps.size() + coded.size();
    append_u16(pes, static_cast<uint16_t>(length));
    pes.push_back(0x80);
    pes.push_back(static_cast<uint8_t>((has_pts ? 0x80 : 0x00) | (has_dts ? 0x40 : 0x00)));
    pes.push_back(static_cast<uint8_t>(stamps.size()));
    pes.insert(pes.end(), stamps.begin(), stamps.end());
    pes.insert(pes.end(), coded.begin(), coded.end());
    return pes;
}

/// Builds TS packets the way a muxer lays them down: stuffing in an
/// adaptation field ahead of a short payload, continuity counters
/// advancing per PID on payload packets only.
struct TsBuilder {
    TsBytes bytes;
    std::map<uint16_t, unsigned> next_cc;
    std::map<uint16_t, unsigned> last_cc;

    std::size_t packet_count() const { return bytes.size() / 188; }

    /// Adds one packet and answers the file offset its payload starts at.
    uint64_t add_packet(uint16_t pid, bool payload_unit_start, const TsBytes& payload,
                        bool scrambled = false, bool corrupt_sync = false, int cc_override = -1) {
        std::array<uint8_t, 188> packet;
        packet.fill(0xFF);
        unsigned cc = 0;
        if (cc_override >= 0) {
            cc = static_cast<unsigned>(cc_override);
        } else if (payload.empty()) {
            cc = last_cc.count(pid) ? last_cc[pid] : 0;
        } else {
            cc = next_cc.count(pid) ? next_cc[pid] : 0;
        }
        packet[0] = corrupt_sync ? 0x46 : 0x47;
        packet[1] = static_cast<uint8_t>((payload_unit_start ? 0x40 : 0x00) | ((pid >> 8) & 0x1F));
        packet[2] = static_cast<uint8_t>(pid & 0xFF);
        const unsigned adaptation_control = payload.empty() ? 2 : (payload.size() == 184 ? 1 : 3);
        packet[3] = static_cast<uint8_t>((scrambled ? 0x40 : 0x00) | (adaptation_control << 4) |
                                         (cc & 0x0F));
        std::size_t payload_offset = 188 - payload.size();
        if (adaptation_control == 3) {
            const std::size_t adaptation_length = 183 - payload.size();
            packet[4] = static_cast<uint8_t>(adaptation_length);
            if (adaptation_length >= 1) packet[5] = 0x00;
        } else if (adaptation_control == 2) {
            packet[4] = 183;
            packet[5] = 0x00;
            payload_offset = 188;
        } else {
            payload_offset = 4;
        }
        for (std::size_t i = 0; i < payload.size(); ++i) {
            packet[payload_offset + i] = payload[i];
        }
        const uint64_t offset = bytes.size() + payload_offset;
        bytes.insert(bytes.end(), packet.begin(), packet.end());
        if (!payload.empty() && cc_override < 0) {
            next_cc[pid] = (cc + 1) & 0x0F;
        }
        last_cc[pid] = cc;
        return offset;
    }

    /// Adds one PES packet over as many TS packets as its bytes need and
    /// answers the file offset the PES start code sits at.
    uint64_t add_pes(uint16_t pid, const TsBytes& pes) {
        uint64_t offset = 0;
        bool first = true;
        for (std::size_t at = 0; at < pes.size();) {
            const std::size_t take = std::min<std::size_t>(184, pes.size() - at);
            TsBytes chunk(pes.begin() + at, pes.begin() + at + take);
            const uint64_t chunk_offset = add_packet(pid, first, chunk);
            if (first) offset = chunk_offset;
            first = false;
            at += take;
        }
        return offset;
    }

    TsBytes pat_section(uint16_t program_number, uint16_t pmt_pid) {
        TsBytes body;
        append_u16(body, 0x0001); // transport stream id
        body.push_back(0xC1);     // version 0, current
        body.push_back(0x00);     // section number
        body.push_back(0x00);     // last section number
        append_u16(body, program_number);
        body.push_back(static_cast<uint8_t>(0xE0 | ((pmt_pid >> 8) & 0x1F)));
        body.push_back(static_cast<uint8_t>(pmt_pid & 0xFF));
        return psi_section(0x00, body);
    }

    void add_pat(uint16_t program_number, uint16_t pmt_pid) {
        TsBytes payload = {0x00}; // pointer_field: the table starts here
        const TsBytes section = pat_section(program_number, pmt_pid);
        payload.insert(payload.end(), section.begin(), section.end());
        add_packet(0x0000, true, payload);
    }

    void add_pmt(uint16_t pmt_pid, uint16_t program_number, uint16_t pcr_pid,
                 const std::vector<std::pair<uint8_t, uint16_t>>& elementary_streams) {
        TsBytes body;
        append_u16(body, program_number);
        body.push_back(0xC1);
        body.push_back(0x00);
        body.push_back(0x00);
        body.push_back(static_cast<uint8_t>(0xE0 | ((pcr_pid >> 8) & 0x1F)));
        body.push_back(static_cast<uint8_t>(pcr_pid & 0xFF));
        body.push_back(0xF0); // program_info_length: no program descriptors
        body.push_back(0x00);
        for (const auto& stream : elementary_streams) {
            body.push_back(stream.first);
            body.push_back(static_cast<uint8_t>(0xE0 | ((stream.second >> 8) & 0x1F)));
            body.push_back(static_cast<uint8_t>(stream.second & 0xFF));
            body.push_back(0xF0); // ES_info_length: none
            body.push_back(0x00);
        }
        TsBytes payload = {0x00};
        const TsBytes section = psi_section(0x02, body);
        payload.insert(payload.end(), section.begin(), section.end());
        add_packet(pmt_pid, true, payload);
    }
};

} // namespace

TEST(the_mpeg_transport_stream_demuxes_to_programmes_tracks_and_pes_samples) {
    using namespace litebird;

    // The builder's CRC is the standard's: its check value.
    const char* check = "123456789";
    assert(crc32_mpeg_ts(reinterpret_cast<const uint8_t*>(check), 9) == 0x0376E6E7u);

    // One programme: an H.264 video PID and an AAC audio PID, PAT and
    // PMT each sent twice (as broadcast streams send them), three PES
    // packets between the repetitions, and a null packet for company.
    TsBuilder stream;
    stream.add_pat(1, 0x100);
    stream.add_pmt(0x100, 1, 0x101, {{0x1B, 0x101}, {0x0F, 0x102}});
    const TsBytes video_one = pes_packet(0xE0, TsBytes(300, 0xAB), true, 90000, true, 90000);
    const uint64_t video_one_offset = stream.add_pes(0x101, video_one);
    const TsBytes audio_one = pes_packet(0xC0, TsBytes(50, 0xCD), true, 90000, false, 0);
    const uint64_t audio_one_offset = stream.add_pes(0x102, audio_one);
    const TsBytes video_two = pes_packet(0xE0, TsBytes(10, 0xEF), true, 180000, false, 0);
    const uint64_t video_two_offset = stream.add_pes(0x101, video_two);
    stream.add_packet(0x1FFF, true, TsBytes());
    stream.add_pat(1, 0x100);
    stream.add_pmt(0x100, 1, 0x101, {{0x1B, 0x101}, {0x0F, 0x102}});

    assert(MpegTsContainer::looks_like_mpegts(stream.bytes.data(), stream.bytes.size()));
    const auto file = MpegTsContainer::parse(stream.bytes.data(), stream.bytes.size());
    assert(file.status == MpegTsContainer::Status::Ok);
    assert(file.packet_count == stream.packet_count());
    assert(file.programmes.size() == 1);
    const auto& programme = file.programmes[0];
    assert(programme.program_number == 1);
    assert(programme.pmt_pid == 0x100);
    assert(programme.pcr_pid == 0x101);
    assert(programme.tracks.size() == 2);

    const auto& video = programme.tracks[0];
    assert(video.pid == 0x101 && video.stream_type == 0x1B);
    assert(video.kind == MpegTsContainer::TrackKind::Video);
    assert(video.codec_name == "H.264 video");
    assert(video.samples.size() == 2);
    assert(video.samples[0].offset == video_one_offset);
    assert(video.samples[0].pes_size == video_one.size());
    assert(video.samples[0].payload_size == 300);
    assert(video.samples[0].stream_id == 0xE0);
    assert(video.samples[0].has_pts && video.samples[0].pts == 90000);
    assert(video.samples[0].has_dts && video.samples[0].dts == 90000);
    assert(video.samples[1].offset == video_two_offset);
    assert(video.samples[1].pes_size == video_two.size());
    assert(video.samples[1].payload_size == 10);
    assert(video.samples[1].has_pts && video.samples[1].pts == 180000);
    assert(!video.samples[1].has_dts);

    const auto& audio = programme.tracks[1];
    assert(audio.pid == 0x102 && audio.stream_type == 0x0F);
    assert(audio.kind == MpegTsContainer::TrackKind::Audio);
    assert(audio.codec_name == "AAC audio (ADTS)");
    assert(audio.samples.size() == 1);
    assert(audio.samples[0].offset == audio_one_offset);
    assert(audio.samples[0].payload_size == 50);
    assert(audio.samples[0].has_pts && audio.samples[0].pts == 90000);
    assert(!audio.samples[0].has_dts);

    // A stream type the table does not name keeps its number and reads
    // as data, not as a codec anyone guessed at.
    {
        TsBuilder unknown;
        unknown.add_pat(7, 0x200);
        unknown.add_pmt(0x200, 7, 0x201, {{0x42, 0x201}});
        const auto parsed = MpegTsContainer::parse(unknown.bytes.data(), unknown.bytes.size());
        assert(parsed.status == MpegTsContainer::Status::Ok);
        assert(parsed.programmes.size() == 1 && parsed.programmes[0].program_number == 7);
        assert(parsed.programmes[0].tracks.size() == 1);
        assert(parsed.programmes[0].tracks[0].kind == MpegTsContainer::TrackKind::Data);
        assert(parsed.programmes[0].tracks[0].codec_name == "unknown stream type 0x42");
    }

    // A file cut mid-packet: Malformed, with its reason.
    {
        TsBytes cut_bytes = stream.bytes;
        cut_bytes.resize(cut_bytes.size() - 5);
        const auto cut = MpegTsContainer::parse(cut_bytes.data(), cut_bytes.size());
        assert(cut.status == MpegTsContainer::Status::Malformed);
        assert(cut.error.find("truncated") != std::string::npos);
    }

    // A packet that has lost its sync byte: Malformed.
    {
        TsBuilder lost;
        lost.add_pat(1, 0x100);
        lost.add_pmt(0x100, 1, 0x101, {{0x1B, 0x101}});
        lost.add_pat(1, 0x100);
        TsBytes payload = {0x00};
        const TsBytes section = lost.pat_section(1, 0x100);
        payload.insert(payload.end(), section.begin(), section.end());
        lost.add_packet(0x0000, true, payload, false, true);
        const auto parsed = MpegTsContainer::parse(lost.bytes.data(), lost.bytes.size());
        assert(parsed.status == MpegTsContainer::Status::Malformed);
        assert(parsed.error.find("sync lost") != std::string::npos);
    }

    // A scrambled packet: Unsupported, with its reason.
    {
        TsBuilder scrambled;
        TsBytes payload = {0x00};
        const TsBytes section = scrambled.pat_section(1, 0x100);
        payload.insert(payload.end(), section.begin(), section.end());
        scrambled.add_packet(0x0000, true, payload, true);
        const auto parsed = MpegTsContainer::parse(scrambled.bytes.data(), scrambled.bytes.size());
        assert(parsed.status == MpegTsContainer::Status::Unsupported);
        assert(parsed.error.find("scrambled") != std::string::npos);
    }

    // A continuity counter that jumps on a PID: Malformed.
    {
        TsBuilder jumped;
        jumped.add_pat(1, 0x100);
        TsBytes payload = {0x00};
        const TsBytes section = jumped.pat_section(1, 0x100);
        payload.insert(payload.end(), section.begin(), section.end());
        jumped.add_packet(0x0000, true, payload, false, false, 5);
        const auto parsed = MpegTsContainer::parse(jumped.bytes.data(), jumped.bytes.size());
        assert(parsed.status == MpegTsContainer::Status::Malformed);
        assert(parsed.error.find("continuity counter jumps") != std::string::npos);
    }

    // A PAT whose bytes no longer answer to their CRC: Malformed.
    {
        TsBuilder corrupt;
        TsBytes section = corrupt.pat_section(1, 0x100);
        section[5] = static_cast<uint8_t>(section[5] ^ 0xFF); // inside the version/section bytes
        TsBytes payload = {0x00};
        payload.insert(payload.end(), section.begin(), section.end());
        corrupt.add_packet(0x0000, true, payload);
        const auto parsed = MpegTsContainer::parse(corrupt.bytes.data(), corrupt.bytes.size());
        assert(parsed.status == MpegTsContainer::Status::Malformed);
        assert(parsed.error.find("CRC32") != std::string::npos);
    }

    // Payload on an elementary PID that opens with no PES start code:
    // Malformed.
    {
        TsBuilder bare;
        bare.add_pat(1, 0x100);
        bare.add_pmt(0x100, 1, 0x101, {{0x1B, 0x101}});
        bare.add_packet(0x101, true, TsBytes({'n', 'o', 't', ' ', 'a', ' ', 'P', 'E', 'S'}));
        const auto parsed = MpegTsContainer::parse(bare.bytes.data(), bare.bytes.size());
        assert(parsed.status == MpegTsContainer::Status::Malformed);
        assert(parsed.error.find("PES start code") != std::string::npos);
    }

    // Sync bytes and nothing else (null packets): no PAT, Malformed.
    {
        TsBuilder nulls;
        nulls.add_packet(0x1FFF, true, TsBytes());
        nulls.add_packet(0x1FFF, true, TsBytes());
        const auto parsed = MpegTsContainer::parse(nulls.bytes.data(), nulls.bytes.size());
        assert(parsed.status == MpegTsContainer::Status::Malformed);
        assert(parsed.error.find("no PAT") != std::string::npos);
    }

    // Not a transport stream at all: no sync at the head of its packets.
    {
        const uint8_t not_ts[] = {'p', 'l', 'a', 'i', 'n', 'l', 'y', ' '};
        assert(!MpegTsContainer::looks_like_mpegts(not_ts, sizeof(not_ts)));
        const auto parsed = MpegTsContainer::parse(not_ts, sizeof(not_ts));
        assert(parsed.status == MpegTsContainer::Status::NotMpegTs);
    }
}
