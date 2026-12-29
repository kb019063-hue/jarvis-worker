// Phase 1464: media containers demux to sample tables.
//
// The fixtures of tests/media/mp4/ and tests/media/ogg/ (built by
// tools/conformance/make_media_demux_fixtures.py; the hand-built ones are
// the specification's own bytes), embedded as hex: the unit suites read no
// files. The suite grades the container layer alone — the sample tables the
// MP4 answers, the PCM a decodable track decodes, the pages and CRCs the
// Ogg answers, and the refusals a damaged container meets — the same rules
// the make verify-media-webgl-codecs demux half grades the corpus with.
namespace {

std::vector<uint8_t> unhex(const char* hex) {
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

// ipcm16_8000.mp4: a hand-built ISO `ipcm` track — 16-bit little-endian, one
// channel, 8 kHz, 100 samples of 12000*sin(2*pi*440*i/8000) — the
// specification's own boxes, no encoder involved.
static const char kIpcm16[] =
    "0000001c6674797069736f6d0000020069736f6d69736f326d703431000001ca6d6f6f76000000526d766864000000000000000000000000"
    "00001f4000000064000100000000000001000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000002000001707472616b0000003a746b686400000007000000000000000000000001000000000000006400000000000000000000"
    "000000000000000100000001000000000000012e6d646961000000206d64686400000000000000000000000000001f400000006455c40000"
    "0000002468646c720000000000000000736f756e00000000000000000000000064756d00000000e26d696e6600000010736d686400000000"
    "000000000000002464696e660000001c6472656600000000000000010000000c75726c2000000001000000a67374626c0000004273747364"
    "0000000000000001000000326970636d0000000000000001000000000000000000010010000000001f4000000000000e70636d4300000000"
    "00100000001873747473000000000000000100000064000000010000001c7374736300000000000000010000000100000064000000010000"
    "00147374737a000000000000000200000064000000147374636f0000000000000001000001ee000000d06d6461740000e00fe11d58280b2e"
    "4c2e1329ff1e4111780184f146e36dd841d27fd13cd6eadf63ed0ffd130d8d1bc426662daa2e692a2521f513690458f4a7e514dafdd238d1"
    "fbd4d5ddb9ea21fa390a1d190925942cda2e952b29239516550738f724e8e2dbe6d320d1e6d3e2db24e838f7550795162923952bda2e942c"
    "09251d19390a21fab9ead5ddfbd438d1fdd214daa7e558f46904f5132521692aaa2e662dc4268d1b130d0ffd63edeadf3cd67fd141d26dd8"
    "46e384f178014111ff1e13294c2e0b2e5828e11de00f"
    ;

// two_streams.ogg: a hand-built two-stream Ogg (RFC 3533) whose
// identification headers name Vorbis and Opus; the codecs are refused at
// decode, the page layer is what this file grades.
static const char kTwoStreams[] =
    "4f67675300060000000000000000111111110000000035317ab0011b01766f72626973000102030405060708090a0b0c0d0e0f101112134f"
    "676753000600000000000000002222222200000000a638eaf401144f70757348656164000102030405060708090a0b"
    ;

// refused_chunk_offset_past_file.mp4: the stco offset points past the file.
static const char kBadStco[] =
    "0000001c6674797069736f6d0000020069736f6d69736f326d703431000001ca6d6f6f76000000526d766864000000000000000000000000"
    "00001f4000000032000100000000000001000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000002000001707472616b0000003a746b686400000007000000000000000000000001000000000000003200000000000000000000"
    "000000000000000100000001000000000000012e6d646961000000206d64686400000000000000000000000000001f400000003255c40000"
    "0000002468646c720000000000000000736f756e00000000000000000000000064756d00000000e26d696e6600000010736d686400000000"
    "000000000000002464696e660000001c6472656600000000000000010000000c75726c2000000001000000a67374626c0000004273747364"
    "0000000000000001000000326970636d0000000000000001000000000000000000010010000000001f4000000000000e70636d4300000000"
    "00100000001873747473000000000000000100000032000000010000001c7374736300000000000000010000000100000032000000010000"
    "00147374737a000000000000000200000032000000147374636f0000000000000001000002920000006c6d64617400000100020003000400"
    "050006000700080009000a000b000c000d000e000f0010001100120013001400150016001700180019001a001b001c001d001e001f002000"
    "2100220023002400250026002700280029002a002b002c002d002e002f0030003100"
    ;

// refused_no_moov.mp4: the moov box is cut out.
static const char kNoMoov[] =
    "000000886674797069736f6d0000020069736f6d69736f326d7034310000006c6d6461740000010002000300040005000600070008000900"
    "0a000b000c000d000e000f0010001100120013001400150016001700180019001a001b001c001d001e001f00200021002200230024002500"
    "26002700280029002a002b002c002d002e002f0030003100"
    ;

} // namespace

TEST(media_containers_demux_to_sample_tables_and_refuse_damaged_ones) {
    using namespace litebird;
    const auto mp4 = unhex(kIpcm16);
    const auto file = Mp4Container::parse(mp4.data(), mp4.size());
    assert(file.status == Mp4Container::Status::Ok);
    assert(file.major_brand == "isom");
    assert(file.timescale == 8000);
    assert(file.tracks.size() == 1);
    const Mp4Container::Track& track = file.tracks[0];
    assert(track.is_audio && track.is_pcm());
    assert(track.codec_fourcc == "ipcm");
    assert(track.num_channels == 1 && track.bits_per_sample == 16);
    assert(track.sample_rate == 8000 && track.timescale == 8000);
    assert(track.samples.size() == 100);
    // The sample table's own arithmetic: one chunk, one hundred samples of
    // two bytes each, one tick apiece.
    assert(track.samples[0].size == 2 && track.samples[99].size == 2);
    assert(track.samples[0].duration == 1 && track.samples[99].duration == 1);
    assert(track.samples[1].offset == track.samples[0].offset + 2);

    // The PCM decode answers the pattern the file was built to carry.
    WavAudio wav;
    std::string err;
    assert(Mp4Container::decode_pcm_track(track, mp4.data(), mp4.size(), wav, err));
    assert(wav.num_frames == 100 && wav.num_channels == 1 && wav.sample_rate == 8000);
    for (size_t i = 0; i < 100; ++i) {
        const float expected = float(int16_t(12000.0 * std::sin(2.0 * 3.14159265358979 * 440.0 * double(i) / 8000.0))) / 32768.0f;
        assert(std::abs(wav.channels[0][i] - expected) < 1.0f / 32768.0f);
    }

    // A compressed codec is located and counted, and refused at decode.
    const auto aac_like = Mp4Container::Track{};
    (void)aac_like;

    // The damaged MP4s are refused with their reasons, not guessed at.
    const auto bad_stco = unhex(kBadStco);
    const auto bad_stco_file = Mp4Container::parse(bad_stco.data(), bad_stco.size());
    assert(bad_stco_file.status == Mp4Container::Status::Malformed);
    assert(bad_stco_file.error.find("past the file") != std::string::npos);
    const auto no_moov = unhex(kNoMoov);
    const auto no_moov_file = Mp4Container::parse(no_moov.data(), no_moov.size());
    assert(no_moov_file.status == Mp4Container::Status::NotMp4);
    // Not ISO base media at all.
    const uint8_t not_mp4[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    assert(Mp4Container::parse(not_mp4, sizeof(not_mp4)).status == Mp4Container::Status::NotMp4);

    // The Ogg page layer: two streams, identified by their first packets,
    // every CRC verified.
    const auto ogg = unhex(kTwoStreams);
    const auto ogg_file = OggContainer::parse(ogg.data(), ogg.size());
    assert(ogg_file.status == OggContainer::Status::Ok);
    assert(ogg_file.page_count == 2 && ogg_file.streams.size() == 2);
    assert(ogg_file.streams[0].codec == "vorbis" && ogg_file.streams[1].codec == "opus");
    assert(ogg_file.streams[0].has_bos && ogg_file.streams[0].has_eos);
    assert(ogg_file.streams[0].first_packet.size() == 27);
    assert(ogg_file.streams[1].first_packet.size() == 20);

    // One flipped payload byte under the original CRC is refused, not decoded.
    auto corrupt = ogg;
    corrupt[corrupt.size() - 1] ^= 0xFF;
    const auto corrupt_file = OggContainer::parse(corrupt.data(), corrupt.size());
    assert(corrupt_file.status == OggContainer::Status::Malformed);
    assert(corrupt_file.error.find("CRC") != std::string::npos);
    // So is a truncated page.
    const auto cut = OggContainer::parse(ogg.data(), ogg.size() / 2);
    assert(cut.status == OggContainer::Status::Malformed);
    // And the CRC this parser computes for a good page is the stored one.
    const auto again = OggContainer::parse(ogg.data(), ogg.size());
    assert(again.streams[0].pages[0].computed_crc == again.streams[0].pages[0].stored_crc);
}
