// Phase 1806: the extension's Layer III loads in the media element.
//
// #1767 landed the decoder for MPEG-2/2.5 Layer III, but the element's
// load path kept its own copy of the refusal #1711 had recorded: three
// sites in media_load_data_media refused every low-sampling-frequency
// Layer III stream by name, so a stream the engine decodes still failed
// resource selection in the element. This suite grades the wiring coming
// into line with the decoder: MPEG-2.5 and MPEG-2 Layer III streams -
// bare, ID3-tagged, and carried as TS (stream_type 0x04) and PS PES
// payloads - load metadata with the containers' own duration arithmetic
// (the MP3 demuxer's frames-times-samples, the TS/PS PTS span over the
// 90 kHz clock), exactly as MPEG-1 Layer III has since #1711. The unit
// suites read no files, so the fixtures are embedded as hex: hand-built
// silent frames and a hand-built TS/PS.
namespace {

std::vector<uint8_t> unhex_media(const char* hex) {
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

// kMp3L3Mpeg25: four hand-built MPEG-2.5 Layer III frames (FF E3 10 C0
// headers, 8 kbps 11025 Hz mono, 52-byte frames) - the same bytes suite
// 1711 embeds.
static const char kMp3L3Mpeg25[] =
    "ffe310c000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000ffe310c00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000ffe310c0000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000ffe310c000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000"
    ;

// kMp3L3Mpeg2: four hand-built MPEG-2 Layer III frames (FF F3 40 C0
// headers, 32 kbps 22050 Hz mono, 104-byte frames).
static const char kMp3L3Mpeg2[] =
    "fff340c000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000fff340c0000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000fff340c00000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000fff340c000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000"
    ;

// kTsL3: a hand-built TS whose 0x04 audio track carries two PES samples
// of MPEG-2.5 Layer III frames, PTS 0 and 45000 (a 0.5 s span).
static const char kTsL3[] =
    "47400030a6ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffff0000c00d0001c100000001e100882d303747410030a1ffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffff0002c0120001c10000e101f00004e101f000a3735e0147410110000001c000d88080052100010001ffe310c00000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ffe310c0"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ffe3"
    "10c0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "ffe310c0000000000000000000004701013191ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffff000000000000000000000000000000000000000000000000000000000000000000000000"
    "000047410112000001c000d88080052100035f91ffe310c00000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000ffe310c0000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000ffe310c000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000ffe310c0000000000000000000004701013391ffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff00000000000000000000"
    "00000000000000000000000000000000000000000000000000000000"
    ;

// kPsL3: suite 1711's hand-built MPEG-2-dialect PS with each 104-byte
// Layer II frame replaced by two of the MPEG-2.5 Layer III frames above
// (PTS 0 and 90000, a 1.0 s span, untouched).
static const char kPsL3[] =
    "000001ba440004000401061a83f8000001bb0009830d4104207fc0c020000001bc000e80ff0000000403c00000b2cef29600"
    "0001c000d88080052100010001ffe310c0000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000ffe310c000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000ffe310c00000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000ffe310c0000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000001c000d8808005210005bf21ffe310c00000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000ffe310c0000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000ffe310c000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000ffe310c00000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    ;

TEST(the_media_element_loads_the_extensions_layer_iii) {
    using namespace litebird;
    TestPage page;

    // The wiring leans on the demuxers' own facts first: both MP3 streams
    // really are the extension's Layer III (576 samples a frame), the TS
    // really is one 0x04 audio track with two PES samples 45000 ticks
    // apart, the PS one audio track with two samples 90000 apart.
    const auto mp3_25 = unhex_media(kMp3L3Mpeg25);
    {
        const auto f = Mp3Container::parse(mp3_25.data(), mp3_25.size());
        assert(f.status == Mp3Container::Status::Ok);
        assert(f.version_name == "MPEG2.5" && f.layer == 3);
        assert(f.sample_rate == 11025 && f.frames.size() == 4);
        assert(f.samples_per_frame == 576);
    }
    {
        const auto m2 = unhex_media(kMp3L3Mpeg2);
        const auto f = Mp3Container::parse(m2.data(), m2.size());
        assert(f.status == Mp3Container::Status::Ok);
        assert(f.version_name == "MPEG2" && f.layer == 3);
        assert(f.sample_rate == 22050 && f.frames.size() == 4);
        assert(f.samples_per_frame == 576);
    }
    {
        const auto f = MpegTsContainer::parse(unhex_media(kTsL3).data(), 1128);
        assert(f.status == MpegTsContainer::Status::Ok);
        assert(f.programmes.size() == 1 && f.programmes[0].tracks.size() == 1);
        const auto& t = f.programmes[0].tracks[0];
        assert(t.stream_type == 0x04 && t.samples.size() == 2);
        assert(t.samples[0].has_pts && t.samples[0].pts == 0);
        assert(t.samples[1].has_pts && t.samples[1].pts == 45000);
    }
    {
        const auto f = MpegPsContainer::parse(unhex_media(kPsL3).data(), 493);
        assert(f.status == MpegPsContainer::Status::Ok);
        assert(f.tracks.size() == 1);
        const auto& t = f.tracks[0];
        assert(t.kind == MpegPsContainer::TrackKind::Audio);
        assert(t.samples.size() == 2);
        assert(t.samples[0].has_pts && t.samples[0].pts == 0);
        assert(t.samples[1].has_pts && t.samples[1].pts == 90000);
    }

    // The element's answers, through data URLs, on the harness suite
    // 1711 built: an empty join means the element loaded all of them.
    // The ID3 case prepends an empty ID3v2 header (size 0) to the
    // MPEG-2.5 stream, exercising the tagged branch of the load path.
    std::vector<uint8_t> mp3_25_id3 = {'I', 'D', '3', 4, 0, 0, 0, 0, 0, 0};
    mp3_25_id3.insert(mp3_25_id3.end(), mp3_25.begin(), mp3_25.end());
    const std::string l3_25_uri = "data:audio/mpeg;base64," + base64_encode(mp3_25.data(), mp3_25.size());
    const std::string l3_25_id3_uri = "data:audio/mpeg;base64," + base64_encode(mp3_25_id3.data(), mp3_25_id3.size());
    const std::string l3_2_uri = "data:audio/mpeg;base64," + base64_encode(unhex_media(kMp3L3Mpeg2).data(), 416);
    const std::string ts_uri = "data:video/mp2t;base64," + base64_encode(unhex_media(kTsL3).data(), 1128);
    const std::string ps_uri = "data:video/mp2p;base64," + base64_encode(unhex_media(kPsL3).data(), 493);

    std::string js = R"JS(
(function () {
var failures = [];
function answer(name, uri, want) {
    var a = document.createElement('audio');
    a.src = uri;
    var got = [a.readyState, a.networkState, Number.isNaN(a.duration),
               a.error && a.error.code,
               (a.error && a.error.message || '').indexOf(want.needle) >= 0,
               want.currentSrcSet ? a.currentSrc !== '' : a.currentSrc === '',
               want.bufferedOne ? a.buffered.length === 1 && a.buffered.end(0) > 0
                                 : a.buffered.length === 0];
    if (want.duration !== null) {
        got.push(typeof a.duration === 'number' && Math.abs(a.duration - want.duration) < want.tolerance);
    }
    for (var i = 0; i < want.expected.length; i++) {
        if (JSON.stringify(got[i]) !== JSON.stringify(want.expected[i])) {
            failures.push(name + ': item ' + i + ' got ' + JSON.stringify(got[i]) +
                          ' want ' + JSON.stringify(want.expected[i]) +
                          ' (all: ' + JSON.stringify(got) + ')');
        }
    }
    if (want.errorNull && a.error !== null) failures.push(name + ': error not null');
}
)JS";

    // 4 frames x 576 / 11025 Hz = 0.209 s; 4 x 576 / 22050 = 0.10449 s.
    js += "answer('mp3 layer 3 mpeg2.5', '" + l3_25_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.209, tolerance: 0.005});\n";
    js += "answer('mp3 layer 3 mpeg2.5 id3', '" + l3_25_id3_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.209, tolerance: 0.005});\n";
    js += "answer('mp3 layer 3 mpeg2', '" + l3_2_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.10449, tolerance: 0.005});\n";
    js += "answer('ts layer 3 extension', '" + ts_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.5, tolerance: 0.001});\n";
    js += "answer('ps layer 3 extension', '" + ps_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 1.0, tolerance: 0.001});\n";

    js += R"JS(
return failures.join('\n');
})();
)JS";

    const JsValue result = page.js.eval(js);
    const std::string got = result.to_string();
    if (!got.empty()) std::cerr << got << "\n";
    assert(got.empty());
}

} // namespace
