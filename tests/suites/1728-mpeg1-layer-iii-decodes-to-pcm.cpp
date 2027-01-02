// Phase 1728: MPEG-1 Layer III decodes to PCM.
//
// Fixture excerpts (the Xing/Info header frame and the two frames
// after it from the corpus's cbr_44100.mp3 and vbr_44100.mp3, the
// ffmpeg-muxed files the demux half grades), embedded as hex: the
// unit suites read no files. The suite grades the decode the same
// rules the make verify-media-webgl-codecs demux half grades the
// corpus with — the header frame skipped into the reservoir, the
// LAME/Lavf tag's delay trimmed through the synthesis priming. The
// extension's Layer III has its own suite (phase 1767).
namespace {

std::vector<uint8_t> unhex_l3dec(const char* hex) {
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

// cbr_44100.mp3's first three frames: the Info header at
// 128 kbps mono 44.1 kHz and the two frames after it.
static const char kL3CbrHead[] =
    "fffb90c00000000000000000000000000000000000496e666f0000000f00000028000042ef000c0c12121818181f1f252525"
    "2b2b31313138383e3e3e44444a4a4a51515757575d5d6363636a6a70707076767c7c7c83838989898f8f9595959c9ca2a2a2"
    "a8a8aeaeaeb5b5bbbbbbc1c1c7c7c7ceced4d4d4dadae0e0e0e7e7edededf3f3f9f9f9ffff000000004c6176660000000000"
    "00000000000000000000000024024000000000000042ef8b3d23330000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000fffb90c4000009382350f4f080217f156c7732d00200215f6c9706ac43c85ad9b8"
    "0d801600802c085b1abd5eaf7efe383808020083a273fc31c4e0ff041d39d3e7397f39cbf9ce9f772e0f83e0f83e08020e04"
    "0060f9f87c100c60307fbba40000b6c020100a05028140c0601a50edd5055ee2550723587acd9181b3d56355649aebf5b09a"
    "82bbe0ac89f0997e25c488f51c3fe3b86184b8911ebff8e1321ec3d8c4bbffe5d322f17912e977f83415054447bfca82a220"
    "a82a22ffe150d165302180df302380df307e0247301881fe304042bc38397f3736788f533200052730f882cd307642543086"
    "c20e309241c2303140b24465be91315950906a8af568fb7e6f7d5f4fc41ddb767fb15ecae95dbf4ffdbfeffabfb35de61385"
    "a646130687a626fe4dc624c8eea6efa722e6ea08ef66257056071ab9a698aa268b25c68ac0665793e6110148a6d71ff87290"
    "3d2747c57a2eeda3d7f4fdbfdbab7fcaecff4e9ebff67b6a5ffa7fcdddd44c414d45342e31aaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaafffb92c47103cb2c270e1df100014a04"
    "e1c1dff448aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaae80c0910280c09e0354c0d90538c16c0a14c3411ef8d5bcf028d52b1e4"
    "8c2fe08b4d829432a19cdb2b638a5b4d746d3138012b5c690f150bfd2cbe898f5f117d1f3bff5d3fffd5f4fff6777d261c05"
    "86569526a129c72bd5e62af10647172fd3c7108107462ba85fe7464186ae31069caca6994b866117c6148225e0676ec3ff4f"
    "63373297686136699f56cba8d5ea47c53bb475fb596b3fd9a33191ecec4ea555af7fb721afa24c414d45342e31aaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
    "aaaa";
// vbr_44100.mp3's first three frames: the Info header and
// the two joint-stereo frames after it.
static const char kL3VbrHead[] =
    "fffb50000000000000000000000000000000000000000000000000000000000000000000496e666f0000000f000000280000"
    "421e0009090f0f1616161c1c22222229292f2f2f35353c3c3c42424848484e4e5555555b5b61616168686e6e6e74747b7b7b"
    "81818787878e8e9494949a9aa1a1a1a7a7adadadb4b4bababac0c0c7c7c7cdcdd3d3d3dadae0e0e0e6e6edededf3f3f9f9f9"
    "ffff000000004c6176660000000000000000000000000000000000240240000000000000421ee15fc3ae0000000000000000"
    "0000000000000000fffb90640000023108553d3c20082d40cafda30c018e58d33819d900014909adbf3542020021df6c970f"
    "58f590b3ae11281080d40b80e32765cceb57b3bf07c10040100c560ff04010d60f9fca06253dfca79fe53cff47bfa3c1f0fc"
    "4e04041d0c03e7eb02021c1fe8f78000003165df6b68bd63081020858204100c6fef28081cc4e1fe0875be9f772efd218e03"
    "7e90c701bf9ce5fddd262b980658e284009188b120280531bd26374de330a8e03eb21231fc893872570525062587061785ca"
    "c3221e07a4c0116074ea7c0d242e905917e161426d0d5a1917fc63850421621a2e5ffc5ca4d0e70e7132457ffc8a9911622c"
    "625d2efffe645e2f225d2e8347bfd60a8882a0a88bff9e0d0998113bc4c81802804028140c060380ed08af5203684a0bc470"
    "812ab8a915d86a913173174cd7210c851526c2c5c0cec2037ed17cbc8a3f915322f17bd60a88be1505445f85415b3f582a22"
    "3c13ffa7fffd4a00013198da6d2300b8057300c805730368101300780de3019c13633cf5d5732fe871130ea0257306f813f3"
    "0334104303ac0e4304040c03013404275a16d76cd3374fafa3fffb9244220802de20c6577c40004901595fef24010828252b"
    "ad7b22610085a6b5aee8867dbf5d83bd37db177757d28f66dca6337a28b7575fffffa000000004e266f649255928425de300"
    "70300c07e303a00f300846339b3328324f17030da11730c00331a11076d014bfa9a018a888d6307440fd1ab7097efff7fedf"
    "d3ff4d3ff4ffffac5bf7ff59188e596c0c79336100c2443ecd0ea094d0843ecc250128f9a4d35cce48cfc4041bf16e314f48"
    "09d786f6ca350d5b90f4d71151dbffaff6dfb3fddfffeb20000196b9206920b954a990a5b0806985846294ee7af4546e9796"
    "98f502018d4467562d159ee472534db767b58cd36d9af91ffdbaff79cf6d1f653f559ad78ad5324ca23280d9336d5435c28f"
    "30d3c7da35833ce8355e47ae30c20235362a58cac6936eae0e317135f1bcc520047171a779bd73ff9ffff711e9fb3ee46517"
    "feadd4eaff6fdffe8ee55d4394eef6fd99342100024608df6b6495ec4376b8986a086719880a47ac24818705ec44658e020a"
    "ec0f670bc472c3e7657c9abae9fb96fb7276374757d3446d9fffeafffa3ffd461d0586589566a32a872fd7";
// two minimal MPEG-2 Layer III frames: silent granules, decoding
// to silence at 576 samples per frame.
static const char kL3LsfTiny[] =
    "fff350c000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000fff350c000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000";

int to_s16_l3dec(float v) {
    // The s16 conversion the probe grades: half away from zero.
    return static_cast<int>(v * 32768.0f + (v >= 0.0f ? 0.5f : -0.5f));
}

} // namespace

TEST(mpeg1_layer_three_decodes_to_pcm) {
    using namespace litebird;
    std::string err;

    // cbr_44100's head: Info header frame plus two 128 kbps mono
    // frames. The tag's 576-sample encoder delay plus the synthesis
    // priming trims 1105 from the front and 47 from the back, leaving
    // one frame of audio; the spot samples are ffmpeg's own decode.
    const auto cbr = unhex_l3dec(kL3CbrHead);
    MpegAudioPcm pcm;
    assert(decode_mpeg_audio_layers_1_2(cbr.data(), cbr.size(), pcm, err));
    assert(pcm.status == MpegAudioPcm::Status::Ok);
    assert(pcm.layer == 3);
    assert(pcm.sample_rate == 44100);
    assert(pcm.num_channels == 1);
    assert(pcm.mpeg_frames == 3);
    assert(pcm.num_frames == 1152);
    assert(pcm.channels.size() == 1 && pcm.channels[0].size() == 1152);
    assert(to_s16_l3dec(pcm.channels[0][0]) == 267);
    assert(to_s16_l3dec(pcm.channels[0][1]) == 969);
    assert(to_s16_l3dec(pcm.channels[0][2]) == 1859);
    assert(to_s16_l3dec(pcm.channels[0][15]) == 10919);
    assert(to_s16_l3dec(pcm.channels[0][100]) == 118);
    assert(to_s16_l3dec(pcm.channels[0][500]) == -1038);
    assert(to_s16_l3dec(pcm.channels[0][1151]) == 1343);
    for (const float v : pcm.channels[0]) {
        const double a = v < 0 ? -double(v) : double(v);
        assert(a <= 1.0);
    }

    // vbr_44100's head: the same shape in joint stereo (mid/side on
    // the first frame), graded per channel against ffmpeg.
    const auto vbr = unhex_l3dec(kL3VbrHead);
    MpegAudioPcm pcm2;
    assert(decode_mpeg_audio_layers_1_2(vbr.data(), vbr.size(), pcm2, err));
    assert(pcm2.status == MpegAudioPcm::Status::Ok);
    assert(pcm2.layer == 3);
    assert(pcm2.num_channels == 2);
    assert(pcm2.mpeg_frames == 3);
    assert(pcm2.num_frames == 1152);
    assert(pcm2.channels.size() == 2 && pcm2.channels[0].size() == 1152 &&
           pcm2.channels[1].size() == 1152);
    assert(to_s16_l3dec(pcm2.channels[0][0]) == 110);
    assert(to_s16_l3dec(pcm2.channels[0][1]) == 720);
    assert(to_s16_l3dec(pcm2.channels[0][2]) == 1474);
    assert(to_s16_l3dec(pcm2.channels[0][15]) == 9275);
    assert(to_s16_l3dec(pcm2.channels[0][100]) == -169);
    assert(to_s16_l3dec(pcm2.channels[0][500]) == -907);
    assert(to_s16_l3dec(pcm2.channels[1][0]) == 97);
    assert(to_s16_l3dec(pcm2.channels[1][1]) == 836);
    assert(to_s16_l3dec(pcm2.channels[1][2]) == 1767);
    assert(to_s16_l3dec(pcm2.channels[1][15]) == 10571);
    assert(to_s16_l3dec(pcm2.channels[1][100]) == 11399);
    assert(to_s16_l3dec(pcm2.channels[1][500]) == 11256);
    for (const float v : pcm2.channels[0]) {
        const double a = v < 0 ? -double(v) : double(v);
        assert(a <= 1.0);
    }
    for (const float v : pcm2.channels[1]) {
        const double a = v < 0 ? -double(v) : double(v);
        assert(a <= 1.0);
    }

    // The low-sampling-frequency extension's Layer III (one granule
    // per frame, its own scalefactor scheme) decodes since phase
    // 1767, which carries the full grading; here the two minimal
    // frames answer two frames of silence.
    const auto lsf = unhex_l3dec(kL3LsfTiny);
    MpegAudioPcm pcm3;
    assert(decode_mpeg_audio_layers_1_2(lsf.data(), lsf.size(), pcm3, err));
    assert(pcm3.status == MpegAudioPcm::Status::Ok);
    assert(pcm3.layer == 3);
    assert(pcm3.sample_rate == 22050);
    assert(pcm3.num_channels == 1);
    assert(pcm3.mpeg_frames == 2);
    assert(pcm3.num_frames == 1152);
    assert(pcm3.channels.size() == 1 && pcm3.channels[0].size() == 1152);
    for (const float v : pcm3.channels[0]) assert(v == 0.0f);
}
