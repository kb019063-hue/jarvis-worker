// Phase 1699: the MPEG program stream is graded by the oracle.
//
// Hand-built fixtures (the bytes are the specification's own
// MPEG-PS packs, ISO/IEC 13818-1 §2.5 and ISO/IEC 11172-1
// §2.3/§2.4), embedded as hex: the unit suites read no files. The
// suite grades the same facts the make verify-media-webgl-codecs
// demux half grades the corpus with — the pack census, the system
// bounds, the program stream map, the PES samples' spans and
// stamps, and the refusals a damaged stream meets — the landed
// MpegPsContainer read by the oracle's own rules.
namespace {

// ps_hand.ps: two MPEG-2 packs (SCR 90000 then 270000, mux rate
// 100000), a system header (rate bound 100000, audio and video
// bounds 1, buffer entries 0xE0 scale 1 size 230 and 0xC0 scale 0
// size 32), a PSM (stream_type 0x1B on 0xE0, 0x03 on 0xC0), an
// MPEG-2 video PES (payload 40, PTS=DTS=180000) at offset 59,
// padding, an MPEG-1 audio PES (stuffing and a buffer field before
// its PTS), a private stream 2 packet, an MPEG-1 private-stream-1
// PES, a second pack with a stamp-less audio PES, and the program
// end code — 225 bytes.
static const char kPsHand[] =
    "000001ba440016fc8401061a83fbffffff000001bb000c830d4104217fe0e0e6c0c020000001bc001280ff000000081be000"
    "0003c0000091f4c27e000001e0003580c00a31000b7e4111000b7e41abababababababababababababababababababababab"
    "abababababababababababababababababab000001be0007ffffffffffffff000001c0001dffff400021000b7671cdcdcdcd"
    "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd000001bf00057777777777000001bd00050fefefefef000001ba440044f58401061a"
    "83f8000001c0000d80000042424242424242424242000001b9";

// refused_marker.ps: the pack header's second marker bit is cleared.
static const char kPsMarker[] =
    "000001ba400016fc8401061a83f8";

// kPsUnbounded: a video PES packet whose length is 0 (Phase 1814
// reads it as one unbounded sample running to the file's end).
static const char kPsUnbounded[] =
    "000001ba440016fc8401061a83f8000001e00000800000";

std::vector<uint8_t> unhex_ps_oracle(const char* hex) {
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

} // namespace

TEST(the_mpeg_program_stream_answers_the_oracle_s_facts_and_refuses_damaged_ones) {
    using namespace litebird;
    const auto hand = unhex_ps_oracle(kPsHand);
    assert(MpegPsContainer::looks_like_mpegps(hand.data(), hand.size()));
    const auto file = MpegPsContainer::parse(hand.data(), hand.size());
    assert(file.status == MpegPsContainer::Status::Ok);
    assert(file.pack_count == 2 && file.pack_count_mpeg2 == 2 && file.pack_count_mpeg1 == 0);
    assert(file.mux_rate == 100000);
    assert(file.has_first_scr && file.first_scr == 90000 && file.last_scr == 270000);
    assert(file.system_header_count == 1);
    assert(file.system_rate_bound == 100000 && file.audio_bound == 1 && file.video_bound == 1);
    assert(file.padding_bytes == 7);
    assert(file.has_psm && file.psm_version == 0);
    assert(file.tracks.size() == 3);

    const MpegPsContainer::Track& video = file.tracks[0];
    assert(video.stream_id == 0xE0);
    assert(video.kind == MpegPsContainer::TrackKind::Video);
    assert(video.codec_name == "H.264 video");
    assert(video.has_buffer_bound && video.buffer_bound_scale == 1 && video.buffer_size_bound == 230);
    assert(video.samples.size() == 1);
    // The first sample's span and stamp: the layout's own arithmetic.
    assert(video.samples[0].offset == 59);
    assert(video.samples[0].pes_size == 59);
    assert(video.samples[0].payload_size == 40);
    assert(video.samples[0].has_pts && video.samples[0].pts == 180000);
    assert(video.samples[0].has_dts && video.samples[0].dts == 180000);

    const MpegPsContainer::Track& audio = file.tracks[1];
    assert(audio.stream_id == 0xC0);
    assert(audio.kind == MpegPsContainer::TrackKind::Audio);
    assert(audio.codec_name == "MPEG-1 audio");
    assert(audio.has_buffer_bound && audio.buffer_bound_scale == 0 && audio.buffer_size_bound == 32);
    assert(audio.samples.size() == 2);
    assert(audio.samples[0].payload_size == 20 && audio.samples[0].pts == 179000);
    assert(!audio.samples[0].has_dts);
    assert(audio.samples[1].payload_size == 10 && !audio.samples[1].has_pts);

    const MpegPsContainer::Track& private_stream = file.tracks[2];
    assert(private_stream.stream_id == 0xBD);
    assert(private_stream.kind == MpegPsContainer::TrackKind::Data);
    assert(private_stream.codec_name == "private stream 1");
    assert(private_stream.samples.size() == 1);
    assert(private_stream.samples[0].payload_size == 4);
    assert(!private_stream.samples[0].has_pts);

    // A pack header with a cleared marker bit is refused Malformed.
    const auto marker = unhex_ps_oracle(kPsMarker);
    const auto marker_file = MpegPsContainer::parse(marker.data(), marker.size());
    assert(marker_file.status == MpegPsContainer::Status::Malformed);
    assert(marker_file.error.find("marker bit") != std::string::npos);

    // An unbounded PES packet is one sample to the file's end
    // (Phase 1814): the header alone, no coded bytes after it.
    const auto unbounded = unhex_ps_oracle(kPsUnbounded);
    const auto unbounded_file = MpegPsContainer::parse(unbounded.data(), unbounded.size());
    assert(unbounded_file.status == MpegPsContainer::Status::Ok);
    assert(unbounded_file.tracks.size() == 1);
    assert(unbounded_file.tracks[0].samples.size() == 1);
    const auto& sample = unbounded_file.tracks[0].samples[0];
    assert(sample.unbounded && sample.offset == 14);
    assert(sample.pes_size == 9 && sample.payload_size == 0);

    // Bytes no PS opens with are NotMpegPs.
    const uint8_t not_ps[] = {'n', 'o', ' ', 'p', 's', ' ', 'h', 'e', 'r', 'e'};
    assert(!MpegPsContainer::looks_like_mpegps(not_ps, sizeof(not_ps)));
    const auto not_file = MpegPsContainer::parse(not_ps, sizeof(not_ps));
    assert(not_file.status == MpegPsContainer::Status::NotMpegPs);
}
