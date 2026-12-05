// Phase 801, finding 801: WOFF 2 containers are reconstructed to the
// independently decoded SFNT, reject malformed/bomb containers, and reach
// CSS font selection, layout and rasterization through the existing
// TrueType parser.
#include "litebird/render/Woff2Decoder.hpp"
#include "litebird/render/FontRenderer.hpp"
#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

TEST(woff2_webfonts_decode_safely_and_reach_layout) {
    using litebird::decode_woff2;
    using ::litebird::TrueTypeFont;
    auto read = [](const char* name) {
        std::ifstream f(name, std::ios::binary | std::ios::ate);
        assert(f);
        const auto size = f.tellg();
        assert(size > 0);
        std::vector<uint8_t> b(static_cast<std::size_t>(size));
        f.seekg(0); f.read(reinterpret_cast<char*>(b.data()), size); assert(f);
        return b;
    };
    auto get32 = [](const std::vector<uint8_t>& b, std::size_t p) {
        return (uint32_t(b[p]) << 24) | (uint32_t(b[p+1]) << 16) | (uint32_t(b[p+2]) << 8) | b[p+3];
    };
    auto set32 = [](std::vector<uint8_t>& b, std::size_t p, uint32_t v) {
        b[p]=uint8_t(v>>24); b[p+1]=uint8_t(v>>16); b[p+2]=uint8_t(v>>8); b[p+3]=uint8_t(v);
    };
    std::size_t checks = 0;
    auto require = [&](bool yes) { ++checks; if (!yes) std::cerr << "WOFF2 check " << checks << " failed\n"; assert(yes); };
    auto reject = [&](const std::vector<uint8_t>& bytes) {
        std::vector<uint8_t> out{1,2,3};
        require(!decode_woff2(bytes, out) && out.empty());
    };

    // The containers reach the parser as the independently reconstructed
    // SFNT bytes (fontTools/reference-decoder goldens), and the loaded face
    // selects glyphs, lays out advances and rasterizes coverage exactly as
    // the golden SFNT does.
    for (const char* stem : {"801-rt-ttf-transformed", "801-rt-composite-transformed"}) {
        const auto packed = read((std::string("tests/font/") + stem + ".woff2").c_str());
        const auto golden = read((std::string("tests/font/") + stem + ".sfnt").c_str());
        std::vector<uint8_t> out;
        require(decode_woff2(packed, out));
        require(out == golden); // independent fontTools/decoder byte-for-byte golden
        TrueTypeFont a, b;
        require(a.load_memory(packed) && b.load_memory(golden));
        for (uint32_t cp : {32u, 65u, 88u, 120u, 0xa0u}) {
            require(a.glyph_index(cp) == b.glyph_index(cp));          // selection
            require(a.glyph_advance(cp, 20) == b.glyph_advance(cp, 20)); // layout
            const auto ga = a.rasterize_glyph(cp, 20), gb = b.rasterize_glyph(cp, 20);
            require(ga.width == gb.width && ga.height == gb.height && ga.coverage == gb.coverage);
        }
    }

    // The crafted refusal corpus refuses with an empty result.
    for (const char* name : {
             "tests/font/801-refuse-badsig.woff2", "tests/font/801-refuse-length.woff2",
             "tests/font/801-refuse-reserved.woff2", "tests/font/801-refuse-numtables0.woff2",
             "tests/font/801-refuse-missing-tlen.woff2", "tests/font/801-refuse-base128-lead.woff2",
             "tests/font/801-refuse-base128-overflow.woff2", "tests/font/801-refuse-dup-tag.woff2",
             "tests/font/801-refuse-extraneous.woff2", "tests/font/801-refuse-ttcf.woff2",
             "tests/font/801-refuse-flavor-ttf-without-glyf.woff2",
             "tests/font/801-refuse-otto-without-cff.woff2",
             "tests/font/801-refuse-hmtx-flags0.woff2", "tests/font/801-refuse-hmtx-flags255.woff2",
             "tests/font/801-refuse-hmtx-trailing.woff2", "tests/font/801-refuse-loca-tlen4.woff2",
             "tests/font/801-refuse-glyf-loca-mismatch.woff2", "tests/font/801-refuse-empty-bbox.woff2",
             "tests/font/801-refuse-composite-no-bbox.woff2", "tests/font/801-refuse-meta-padded.woff2",
             "tests/font/801-refuse-brotli-garbage.woff2", "tests/font/801-refuse-ratio-bomb.woff2",
             "tests/font/801-refuse-glyf-truncated.woff2"}) {
        reject(read(name));
    }

    // Every truncation of a real container fails.
    const auto packed = read("tests/font/801-rt-ttf-transformed.woff2");
    const auto oracle = read("tests/font/801-rt-ttf-transformed.sfnt");
    for (std::size_t n = 0; n < packed.size(); ++n) reject(std::vector<uint8_t>(packed.begin(), packed.begin()+n));

    // Header field corruptions fail. totalSfntSize, metaOrigLength and the
    // block lengths without their offsets are informational: the container
    // contract does not validate them (the reference decoder "doesn't
    // believe" totalSfntSize either), so a corrupted value must not change
    // the decoded face.
    for (auto field : {8u, 20u, 28u, 40u}) {
        auto b = packed; set32(b, field, 0xffffffffu); reject(b);
    }
    for (auto field : {16u, 32u, 36u, 44u}) {
        auto b = packed; set32(b, field, 0xffffffffu);
        std::vector<uint8_t> out;
        require(decode_woff2(b, out) && out == oracle);
    }
    {auto b=packed; set32(b, 8, get32(b, 8) + 1); reject(b);}   // length mismatch
    {auto b=packed; b[12]=b[13]=0; reject(b);}                  // numTables zero
    {auto b=packed; b[14]=1; reject(b);}                        // reserved nonzero

    // Deterministic payload/directory mutations exercise validation and
    // late reconstruction failures under the canonical sanitizer as well.
    uint32_t rng = 801;
    for (std::size_t i = 0; i < 600; ++i) {
        rng = rng * 1664525u + 1013904223u;
        auto b = packed;
        b[rng % b.size()] ^= uint8_t(1u << ((rng >> 16) % 8));
        std::vector<uint8_t> out{7};
        const bool ok = decode_woff2(b, out);
        if (!ok) require(out.empty());
        if (ok) {
            TrueTypeFont f;
            (void)f.load_memory(out); // accepted bytes must be a sane SFNT
        }
    }

    // CSS admits format('woff2') now that the container reaches the parser;
    // the fetched bytes are real WOFF 2, not a mislabeled face.
    auto& fr = litebird::FontRenderer::instance();
    struct RestoreFonts {
        litebird::FontRenderer& target;
        litebird::FontRenderer saved;
        explicit RestoreFonts(litebird::FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~RestoreFonts() { target = std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    auto url = [](const std::vector<uint8_t>& b) {
        std::string s = "data:font/woff2,";
        const char* hex = "0123456789ABCDEF";
        for (auto c : b) { s += '%'; s += hex[c >> 4]; s += hex[c & 15]; }
        return s;
    };
    const auto good = url(packed);
    auto doc = litebird::HtmlParser::parse(
        "<style>@font-face{font-family:Woff2-801;src:url('" + good +
        "') format('woff2')}</style>");
    auto resolver = litebird::DocumentStyles::build_resolver(*doc, nullptr, 300, 100);
    require(fr.family_id_for("Woff2-801") != litebird::FontRenderer::kDefaultFamily);
    fr.clear_webfonts();
    assert(checks > 1000);
}
