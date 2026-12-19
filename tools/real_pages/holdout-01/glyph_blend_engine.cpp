// Sample BitmapRenderer's real opaque-destination set_pixel/blend_over path.
// Text coverage has already been folded into the source alpha exactly as in
// DrawTextCommand; single-pixel rectangles exercise the same unclipped path.
#include "litebird/render/BitmapRenderer.hpp"
#include <iostream>
int main() {
    using namespace litebird;
    const Color bg[] = {{255,255,255}, {239,239,239}, {49,95,162}, {239,239,239}};
    const Color fg[] = {{0,0,0,255}, {0,0,0,255}, {212,41,83,255}, {0,0,0,128}};
    BitmapRenderer image(256, 4);
    DisplayList list;
    for (int y = 0; y < 4; ++y) {
        list.add(DrawRectCommand{Rect(0, y, 256, 1), bg[y]});
        for (int cov = 0; cov < 256; ++cov) {
            Color source = fg[y];
            source.a = static_cast<uint8_t>((static_cast<unsigned>(source.a) * cov + 127u) / 255u);
            list.add(DrawRectCommand{Rect(cov, y, 1, 1), source});
        }
    }
    image.render(list);
    std::cout << '[';
    for (int y = 0; y < 4; ++y) {
        if (y) std::cout << ',';
        std::cout << '[';
        for (int x = 0; x < 256; ++x) {
            if (x) std::cout << ',';
            auto c = image.get_pixel(x, y);
            std::cout << '[' << unsigned(c.r) << ',' << unsigned(c.g) << ','
                      << unsigned(c.b) << ',' << unsigned(c.a) << ']';
        }
        std::cout << ']';
    }
    std::cout << "]\n";
}
