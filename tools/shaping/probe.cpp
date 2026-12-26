// Test-only adapter: no second implementation of shaping lives here.
#include "litebird/render/FontRenderer.hpp"
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        if (argc < 3 || (std::string(argv[2]) != "ltr" && std::string(argv[2]) != "rtl"))
            throw std::runtime_error(
                "usage: shaping-probe FONT ltr|rtl [--lang BCP47] [--caps=HEX] [hex codepoints...]");
        litebird::TrueTypeFont font;
        if (!font.load_file(argv[1])) throw std::runtime_error("cannot load font");
        // `--caps=HEX` asks the same face for CSS `font-variant-caps`' features
        // (Phase 1349); `--lang BCP47` shapes under the language systems the
        // subtag names (Phase 1350, `sr` -> `SRB `); without them the probe
        // answers what it always answered, which is what the shaping oracle's
        // own cases compare.
        uint8_t caps_flags = litebird::TrueTypeFont::kCapsNone;
        std::string language;
        int argi = 3;
        while (argi < argc) {
            const std::string arg = argv[argi];
            if (arg == "--lang" && argi + 1 < argc) {
                language = argv[argi + 1];
                argi += 2;
            } else if (arg.rfind("--caps=", 0) == 0) {
                const std::string hex = arg.substr(7);
                size_t end;
                const unsigned long v = std::stoul(hex, &end, 16);
                if (end != hex.size() || v > 0xFFu) throw std::runtime_error("invalid caps flags");
                caps_flags = static_cast<uint8_t>(v);
                argi += 1;
            } else {
                break;
            }
        }
        std::vector<uint32_t> text;
        for (; argi < argc; ++argi) {
            size_t end;
            auto cp = std::stoul(argv[argi], &end, 16);
            if (argv[argi][end] || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
                throw std::runtime_error("invalid Unicode scalar");
            text.push_back(cp);
        }
        // Phase 1350: `--lang` shapes under the language systems a BCP-47
        // subtag names (`sr` -> `SRB `); without it the run is `und`, the
        // script's `defaultLangSys`.
        auto glyphs = font.shape_glyphs(text, true, std::string(argv[2]) == "rtl",
                                        litebird::TrueTypeFont::kLigNormal, {}, caps_flags,
                                        litebird::ot_language_tags(language));
        std::cout << "[";
        bool first = true;
        for (const auto& g : glyphs) {
            if (!first) std::cout << ",";
            first = false;
            std::cout << "[" << g.glyph << "," << g.x_advance << "," << g.y_advance
                      << "," << g.x_offset << "," << g.y_offset << "," << g.cluster << "]";
        }
        std::cout << "]\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 2;
    }
}
