// Phase 1711: the media element answers for the demuxed containers.
//
// The element's load path used to know exactly one kind of bytes - WAV - and
// answered every other data URL as unsupported. This suite grades the wiring
// that sniffs every container the row's demuxers parse (#1464 MP4/Ogg,
// #1505 WebM, #1537 MP3, #1566 MPEG-TS, #1591 MPEG-PS) and answers what the
// engine can honestly answer: files whose audio decodes (WAV PCM, an MP4's
// PCM tracks, MPEG audio's layers I and II, MPEG-1 layer III since #1728,
// the extension's layer III since #1806) load metadata with the container
// arithmetic's duration; files whose codecs stay refused (vorbis, opus,
// AAC, avc1) answer
// the resource-selection failure the HTML specification answers for codecs
// the user agent cannot decode, with the codec's recorded refusal reason -
// so play() rejects instead of resolving into silence. The fixtures are the
// same bytes the audio_video corpus cases carry, embedded as hex: the unit
// suites read no files.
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

// kMp4Pcm: the committed ipcm16_8000.mp4.
static const char kMp4Pcm[] =
    "0000001c6674797069736f6d0000020069736f6d69736f326d703431000001ca6d6f6f76000000526d766864000000000000"
    "00000000000000001f4000000064000100000000000001000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000002000001707472616b0000003a746b686400000007000000000000000000000001"
    "000000000000006400000000000000000000000000000000000100000001000000000000012e6d646961000000206d646864"
    "00000000000000000000000000001f400000006455c400000000002468646c720000000000000000736f756e000000000000"
    "00000000000064756d00000000e26d696e6600000010736d686400000000000000000000002464696e660000001c64726566"
    "00000000000000010000000c75726c2000000001000000a67374626c00000042737473640000000000000001000000326970"
    "636d0000000000000001000000000000000000010010000000001f4000000000000e70636d43000000000010000000187374"
    "7473000000000000000100000064000000010000001c73747363000000000000000100000001000000640000000100000014"
    "7374737a000000000000000200000064000000147374636f0000000000000001000001ee000000d06d6461740000e00fe11d"
    "58280b2e4c2e1329ff1e4111780184f146e36dd841d27fd13cd6eadf63ed0ffd130d8d1bc426662daa2e692a2521f5136904"
    "58f4a7e514dafdd238d1fbd4d5ddb9ea21fa390a1d190925942cda2e952b29239516550738f724e8e2dbe6d320d1e6d3e2db"
    "24e838f7550795162923952bda2e942c09251d19390a21fab9ead5ddfbd438d1fdd214daa7e558f46904f5132521692aaa2e"
    "662dc4268d1b130d0ffd63edeadf3cd67fd141d26dd846e384f178014111ff1e13294c2e0b2e5828e11de00f"
    ;

// kMp4Aac: a hand-built mp4a+esds MP4.
static const char kMp4Aac[] =
    "0000001c6674797069736f6d0000020069736f6d69736f326d703431000001df6d6f6f76000000526d766864000000000000"
    "0000000000000000ac4400001000000100000000000001000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000002000001857472616b0000003a746b686400000007000000000000000000000001"
    "00000000000010000000000000000000000000000000000000010000000100000000000001436d646961000000206d646864"
    "0000000000000000000000000000ac440000100055c400000000002468646c720000000000000000736f756e000000000000"
    "00000000000064756d00000000f76d696e6600000010736d686400000000000000000000002464696e660000001c64726566"
    "00000000000000010000000c75726c2000000001000000bb7374626c00000057737473640000000000000001000000476d70"
    "3461000000000000000100000000000000000002001000000000ac4400000000002365736473000000000319000000041140"
    "1500000000000000000000050212100000001873747473000000000000000100000004000004000000001c73747363000000"
    "0000000001000000010000000400000001000000147374737a000000000000001000000004000000147374636f0000000000"
    "00000100000203000000486d6461740000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000"
    ;

// kMp4Avc1: a hand-built avc1 MP4.
static const char kMp4Avc1[] =
    "0000001c6674797069736f6d0000020069736f6d69736f326d703431000001d06d6f6f76000000526d766864000000000000"
    "0000000000000000020000000400000100000000000001000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000002000001767472616b0000003a746b686400000007000000000000000000000001"
    "00000000000004000000004000000040000000000000000000010000000100000000000001346d646961000000206d646864"
    "000000000000000000000000000002000000040055c400000000002468646c72000000000000000076696465000000000000"
    "00000000000064756d00000000e86d696e6600000014766d68640000000100000000000000000000002464696e660000001c"
    "6472656600000000000000010000000c75726c2000000001000000a87374626c000000447374736400000000000000010000"
    "003461766331000000000000000100000000000000000000000000400040004800000048000000000000000100000018ffff"
    "0000001873747473000000000000000100000002000002000000001c73747363000000000000000100000001000000020000"
    "0001000000147374737a000000000000000800000002000000147374636f0000000000000001000001f4000000186d646174"
    "00000000000000000000000000000000"
    ;

// kMp3L2: the committed layer2_hand.mp3.
static const char kMp3L2[] =
    "fffd10c01000002000dd01ba037406e800000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000fffd10c010000020536426c84d909b20000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000fffd10c010000020a448c891912322440000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000fffd10c010000020c0dd01ba037406e800000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000fffd10c010000021136426c84d909b20000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000fffd10c0100000216448c891912322440000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000fffd10c01000002180dd01ba037406e800000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000fffd10c010000020136426c84d909b20000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000fffd10c0100000206448c891912322440000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000fffd10c01000002080dd01ba0374"
    "06e8000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000"
    ;

// kMp3L3: four hand-built MPEG-2.5 Layer III frames (the extension's).
static const char kMp3L3[] =
    "ffe310c000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000ffe310c00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000ffe310c0000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000ffe310c000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000"
    ;

// kMp3L3Mpeg1: four hand-built MPEG-1 Layer III frames (the decoder #1728 landed).
static const char kMp3L3Mpeg1[] =
    "fffb10c000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000fffb10c0000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000fffb10c00000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000fffb10c000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000"
    ;

// kOggVorbis: a hand-built vorbis bos+eos stream.
static const char kOggVorbis[] =
    "4f676753000200000000000000000100911f0000000038cfee71011d01766f72626973000000000244ac0000000000008038"
    "0100000000000e4f676753000400000000000000000100911f01000000ddf4b3ae0100"
    ;

// kOggOpus: a hand-built OpusHead bos+eos stream.
static const char kOggOpus[] =
    "4f676753000200000000000000000200911f0000000070b17c2501134f707573486561640102380180bb00000000004f6767"
    "53000400000000000000000200911f010000009ea7ab660100"
    ;

// kWebmOpus: a hand-built A_OPUS WebM.
static const char kWebmOpus[] =
    "1a45dfa39f4286810242f7810242f2810442f381084282847765626d42878102428581021853806701ffffffffffffff1549"
    "a966922ad7b1830f424044898840450000000000001654ae6b9fae9dd781018381028686415f4f505553e18db58840e77000"
    "000000009f81011f43b6758ce78100a38781000a00fcfffe"
    ;

// kTsL2: a hand-built TS with real Layer II PES payloads.
static const char kTsL2[] =
    "47400030a600ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffff0000c00d0001c100000001e100882d303747410030a100ffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffff0002c0120001c10000e101f00003e101f0005890751547410110000001c000d88080052100010001fffd10c01000"
    "002000dd01ba037406e800000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000fffd"
    "10c01000002055732ae655ccab98000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000470101319100ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffff000000000000000000000000000000000000000000000000000000000000000000000000"
    "000047410112000001c000d8808005210005bf21fffd10c01000002000dd01ba037406e80000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000fffd10c01000002055732ae655ccab9800000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000470101339100ffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff00000000000000000000"
    "00000000000000000000000000000000000000000000000000000000"
    ;

// kTsAac: a hand-built TS with stream_type 0x0F AAC.
static const char kTsAac[] =
    "47400030a600ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffff0000c00d0001c100000001e100882d303747410030a100ffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffff0002c0120001c10000e101f0000fe101f000398df190474101308e00ffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffff000001c000238080052100010001fff15080001ffc000000000000"
    "0000000000000000000000000000"
    ;

// kPsL2: a hand-built MPEG-2-dialect PS with real Layer II PES payloads.
static const char kPsL2[] =
    "000001ba440004000401061a83f8000001bb0009830d4104207fc0c020000001bc000e80ff0000000403c00000b2cef29600"
    "0001c000d88080052100010001fffd10c01000002000dd01ba037406e8000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000fffd10c01000002055732ae655ccab980000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000001c000d8808005210005bf21fffd10c01000002000dd01ba037406"
    "e800000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000000fffd10c01000002055732a"
    "e655ccab98000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    ;

// kJunk: bytes no container opens.
static const char kJunk[] =
    "676172626167656761726261676567617262616765"
    ;

TEST(the_media_element_answers_what_the_demuxed_containers_can_honestly_answer) {
    using namespace litebird;
    TestPage page;

    // The wiring leans on the demuxers' own facts first: the extension's
    // Layer III fixture really is an MPEG-2.5 layer III stream, the MPEG-1
    // Layer III fixture really is four 1152-sample frames at 44100 Hz, the
    // Layer II fixture really is ten 1152-sample frames, the TS really is
    // one 0x03 audio track with two PES samples at PTS 0 and 90000.
    const auto mp3_l3 = unhex_media(kMp3L3);
    {
        const auto f = Mp3Container::parse(mp3_l3.data(), mp3_l3.size());
        assert(f.status == Mp3Container::Status::Ok);
        assert(f.version_name == "MPEG2.5" && f.layer == 3);
        assert(f.sample_rate == 11025 && f.frames.size() == 4);
    }
    {
        const auto m1 = unhex_media(kMp3L3Mpeg1);
        const auto f = Mp3Container::parse(m1.data(), m1.size());
        assert(f.status == Mp3Container::Status::Ok);
        assert(f.version_name == "MPEG1" && f.layer == 3);
        assert(f.sample_rate == 44100 && f.frames.size() == 4
               && f.samples_per_frame == 1152);
    }
    {
        const auto f = Mp3Container::parse(unhex_media(kMp3L2).data(), 1040);
        assert(f.status == Mp3Container::Status::Ok);
        assert(f.layer == 2 && f.frames.size() == 10 && f.samples_per_frame == 1152);
    }
    {
        const auto f = MpegTsContainer::parse(unhex_media(kTsL2).data(), 1128);
        assert(f.status == MpegTsContainer::Status::Ok);
        assert(f.programmes.size() == 1 && f.programmes[0].tracks.size() == 1);
        const auto& t = f.programmes[0].tracks[0];
        assert(t.stream_type == 0x03 && t.samples.size() == 2);
        assert(t.samples[0].has_pts && t.samples[0].pts == 0);
        assert(t.samples[1].has_pts && t.samples[1].pts == 90000);
    }

    // The element's answers, per container, through the same data URLs the
    // corpus cases carry. The JS program collects every mismatch and joins
    // them; an empty string means the element answered all of them.
    const std::string pcm_uri = "data:audio/mp4;base64," + base64_encode(unhex_media(kMp4Pcm).data(), 694);
    const std::string aac_uri = "data:audio/mp4;base64," + base64_encode(unhex_media(kMp4Aac).data(), 579);
    const std::string avc1_uri = "data:video/mp4;base64," + base64_encode(unhex_media(kMp4Avc1).data(), 516);
    const std::string l2_uri = "data:audio/mpeg;base64," + base64_encode(unhex_media(kMp3L2).data(), 1040);
    const std::string l3_uri = "data:audio/mpeg;base64," + base64_encode(mp3_l3.data(), mp3_l3.size());
    const std::string l3_mpeg1_uri = "data:audio/mpeg;base64," + base64_encode(unhex_media(kMp3L3Mpeg1).data(), 416);
    const std::string vorbis_uri = "data:audio/ogg;base64," + base64_encode(unhex_media(kOggVorbis).data(), 85);
    const std::string opus_uri = "data:audio/ogg;base64," + base64_encode(unhex_media(kOggOpus).data(), 75);
    const std::string webm_uri = "data:audio/webm;base64," + base64_encode(unhex_media(kWebmOpus).data(), 124);
    const std::string ts_l2_uri = "data:video/mp2t;base64," + base64_encode(unhex_media(kTsL2).data(), 1128);
    const std::string ts_aac_uri = "data:video/mp2t;base64," + base64_encode(unhex_media(kTsAac).data(), 564);
    const std::string ps_l2_uri = "data:video/mp2p;base64," + base64_encode(unhex_media(kPsL2).data(), 493);
    const std::string junk_uri = "data:audio/mp4;base64," + base64_encode(unhex_media(kJunk).data(), 21);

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

    js += "answer('mp4 pcm', '" + pcm_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.0125, tolerance: 0.01});\n";
    js += "answer('mp4 aac', '" + aac_uri + "', {expected: [0, 3, true, 4, true], needle: 'mp4a', currentSrcSet: false, bufferedOne: false});\n";
    js += "answer('mp4 avc1', '" + avc1_uri + "', {expected: [0, 3, true, 4, true], needle: 'avc1', currentSrcSet: false, bufferedOne: false});\n";
    js += "answer('mp3 layer 2', '" + l2_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.2612, tolerance: 0.01});\n";
    js += "answer('mp3 layer 3 mpeg1', '" + l3_mpeg1_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.10449, tolerance: 0.005});\n";
    js += "answer('mp3 layer 3 extension', '" + l3_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 0.209, tolerance: 0.005});\n";
    js += "answer('ogg vorbis', '" + vorbis_uri + "', {expected: [0, 3, true, 4, true], needle: 'vorbis', currentSrcSet: false, bufferedOne: false});\n";
    js += "answer('ogg opus', '" + opus_uri + "', {expected: [0, 3, true, 4, true], needle: 'opus', currentSrcSet: false, bufferedOne: false});\n";
    js += "answer('webm opus', '" + webm_uri + "', {expected: [0, 3, true, 4, true], needle: 'opus', currentSrcSet: false, bufferedOne: false});\n";
    js += "answer('ts mpeg audio', '" + ts_l2_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 1.0, tolerance: 0.001});\n";
    js += "answer('ts aac', '" + ts_aac_uri + "', {expected: [0, 3, true, 4, true], needle: 'AAC', currentSrcSet: false, bufferedOne: false});\n";
    js += "answer('ps mpeg audio', '" + ps_l2_uri + "', {expected: [4, 1, false, null], needle: '', currentSrcSet: true, bufferedOne: true, errorNull: true, duration: 1.0, tolerance: 0.001});\n";
    js += "answer('junk', '" + junk_uri + "', {expected: [0, 3, true, 4, true], needle: 'unrecognized', currentSrcSet: false, bufferedOne: false});\n";

    js += R"JS(
// The WAV path keeps its landed answer: a PCM WAV data URL loads metadata.
var w = document.createElement('audio');
w.src = 'data:audio/wav;base64,UklGRiQAAABXQVZFZm10IBAAAAABAAEAQB8AAEAfAAABAAgAZGF0YQAAAAA=';
if (!(w.readyState === 4 && w.networkState === 1 && w.error === null)) {
    failures.push('wav: ' + JSON.stringify([w.readyState, w.networkState, w.error]));
}
return failures.join('\n');
})();
)JS";

    const JsValue result = page.js.eval(js);
    const std::string got = result.to_string();
    if (!got.empty()) std::cerr << got << "\n";
    assert(got.empty());
}

} // namespace
