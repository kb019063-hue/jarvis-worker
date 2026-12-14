// Actual Litebird glyph coverage, addressed by Unicode scalar. No rendering approximation.
// Usage: glyph_coverage_probe FONT.ttf INTEGER_PX HEX_CODEPOINT [...]
#include "litebird/render/FontRenderer.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
int main(int argc, char** argv) {
    if (argc < 4) { std::cerr << "expected font, integer size, and codepoints\n"; return 2; }
    litebird::TrueTypeFont font;
    if (!font.load_file(argv[1])) { std::cerr << "font load failed\n"; return 2; }
    const int px = std::stoi(argv[2]);
    if (px < 6 || px > 160) { std::cerr << "size outside rasterizer range\n"; return 2; }
    std::cout << "[";
    for (int i = 3; i < argc; ++i) {
        const auto cp = static_cast<uint32_t>(std::stoul(argv[i], nullptr, 16));
        const auto gid = font.glyph_index(cp);
        if (!gid) { std::cerr << "missing glyph " << argv[i] << '\n'; return 2; }
        const auto g = font.rasterize_glyph_index(gid, px);
        if (i > 3) std::cout << ',';
        std::cout << "{\"codepoint\":" << cp << ",\"glyph\":" << gid << ",\"size\":" << px
                  << ",\"x\":" << g.bearing_x << ",\"y\":" << -g.bearing_y
                  << ",\"width\":" << g.width << ",\"height\":" << g.height << ",\"coverage\":[";
        for (size_t j = 0; j < g.coverage.size(); ++j) {
            if (j) std::cout << ',';
            std::cout << static_cast<unsigned>(g.coverage[j]);
        }
        std::cout << "]}";
    }
    std::cout << "]\n";
}
