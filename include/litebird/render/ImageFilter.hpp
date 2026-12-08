#pragma once

#include "litebird/common/Color.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

enum class FilterType {
    None,
    Blur,
    Offset,
    Brightness,
    Contrast,
    Grayscale,
    Sepia,
    Invert,
    Opacity,
    DropShadow,
    // §4.12.5.1's remaining two functions. `HueRotate` keeps `amount` in whole
    // degrees, not a fraction, because the CSS value is an angle.
    HueRotate,
    Saturate,
    // The first primitive the SVG reference subset reaches that discards its
    // input rather than transforming it: `feFlood` paints the whole filter
    // region in one colour, whatever was drawn.
    Flood
};

struct FilterFunction {
    FilterType type{FilterType::None};
    float amount{0.0f};
    Color color{Color::black()};
    float dx{0.0f};
    float dy{0.0f};
    float blur_radius{0.0f};
    int offset_x{0};
    int offset_y{0};
    /// True when the shadow's colour was spelled `currentcolor` in the value
    /// the page set. `color` then holds the resolved colour, but a caller that
    /// re-resolves against a new environment (a restored state, a moved node)
    /// can tell the difference. A colour that merely *depends* on
    /// `currentcolor` — `rgb(from currentcolor r g b)` — does not set this;
    /// only the keyword itself does.
    bool color_is_currentcolor{false};

    bool operator==(const FilterFunction&) const = default;
};

class ImageFilter {
public:
    static void apply_filter(std::vector<Color>& pixels, int width, int height, const FilterFunction& filter);
    static void apply_filters(std::vector<Color>& pixels, int width, int height, const std::vector<FilterFunction>& filters);

    static void blur(std::vector<Color>& pixels, int width, int height, float radius);
    static void offset(std::vector<Color>& pixels, int width, int height, int dx, int dy);
    /// Every pixel becomes `colour`: `feFlood` discards its input (§15.24).
    static void flood(std::vector<Color>& pixels, const Color& colour);
    /// Apply the same normalized Gaussian kernel to an alpha/coverage plane.
    static void blur_alpha(std::vector<uint8_t>& alpha, int width, int height, double sigma);
    static void brightness(std::vector<Color>& pixels, float amount);
    static void contrast(std::vector<Color>& pixels, float amount);
    static void grayscale(std::vector<Color>& pixels, float amount);
    static void sepia(std::vector<Color>& pixels, float amount);
    static void invert(std::vector<Color>& pixels, float amount);
    static void opacity(std::vector<Color>& pixels, float amount);
    static void hue_rotate(std::vector<Color>& pixels, float degrees);
    static void saturate(std::vector<Color>& pixels, float amount);
    static void drop_shadow(std::vector<Color>& pixels, int width, int height, float dx, float dy, float blur_r, Color color);
};

} // namespace litebird
