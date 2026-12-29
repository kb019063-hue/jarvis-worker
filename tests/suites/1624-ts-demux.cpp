// Phase 1624: the MPEG transport stream is graded by the oracle.
//
// Hand-built fixtures (the bytes are the specification's own MPEG-TS
// tables, ISO/IEC 13818-1), embedded as hex: the unit suites read no
// files. The suite grades the same facts the
// make verify-media-webgl-codecs demux half grades the corpus with —
// the packets, the programmes the PAT and PMT describe, the PES
// samples' spans and PTS stamps, and the refusals a damaged stream
// meets — the landed MpegTsContainer read by the oracle's own rules.
namespace {

std::vector<uint8_t> unhex_ts(const char* hex) {
    const size_t n = std::strlen(hex);
    std::vector<uint8_t> out;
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

// ts_hand.ts: PAT (programme 1 to PMT 0x100), PMT (PCR 0x101, stream_type
// 0x03 MP2 audio on 0x101), three PES packets with PTS 90000/180000/270000
// and payloads 300/10/50 bytes, one null packet — seven 188-byte packets.
static const char kTsHand[] =
    "47400030a600ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffff0000c00d0001c100000001e100882d303747410030a100ffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffff0002c0120001c10000e101f00003e101f0005890751547410110000001c00134808005210005bf21cdcdcdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcd470101313500ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
    "cdcd474101329f00ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffff000001c0001280800521000b7e41cdcdcdcdcdcdcdcdcdcd474101337700ffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffff000001c0003a8080052100113d61cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd475fff20b700ffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffff"
    ;

// refused_scrambled.ts: the audio PID's first packet is scrambled.
static const char kTsScrambled[] =
    "47400030a600ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffff0000c00d0001c100000001e100882d303747410030a100ffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffff0002c0120001c10000e101f00003e101f00058907515474101709f00ffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff000001c0000000000000"
    "0000000000000000000000000000"
    ;

// refused_psi_span.ts: the PAT section's length claims past its packet.
static const char kTsSpan[] =
    "47400030a600ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffff0000cfff0001c100000001e100882d3037"
    ;

} // namespace

TEST(the_mpeg_transport_stream_answers_the_oracle_s_facts_and_refuses_damaged_ones) {
    using namespace litebird;
    const auto hand = unhex_ts(kTsHand);
    assert(MpegTsContainer::looks_like_mpegts(hand.data(), hand.size()));
    const auto file = MpegTsContainer::parse(hand.data(), hand.size());
    assert(file.status == MpegTsContainer::Status::Ok);
    assert(file.packet_count == 7);
    assert(file.programmes.size() == 1);
    const MpegTsContainer::Programme& programme = file.programmes[0];
    assert(programme.program_number == 1);
    assert(programme.pmt_pid == 0x100);
    assert(programme.pcr_pid == 0x101);
    assert(programme.tracks.size() == 1);

    const MpegTsContainer::Track& track = programme.tracks[0];
    assert(track.pid == 0x101 && track.stream_type == 0x03);
    assert(track.kind == MpegTsContainer::TrackKind::Audio);
    assert(track.codec_name == "MPEG-1 audio");
    assert(track.samples.size() == 3);
    // The first sample's span and stamp: the layout's own arithmetic.
    assert(track.samples[0].offset == 380);
    assert(track.samples[0].pes_size == 314);
    assert(track.samples[0].payload_size == 300);
    assert(track.samples[0].has_pts && track.samples[0].pts == 90000);
    assert(!track.samples[0].has_dts);
    assert(track.samples[1].payload_size == 10 && track.samples[1].pts == 180000);
    assert(track.samples[2].payload_size == 50 && track.samples[2].pts == 270000);

    // A scrambled packet is refused with its recorded reason.
    const auto scram = unhex_ts(kTsScrambled);
    const auto scram_file = MpegTsContainer::parse(scram.data(), scram.size());
    assert(scram_file.status == MpegTsContainer::Status::Unsupported);
    assert(scram_file.error.find("is scrambled") != std::string::npos);

    // A PSI section claiming past its packet is refused: it spans.
    const auto span = unhex_ts(kTsSpan);
    const auto span_file = MpegTsContainer::parse(span.data(), span.size());
    assert(span_file.status == MpegTsContainer::Status::Unsupported);
    assert(span_file.error.find("a PAT section spans TS packets") != std::string::npos);

    // Bytes no TS opens with are NotMpegTs.
    const uint8_t not_ts[] = {'n', 'o', ' ', 't', 's', ' ', 'h', 'e', 'r', 'e'};
    assert(!MpegTsContainer::looks_like_mpegts(not_ts, sizeof(not_ts)));
    const auto not_file = MpegTsContainer::parse(not_ts, sizeof(not_ts));
    assert(not_file.status == MpegTsContainer::Status::NotMpegTs);
}
