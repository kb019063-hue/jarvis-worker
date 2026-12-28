// Phase 745: AVIF still pictures decode to real pixels.
//
// Fixtures of tests/media/avif/corpus.json (generated with
// ImageMagick/libheif; reference RGBA decoded by libheif), embedded as
// bytes: the unit suites read no files. ImageDecoder::decode must return
// the reconstructed picture within the corpus tolerance, matching the
// make verify-avif grade of the same pixels.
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

// solid_black_4x4 (4x4)
static const char kAvifSolidBlack4x4[] =
    "0000001c667479706176696600000000617669666d6966316d696166000000ea6d657461000000000000002168646c72"
    "000000000000000070696374000000000000000000000000000000000e7069746d00000000000100000022696c6f6300"
    "00000044400001000100000000010e000100000000000000140000002369696e6600000000000100000015696e666502"
    "0000000001000061763031000000006a697072700000004b6970636f00000013636f6c726e636c780002000200068000"
    "00000c6176314381000c0000000014697370650000000000000004000000040000001070697869000000000308080800"
    "00001769706d610000000000000001000104818203840000001c6d64617412000a0518047d810832091000000007c824"
    "c662"
    ;
static const char kRefSolidBlack4x4[] =
    "000000ff000000ff000000ff000000ff000000ff000000ff000000ff000000ff000000ff000000ff000000ff000000ff"
    "000000ff000000ff000000ff000000ff"
    ;

// solid_red_1x1 (1x1)
static const char kAvifSolidRed1x1[] =
    "0000001c667479706176696600000000617669666d6966316d696166000000ea6d657461000000000000002168646c72"
    "000000000000000070696374000000000000000000000000000000000e7069746d00000000000100000022696c6f6300"
    "00000044400001000100000000010e0001000000000000001c0000002369696e6600000000000100000015696e666502"
    "0000000001000061763031000000006a697072700000004b6970636f00000013636f6c726e636c780002000200068000"
    "00000c6176314381000c0000000014697370650000000000000001000000010000001070697869000000000308080800"
    "00001769706d61000000000000000100010481820384000000246d64617412000a05180006042032111000000007c825"
    "4017c3378bf4496df8fc"
    ;
static const char kRefSolidRed1x1[] =
    "fe0000ff"
    ;

// quadrants_16x16_420 (16x16)
static const char kAvifQuadrants16x16420[] =
    "0000001c667479706176696600000000617669666d6966316d696166000000ea6d657461000000000000002168646c72"
    "000000000000000070696374000000000000000000000000000000000e7069746d00000000000100000022696c6f6300"
    "00000044400001000100000000010e000100000000000000270000002369696e6600000000000100000015696e666502"
    "0000000001000061763031000000006a697072700000004b6970636f00000013636f6c726e636c780002000200068000"
    "00000c6176314381000c0000000014697370650000000000000010000000100000001070697869000000000308080800"
    "00001769706d610000000000000001000104818203840000002f6d64617412000a06180cffd81080321b4430000014a7"
    "c2a78880faf234940fe5a77bc4ddc1bc1450ddee90"
    ;
static const char kRefQuadrants16x16420[] =
    "fe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000ff00fe02ff00fe02ff00fe02ff00fe02ff"
    "00fe02ff00fe02ff00fe02ff00fe02fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000ff"
    "00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02fffe0000fffe0000fffe0000fffe0000ff"
    "fe0000fffe0000fffe0000fffe0000ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff"
    "fe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000ff00fe02ff00fe02ff00fe02ff00fe02ff"
    "00fe02ff00fe02ff00fe02ff00fe02fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000ff"
    "00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02fffe0000fffe0000fffe0000fffe0000ff"
    "fe0000fffe0000fffe0000fffe0000ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff"
    "fe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000ff00fe02ff00fe02ff00fe02ff00fe02ff"
    "00fe02ff00fe02ff00fe02ff00fe02fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000fffe0000ff"
    "00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff00fe02ff0000feff0000feff0000feff0000feff"
    "0000feff0000feff0000feff0000fefffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01ff"
    "0000feff0000feff0000feff0000feff0000feff0000feff0000feff0000fefffefe01fffefe01fffefe01fffefe01ff"
    "fefe01fffefe01fffefe01fffefe01ff0000feff0000feff0000feff0000feff0000feff0000feff0000feff0000feff"
    "fefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01ff0000feff0000feff0000feff0000feff"
    "0000feff0000feff0000feff0000fefffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01ff"
    "0000feff0000feff0000feff0000feff0000feff0000feff0000feff0000fefffefe01fffefe01fffefe01fffefe01ff"
    "fefe01fffefe01fffefe01fffefe01ff0000feff0000feff0000feff0000feff0000feff0000feff0000feff0000feff"
    "fefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01ff0000feff0000feff0000feff0000feff"
    "0000feff0000feff0000feff0000fefffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01fffefe01ff"
    "0000feff0000feff0000feff0000feff0000feff0000feff0000feff0000fefffefe01fffefe01fffefe01fffefe01ff"
    "fefe01fffefe01fffefe01fffefe01ff"
    ;

// odd_gradient_13x9 (13x9)
static const char kAvifOddGradient13x9[] =
    "0000001c667479706176696600000000617669666d6966316d696166000000ea6d657461000000000000002168646c72"
    "000000000000000070696374000000000000000000000000000000000e7069746d00000000000100000022696c6f6300"
    "00000044400001000100000000010e0001000000000000005c0000002369696e6600000000000100000015696e666502"
    "0000000001000061763031000000006a697072700000004b6970636f00000013636f6c726e636c780002000200068000"
    "00000c6176314381000c000000001469737065000000000000000d000000090000001070697869000000000308080800"
    "00001769706d61000000000000000100010481820384000000646d64617412000a06180cf218108032501140000040c3"
    "db6758f00a4b75d9fbf878b9bdbee3fe4eb161fe9e8dfff5d1719e348e9cf532836b6073566c39aa472eab3b7bd2141b"
    "41fc72140febdfbbec8c92636769c995c3acc363e89e75b70687"
    ;
static const char kRefOddGradient13x9[] =
    "01007fff070585ff2a0180ff300786ff560080ff5c0686ff7e0080ff840686ffa9007fffb00686ffd30080ffd90586ff"
    "f70280ff131191ff191797ff3b1291ff421998ff671191ff6e1898ff901292ff961898ffbb1191ffc31999ffe61293ff"
    "ec1899ffff118fff014082ff064587ff294081ff2f4687ff554080ff5b4686ff7d4080ff834686ffa83f7fffaf4686ff"
    "d44081ffd94586fff74280ff135294ff185799ff3b5293ff415899ff675292ff6d5898ff8f5292ff955898ffba5191ff"
    "c25999ffe65293ffec5899ffff4f8dff027f80ff088586ff2a7f7fff318686ff57807fff5d8685ff7f8080ff858686ff"
    "aa7e80ffb18587ffd47f81ffda8587fff88182ff149192ff1a9798ff3c9191ff439898ff699291ff6f9897ff919292ff"
    "979898ffbc9092ffc39799ffe79294ffec9799ffff8e8fff02bf80ff07c485ff2abf80ff30c586ff57be81ff5dc487ff"
    "7ebf82ff84c588ffa9be82ffb0c589ffd3be82ffd9c488fff8c185ff13d091ff19d697ff3cd192ff42d798ff69d093ff"
    "6fd699ff90d194ff96d79affbbd094ffc3d89cffe6d195ffecd79bffffce92ff02fd7fff05ff82ff2bfc81ff2eff84ff"
    "58fd82ff5aff84ff80fd82ff83ff85ffaafd84ffacff86ffd8fd81ffdaff83fffefe81ff"
    ;

// checker_24x16 (24x16)
static const char kAvifChecker24x16[] =
    "0000001c667479706176696600000000617669666d6966316d696166000000ea6d657461000000000000002168646c72"
    "000000000000000070696374000000000000000000000000000000000e7069746d00000000000100000022696c6f6300"
    "00000044400001000100000000010e000100000000000000280000002369696e6600000000000100000015696e666502"
    "0000000001000061763031000000006a697072700000004b6970636f00000013636f6c726e636c780002000200068000"
    "00000c6176314381000c0000000014697370650000000000000018000000100000001070697869000000000308080800"
    "00001769706d61000000000000000100010481820384000000306d64617412000a061810efec0840321c44300000101a"
    "2910d956751ec7552444f6a0258f4a41e57170ce888f"
    ;
static const char kRefChecker24x16[] =
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    "1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ff"
    "e51e1effe51e1effe51e1effe51e1eff1e3be6ff1e3be6ff1e3be6ff1e3be6ffe51e1effe51e1effe51e1effe51e1eff"
    ;

// grayscale_16x16 (16x16)
static const char kAvifGrayscale16x16[] =
    "0000001c667479706176696600000000617669666d6966316d696166000000ea6d657461000000000000002168646c72"
    "000000000000000070696374000000000000000000000000000000000e7069746d00000000000100000022696c6f6300"
    "00000044400001000100000000010e000100000000000000240000002369696e6600000000000100000015696e666502"
    "0000000001000061763031000000006a697072700000004b6970636f00000013636f6c726e636c780002000200068000"
    "00000c6176314381000c0000000014697370650000000000000010000000100000001070697869000000000308080800"
    "00001769706d610000000000000001000104818203840000002c6d64617412000a06180cffd81080321810c000004001"
    "1f7e86379b07f3595f8bbeb63aef7f592aa0"
    ;
static const char kRefGrayscale16x16[] =
    "000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafff"
    "c0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff"
    "807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff"
    "403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff"
    "000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafff"
    "c0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff"
    "807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff"
    "403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff"
    "000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafff"
    "c0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff"
    "807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff"
    "403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff"
    "000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafff"
    "c0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff"
    "807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff"
    "403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff"
    "000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafff"
    "c0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff"
    "807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff000000ff100f10ff201f20ff302f30ff"
    "403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafffc0bfbfffd0cfcfffe0dfdffff0efefff"
    "000000ff100f10ff201f20ff302f30ff403f40ff504f50ff605f5fff706f6fff807f7fff908f8fffa09f9fffb0afafff"
    "c0bfbfffd0cfcfffe0dfdffff0efefff"
    ;

struct Fixture {
    const char* name;
    const char* avif;
    const char* ref;
    int width;
    int height;
    double max_mae;
    int max_channel_diff;
    double min_psnr;
};

const Fixture kFixtures[] = {
    {"solid_black_4x4", kAvifSolidBlack4x4, kRefSolidBlack4x4, 4, 4, 0.0, 0, 38.0},
    {"solid_red_1x1", kAvifSolidRed1x1, kRefSolidRed1x1, 1, 1, 2.0, 3, 38.0},
    {"quadrants_16x16_420", kAvifQuadrants16x16420, kRefQuadrants16x16420, 16, 16, 2.0, 8, 38.0},
    {"odd_gradient_13x9", kAvifOddGradient13x9, kRefOddGradient13x9, 13, 9, 2.0, 8, 38.0},
    {"checker_24x16", kAvifChecker24x16, kRefChecker24x16, 24, 16, 2.5, 10, 38.0},
    {"grayscale_16x16", kAvifGrayscale16x16, kRefGrayscale16x16, 16, 16, 2.0, 6, 38.0},
};

void check_fixture(const Fixture& fx) {
    using namespace litebird;
    auto avif = unhex(fx.avif);
    auto ref = unhex(fx.ref);
    auto img = ImageDecoder::decode_bytes(avif.data(), avif.size(), "image/avif");
    assert(img != nullptr);
    assert(img->is_valid());
    assert(img->width == fx.width);
    assert(img->height == fx.height);
    double abs_sum = 0.0;
    double sq_sum = 0.0;
    int max_diff = 0;
    const size_t n = ref.size();
    for (size_t i = 0; i < n; ++i) {
        const uint32_t px = img->pixels[i / 4];
        const uint8_t got = (i % 4 == 0) ? uint8_t((px >> 16) & 0xFF)
                            : (i % 4 == 1) ? uint8_t((px >> 8) & 0xFF)
                            : (i % 4 == 2) ? uint8_t(px & 0xFF)
                            : uint8_t((px >> 24) & 0xFF);
        const int diff = std::abs(int(got) - int(ref[i]));
        abs_sum += diff;
        sq_sum += double(diff) * diff;
        if (diff > max_diff) max_diff = diff;
    }
    const double mae = abs_sum / double(n);
    const double mse = sq_sum / double(n);
    const double psnr = mse == 0.0 ? 99.0 : 10.0 * std::log10(255.0 * 255.0 / mse);
    assert(mae <= fx.max_mae);
    assert(max_diff <= fx.max_channel_diff);
    assert(psnr >= fx.min_psnr);
}

} // namespace

TEST(avif_still_pictures_decode_within_libheif_reference_tolerance) {
    for (const auto& fx : kFixtures) check_fixture(fx);
}
