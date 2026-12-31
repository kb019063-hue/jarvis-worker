// Phase 1767: LSF (MPEG-2/2.5) Layer III decodes to PCM.
//
// Fixture excerpts (the Xing/Info header frame and the seven frames
// after it from the corpus's cbr_22050.mp3 and cbr_24000.mp3, the
// ffmpeg-muxed files the demux half grades), embedded as hex: the
// unit suites read no files. The suite grades the decode the same
// rules the make verify-media-webgl-codecs demux half grades the
// corpus with — the header frame skipped into the reservoir, the
// LAME/Lavf tag's delay trimmed through the synthesis priming, one
// granule per frame.
namespace {

std::vector<uint8_t> unhex_lsf3(const char* hex) {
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

// cbr_22050.mp3's first eight frames: the Info header at
// 64 kbps mono 22.05 kHz and the seven frames after it.
static const char kLsfCbr22050Head[] =
    "fff380c0000000000000000000496e666f0000000f0000002900002248000c0c12121818181e1e2424242a2a30303036"
    "363c3c43434349494f4f4f55555b5b5b61616767676d6d73737979797f7f8686868c8c92929298989e9ea4a4a4aaaab0"
    "b0b0b6b6bcbcbcc3c3c9c9c9cfcfd5d5dbdbdbe1e1e7e7e7ededf3f3f3f9f9ffff000000004c61766600000000000000"
    "000000000000000000002402400000000000002248d6648cb80000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000fff380c4001af062a03f4f18000bd6dbb7e699a6699a669a1ee6c0861070bf01"
    "dc02300ec15638ceb6778f1e3c78f01004c1f07c1fe7383fe1894f7f29e7f94773fca7bfa38200f83e0f83e0e0201828"
    "1807c1f789c08083a807cfe8f07c1f07c1f07010040100c03e0f83e0f8101004010703e0f83f4140416c44a0c3060302"
    "0100a060155914b48bb693d4c18210557f0d6166ac603600e316488b9420eb9867208e80e903d7f075021407b7e24a17"
    "90b48eeff18612e2447a8e1ffcc87b0f6312e974cbfff1ec3d8c47a8f5322f17fff382c45721736eb59f9a68028c7fff"
    "f2e97522f179145152492d1ffffffcbaa2f24b451524eb45a97fffffffe8ab5aa648a262924648a25d4922490a525dbf"
    "ee4390ee4398c3ed4d33cbf622023011639b010c640c045d928af2b862312cb1baf4f4f6c88787bc0c3fc0001e0001d0"
    "c11e1e3fc3cfe018fe0008e0008e8619d0f3f30f3f0037e000ec000c8e18e8e1ef8e1fe0007e0001e0023c3c77878fe0"
    "78fe0009c000ccc00ccc3cfcc3df003df0001d0003c3c03c3c3fc3c7f800fe0008f0033a3d8091e8c0420c3c50c5c68c"
    "6cfff382c49522306ea43fdb18014812065910b17998bd1bbaf1f0449d03b98803181851898d18a871858421ac41398b"
    "bc8064c275a85ac80300603c5a844106a074453e84922489262eb47462627bcd1d19192ead972e5cf7d56ae5d6faad5a"
    "b5d9ab2b5dacd9aa82e414159050d8a0c7620a2b10536104ba1053f20a7c506f8a0bf1417c2867850df8477829be0a6f"
    "22bb8147702bfb0bfa0bfd15f95ff21bf91df17ff177e2ef85ff09c0401a7136a52e255285406b8e0030b012034030c2"
    "bc080c36801458034c0b44822e60460c662bfff382c4d02a314a70015b6001220a668290a61280149d66170002040000"
    "c46630c2008e7781c108793a0d084932888030c3ff8070916302818746789b856c69e26febfc6818d38be0340035f2ac"
    "ce68e323144cec85ffd73dd64e8480852e8334b60c589b346314c32b404a4ff7fafcf8de51c38f25b964086222985098"
    "60f2298087a6101c187c763227fdffffe5ff2f963691bd4092bbf2c303028c16112dd8082860d0397ec3828020b9101b"
    "ff9f9e3ffbfd6f19b97ea862f7eac5e474b0fc2ec930543826180a0e069301c0c0a050fff382c4eb56d416651f9ee002"
    "05248c06002d4a5f014042200ffffffffffffeff9f4f3fcb73fcb73f8676f0fb78712582a002a0050610448232e626d2"
    "09cb80ad882e5b45a88d65f0fffefffefffff9afffffffeeb9fae735873f0e7e1cee1cfe3dad49b469ad39b33116bcfc"
    "aed654fab0d6e4f8b496c0dcdbab7083d500a6b24d6f998665b85a86450170202206094081598a0239c547e18a61e0f0"
    "3d4ad6620e54b66a356bf1e56a6090765839b81a7491606655c2205415760aba48a9dace89712aced6751897acef12f5"
    "86fffffefff382c45317e06e845fdd080022ea3dc45d47b96ea3dff2b925a00724bb6dbfff92c488b99fc2686eadb11d"
    "1010502234c48080e2f312caeaf191b6ed215e295b375c8da1284012b4b16c592decc68331a0f50f4f1084492f5d12f4"
    "c190518759301884cc6393324e3e0c41f66b8dc3e8839e241d1c411424ed5c4e184b8294b9a48b8264cb4819090380ff"
    "479f88c3fd2e7226ce45939d98d06534df1d6c474369d6bc742fa16be85a9150a755a71613ed09f4b104469075513865"
    "2109d216a62109125e982587c1603bce3370e02fe7fff382c4b7503c16bdbe7e5e52997c4196c4d16f5a2d8a92decc5c"
    "d5c5c14a5cd745c13265a64cb441c07fa166e230e74a17f692f8b269b31a0ca68309a6c4682e4eb5e3a1308422d0b442"
    "30ff479f897391a0e75a39194e77234d88d0613ad74742f9d6be85a910845a3cfc583fd2873b49c8e273b31c8e274309"
    "d6c4742e4eb5e3a1790853a1688541feb69c5b391a0e772391950f8c10811848027b98201a2018682058743884c44682"
    "120c85186d5414ba6525c3a1a0e21516050128f203998af5644db3497b5951a0248220a81295";
// cbr_24000.mp3's first eight frames: the Info header and
// the seven joint-stereo frames after it at 24 kHz.
static const char kLsfCbr24000Head[] =
    "fff384000000000000000000000000000000000000496e666f0000000f0000002c000021c0000b0b111116161c1c1c22"
    "2227272d2d33333338383e3e44444949494f4f55555b5b5b606066666c6c71717177777d7d82828888888e8e93939999"
    "999f9fa4a4aaaab0b0b0b6b6bbbbc1c1c7c7c7ccccd2d2d8d8d8dddde3e3e9e9eeeeeef4f4fafaffff000000004c6176"
    "66000000000000000000000000000000000024024000000000000021c0bb7479a3000000000000000000000000000000"
    "fff38464000c8431541fa78c000c1852883f5800020cdadbb7e87a1e879a6699d6ab910c1eb13708f829c0ce0e710f25"
    "ea389478f1e3c0401307c1f07f9ce0f9fca06253940feb073cff29efe8f7f46a0401f0fc4e04041d200f9fc0818e1fe8"
    "e501f07c1f07c0808020080601f07c1f07c0808020188f07cf905b6d0008dc6dff76dadb3b81d600c463ce4f35369501"
    "ef517f0b285c46495a582707c3e85021ffeb3ffbba7ddd3eee95300858c2e20ab1cd41663b6c1ee1000c429f44646154"
    "fff38444160ac49d4400ce340015595ebccb99500011f210667320186c2c8c3469b33800f2003d0036fe16e05a816a13"
    "dff1311192487b0e2ffc9a3d47a99178bdffe625d2ea46c5e3bf950903425097fc1a129d0ede6db4924becd6bff92b4b"
    "e673edca7d27cf641408eb7678d0fa0410217a2278219312110f87c6f85f93c5b34d438ef8fdcf233d4d374fd8f731bf"
    "ff921c041dff0c1f2ef3fffcbc3f2939fffd1394cfffffffd13885db74d3772f698320f9898659d3a9818d6611d04c39"
    "fff38444150adcb73e00cec00015d1eeac019868008cc609cfee813021172203e28619018602803f8b843018d3ff0bab"
    "21c38098ffc821e1c074afffe5f3795cc0d3fff4109a2607ffbc080073bff9703d453ffff4e8d2e8bf3fffeb040c3eae"
    "fe8d51505413665d1c014e09111d7f248618737fcc871189e277fe489750312e9afffacc4ba94c4cbfff496646cea492"
    "ffffea3244602a3415fff58480a0d281a5057fffcb02a2a1a2a74a91160eaa3122730212a6dfecd6650e03051f4c94c0"
    "fff38444110a509f4600cdc00014f9ca88cb9a6800bb46386a6f4665410fb99f80422780e58c9db8a484ec354817f92a"
    "44499274a5ff974c8f991b18fffa462c62c65fe1d0e9d050effa0f054f1d0937ffde3f57fffeb3c0249249ffff666b0d"
    "f2ff874300019801c940e07210838a85947e001705d12bff0df1c078b3ff3740b889bfff92e70d0a09bfffee85349034"
    "ffffd699b860cabffd21630d7ffffd01136cd23bfffff31a503535f947d387054120e3340ccd9b7a337890d3d8d2b500"
    "fff38444150ab4f32e00ce280015c126a0019b6800e6b9c4cdffa861300982809f9c048059fe05e2a12053ffe3c88724"
    "5fff1b9878dcc3ffff1bb1e4ec793ffffec793b1e5d8f2fffe80f97787d2fffff36979b4bcda0e884032bffe230d55d2"
    "92100f2a009b63f18802982cfbd46972ccec1d219439daf87287b9007aeaf93893362e9cffd46c898a0fffe6424059bf"
    "c041d0088dffe55805240616fff2cd730022a558fffff68e164b5cc8aa121907125acbd5fd33a964caadd03354c01760"
    "fff38444130aa07b4800ce3c001579e67c019d3800333cc83750e798087110a67f720b10cb0e8534793fe781c6643242"
    "de2dffeab50446764de31f1fffe8fde523bcc7ca03823087f07054202ccff58a0b0a8a359ffd6affffa68ef85030f301"
    "40d69e06024e1e6f4c1e010ea93f8042b9d9815060c1f8882d09ffc1f8f0b024ffc7dc5e61fffe59cc3149fffe4d1881"
    "f7ffffd8fa1862b93fff521107c81cffff4dce49f47fffff7bd0e37753028249116471874b9542b54d2005a8d44b7b8d"
    "fff38444130a90af2664cf40001430eabc019358001747d4daa75f4d0d09d0e063388c17c130b2260ac0665da3095042"
    "0c01dfc5c0398383fc3a426d034ffc9b2b91341fffcdcc0d0d287ffe681f3e07ffb1c8fffcde844fdb17204c8522f540"
    "fb06141401604f70d012cf24791fc8e4c37356d3bff5cd1469f98ee7ff7a14b038499e1c0741839b3acd844c824bff01"
    "8b183e04077ffc082a6d80322036ffffb9a04401183d8355700492728945a2d168b450000000d41e25d839bf3ac999ca";

int to_s16_lsf3(float v) {
    // The s16 conversion the probe grades: half away from zero.
    return static_cast<int>(v * 32768.0f + (v >= 0.0f ? 0.5f : -0.5f));
}

} // namespace

TEST(lsf_layer_three_decodes_to_pcm) {
    using namespace litebird;
    std::string err;

    // cbr_22050's head: Info header frame plus seven 64 kbps mono
    // frames. The tag's 576-sample encoder delay plus the synthesis
    // priming trims 1105 samples from the front and the tag's
    // padding (less the priming) from the back; the spot samples are
    // ffmpeg's own decode, matched to the step.
    const auto cbr = unhex_lsf3(kLsfCbr22050Head);
    MpegAudioPcm pcm;
    assert(decode_mpeg_audio_layers_1_2(cbr.data(), cbr.size(), pcm, err));
    assert(pcm.status == MpegAudioPcm::Status::Ok);
    assert(pcm.layer == 3);
    assert(pcm.sample_rate == 22050);
    assert(pcm.num_channels == 1);
    assert(pcm.mpeg_frames == 8);
    assert(pcm.num_frames == 2880);
    assert(pcm.channels.size() == 1 && pcm.channels[0].size() == 2880);
    assert(to_s16_lsf3(pcm.channels[0][0]) == 183);
    assert(to_s16_lsf3(pcm.channels[0][1]) == 1808);
    assert(to_s16_lsf3(pcm.channels[0][2]) == 3442);
    assert(to_s16_lsf3(pcm.channels[0][15]) == 12606);
    assert(to_s16_lsf3(pcm.channels[0][100]) == -317);
    assert(to_s16_lsf3(pcm.channels[0][500]) == -1783);
    assert(to_s16_lsf3(pcm.channels[0][2879]) == 4086);
    for (const float v : pcm.channels[0]) {
        const double a = v < 0 ? -double(v) : double(v);
        assert(a <= 1.0);
    }

    // cbr_24000's head: the same shape in joint stereo at 24 kHz
    // (mid/side on the frames after the header), graded per channel
    // against ffmpeg.
    const auto js = unhex_lsf3(kLsfCbr24000Head);
    MpegAudioPcm pcm2;
    assert(decode_mpeg_audio_layers_1_2(js.data(), js.size(), pcm2, err));
    assert(pcm2.status == MpegAudioPcm::Status::Ok);
    assert(pcm2.layer == 3);
    assert(pcm2.sample_rate == 24000);
    assert(pcm2.num_channels == 2);
    assert(pcm2.mpeg_frames == 8);
    assert(pcm2.num_frames == 2880);
    assert(pcm2.channels.size() == 2 && pcm2.channels[0].size() == 2880 &&
           pcm2.channels[1].size() == 2880);
    assert(to_s16_lsf3(pcm2.channels[0][0]) == -2);
    assert(to_s16_lsf3(pcm2.channels[0][1]) == 1440);
    assert(to_s16_lsf3(pcm2.channels[0][2]) == 2979);
    assert(to_s16_lsf3(pcm2.channels[0][15]) == 13110);
    assert(to_s16_lsf3(pcm2.channels[0][100]) == -11506);
    assert(to_s16_lsf3(pcm2.channels[0][500]) == 11500);
    assert(to_s16_lsf3(pcm2.channels[1][0]) == 360);
    assert(to_s16_lsf3(pcm2.channels[1][1]) == 1605);
    assert(to_s16_lsf3(pcm2.channels[1][2]) == 3001);
    assert(to_s16_lsf3(pcm2.channels[1][15]) == 9595);
    assert(to_s16_lsf3(pcm2.channels[1][100]) == 10745);
    assert(to_s16_lsf3(pcm2.channels[1][500]) == -2682);
    for (const float v : pcm2.channels[0]) {
        const double a = v < 0 ? -double(v) : double(v);
        assert(a <= 1.0);
    }
    for (const float v : pcm2.channels[1]) {
        const double a = v < 0 ? -double(v) : double(v);
        assert(a <= 1.0);
    }
}
