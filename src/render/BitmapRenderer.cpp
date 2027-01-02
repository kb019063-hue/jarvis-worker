#include "litebird/render/BitmapRenderer.hpp"
#include "litebird/render/FontRenderer.hpp"
#include <fstream>
#include <cstring>
#include <algorithm>
#include <cmath>

namespace litebird {

// Embedded minimal 8x8 monochrome font for basic printable ASCII characters (32 to 126)
// A simple 5x7 / 8x8 standard font representation
static const uint8_t FONT_8X8[96][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // 32 ' '
    {0x18,0x3c,0x3c,0x18,0x18,0x00,0x18,0x00}, // 33 '!'
    {0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00}, // 34 '"'
    {0x6c,0x6c,0xfe,0x6c,0xfe,0x6c,0x6c,0x00}, // 35 '#'
    {0x18,0x7e,0xc0,0x7c,0x06,0xfc,0x18,0x00}, // 36 '$'
    {0x00,0xc6,0xcc,0x18,0x30,0x66,0xc6,0x00}, // 37 '%'
    {0x38,0x6c,0x38,0x76,0xdc,0xcc,0x76,0x00}, // 38 '&'
    {0x30,0x30,0x10,0x20,0x00,0x00,0x00,0x00}, // 39 '''
    {0x0c,0x18,0x30,0x30,0x30,0x18,0x0c,0x00}, // 40 '('
    {0x30,0x18,0x0c,0x0c,0x0c,0x18,0x30,0x00}, // 41 ')'
    {0x00,0x66,0x3c,0xff,0x3c,0x66,0x00,0x00}, // 42 '*'
    {0x00,0x18,0x18,0x7e,0x18,0x18,0x00,0x00}, // 43 '+'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, // 44 ','
    {0x00,0x00,0x00,0x7e,0x00,0x00,0x00,0x00}, // 45 '-'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, // 46 '.'
    {0x06,0x0c,0x18,0x30,0x60,0xc0,0x80,0x00}, // 47 '/'
    {0x7c,0xc6,0xce,0xd6,0xe6,0xc6,0x7c,0x00}, // 48 '0'
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7e,0x00}, // 49 '1'
    {0x7c,0xc6,0x06,0x1c,0x30,0x60,0xfe,0x00}, // 50 '2'
    {0x7c,0xc6,0x06,0x3c,0x06,0xc6,0x7c,0x00}, // 51 '3'
    {0x1c,0x3c,0x6c,0xcc,0xfe,0x0c,0x1e,0x00}, // 52 '4'
    {0xfe,0xc0,0xfc,0x06,0x06,0xc6,0x7c,0x00}, // 53 '5'
    {0x38,0x60,0xc0,0xfc,0xc6,0xc6,0x7c,0x00}, // 54 '6'
    {0xfe,0xc6,0x0c,0x18,0x30,0x30,0x30,0x00}, // 55 '7'
    {0x7c,0xc6,0xc6,0x7c,0xc6,0xc6,0x7c,0x00}, // 56 '8'
    {0x7c,0xc6,0xc6,0x7e,0x06,0x0c,0x78,0x00}, // 57 '9'
    {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}, // 58 ':'
    {0x00,0x18,0x18,0x00,0x18,0x18,0x30,0x00}, // 59 ';'
    {0x0c,0x18,0x30,0x60,0x30,0x18,0x0c,0x00}, // 60 '<'
    {0x00,0x00,0x7e,0x00,0x7e,0x00,0x00,0x00}, // 61 '='
    {0x30,0x18,0x0c,0x06,0x0c,0x18,0x30,0x00}, // 62 '>'
    {0x7c,0xc6,0x0c,0x18,0x18,0x00,0x18,0x00}, // 63 '?'
    {0x7c,0xc6,0xde,0xde,0xdc,0xc0,0x7c,0x00}, // 64 '@'
    {0x38,0x6c,0xc6,0xfe,0xc6,0xc6,0xc6,0x00}, // 65 'A'
    {0xfc,0x66,0x66,0x7c,0x66,0x66,0xfc,0x00}, // 66 'B'
    {0x3c,0x66,0xc0,0xc0,0xc0,0x66,0x3c,0x00}, // 67 'C'
    {0xf8,0x6c,0x66,0x66,0x66,0x6c,0xf8,0x00}, // 68 'D'
    {0xfe,0x62,0x68,0x78,0x68,0x62,0xfe,0x00}, // 69 'E'
    {0xfe,0x62,0x68,0x78,0x68,0x60,0xf0,0x00}, // 70 'F'
    {0x3c,0x66,0xc0,0xc0,0xce,0x66,0x3e,0x00}, // 71 'G'
    {0xc6,0xc6,0xc6,0xfe,0xc6,0xc6,0xc6,0x00}, // 72 'H'
    {0x7e,0x18,0x18,0x18,0x18,0x18,0x7e,0x00}, // 73 'I'
    {0x1e,0x0c,0x0c,0x0c,0xcc,0xcc,0x78,0x00}, // 74 'J'
    {0xe6,0x66,0x6c,0x78,0x6c,0x66,0xe6,0x00}, // 75 'K'
    {0xf0,0x60,0x60,0x60,0x62,0x66,0xfe,0x00}, // 76 'L'
    {0xc6,0xee,0xfe,0xfe,0xd6,0xc6,0xc6,0x00}, // 77 'M'
    {0xc6,0xe6,0xf6,0xfe,0xde,0xce,0xc6,0x00}, // 78 'N'
    {0x7c,0xc6,0xc6,0xc6,0xc6,0xc6,0x7c,0x00}, // 79 'O'
    {0xfc,0x66,0x66,0x7c,0x60,0x60,0xf0,0x00}, // 80 'P'
    {0x7c,0xc6,0xc6,0xc6,0xd6,0x7c,0x0e,0x00}, // 81 'Q'
    {0xfc,0x66,0x66,0x7c,0x6c,0x66,0xe6,0x00}, // 82 'R'
    {0x7c,0xc6,0x60,0x38,0x0c,0xc6,0x7c,0x00}, // 83 'S'
    {0x7e,0x7e,0x5a,0x18,0x18,0x18,0x3c,0x00}, // 84 'T'
    {0xc6,0xc6,0xc6,0xc6,0xc6,0xc6,0x7c,0x00}, // 85 'U'
    {0xc6,0xc6,0xc6,0xc6,0x6c,0x38,0x10,0x00}, // 86 'V'
    {0xc6,0xc6,0xd6,0xfe,0xfe,0xee,0xc6,0x00}, // 87 'W'
    {0xc6,0x6c,0x38,0x38,0x6c,0xc6,0xc6,0x00}, // 88 'X'
    {0x66,0x66,0x66,0x3c,0x18,0x18,0x3c,0x00}, // 89 'Y'
    {0xfe,0xc6,0x8c,0x18,0x32,0x66,0xfe,0x00}, // 90 'Z'
    {0x3c,0x30,0x30,0x30,0x30,0x30,0x3c,0x00}, // 91 '['
    {0xc0,0x60,0x30,0x18,0x0c,0x06,0x02,0x00}, // 92 '\'
    {0x3c,0x0c,0x0c,0x0c,0x0c,0x0c,0x3c,0x00}, // 93 ']'
    {0x10,0x38,0x6c,0xc6,0x00,0x00,0x00,0x00}, // 94 '^'
    {0x00,0x00,0x00,0x00,0x00,0x00,0xff,0x00}, // 95 '_'
    {0x30,0x18,0x0c,0x00,0x00,0x00,0x00,0x00}, // 96 '`'
    {0x00,0x00,0x78,0x0c,0x7c,0xcc,0x76,0x00}, // 97 'a'
    {0xe0,0x60,0x7c,0x66,0x66,0x66,0xdc,0x00}, // 98 'b'
    {0x00,0x00,0x7c,0xc6,0xc0,0xc6,0x7c,0x00}, // 99 'c'
    {0x1c,0x0c,0x7c,0xcc,0xcc,0xcc,0x76,0x00}, // 100 'd'
    {0x00,0x00,0x7c,0xc6,0xfe,0xc0,0x7c,0x00}, // 101 'e'
    {0x1c,0x36,0x30,0x78,0x30,0x30,0x78,0x00}, // 102 'f'
    {0x00,0x00,0x76,0xcc,0xcc,0x7c,0x0c,0xf8}, // 103 'g'
    {0xe0,0x60,0x6c,0x76,0x66,0x66,0xe6,0x00}, // 104 'h'
    {0x18,0x00,0x38,0x18,0x18,0x18,0x3c,0x00}, // 105 'i'
    {0x06,0x00,0x0e,0x06,0x06,0x66,0x3c,0x00}, // 106 'j'
    {0xe0,0x60,0x66,0x6c,0x78,0x6c,0xe6,0x00}, // 107 'k'
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3c,0x00}, // 108 'l'
    {0x00,0x00,0xec,0xfe,0xd6,0xd6,0xd6,0x00}, // 109 'm'
    {0x00,0x00,0xdc,0x66,0x66,0x66,0x66,0x00}, // 110 'n'
    {0x00,0x00,0x7c,0xc6,0xc6,0xc6,0x7c,0x00}, // 111 'o'
    {0x00,0x00,0xdc,0x66,0x66,0x7c,0x60,0xf0}, // 112 'p'
    {0x00,0x00,0x76,0xcc,0xcc,0x7c,0x0c,0x1e}, // 113 'q'
    {0x00,0x00,0xdc,0x76,0x60,0x60,0xf0,0x00}, // 114 'r'
    {0x00,0x00,0x7c,0xc0,0x7c,0x06,0xfc,0x00}, // 115 's'
    {0x30,0x30,0xfc,0x30,0x30,0x34,0x18,0x00}, // 116 't'
    {0x00,0x00,0xcc,0xcc,0xcc,0xcc,0x76,0x00}, // 117 'u'
    {0x00,0x00,0xc6,0xc6,0x6c,0x38,0x10,0x00}, // 118 'v'
    {0x00,0x00,0xc6,0xd6,0xfe,0xee,0xc6,0x00}, // 119 'w'
    {0x00,0x00,0xc6,0x6c,0x38,0x6c,0xc6,0x00}, // 120 'x'
    {0x00,0x00,0xc6,0xc6,0x7e,0x06,0x0c,0xf8}, // 121 'y'
    {0x00,0x00,0xfe,0xcc,0x18,0x32,0xfe,0x00}, // 122 'z'
    {0x0e,0x18,0x18,0x70,0x18,0x18,0x0e,0x00}, // 123 '{'
    {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, // 124 '|'
    {0x70,0x18,0x18,0x0e,0x18,0x18,0x70,0x00}, // 125 '}'
    {0x76,0xdc,0x00,0x00,0x00,0x00,0x00,0x00}  // 126 '~'
};

BitmapRenderer::BitmapRenderer(int width, int height)
    : m_width(width), m_height(height), m_pixels(width * height, Color::white()) {}

// Defined below, beside the fill and border code that draws with it. The clip
// asks the same question a background of the same box asks (finding 156).
static float rounded_box_sdf(float px, float py, float x, float y, float w, float h, float r);

void BitmapRenderer::clear(Color color) {
    std::fill(m_pixels.begin(), m_pixels.end(), color);
}

bool BitmapRenderer::clip_coverage(int x, int y, float& coverage) const {
    coverage = 1.0f;
    if (m_clip_stack.empty()) return true;
    const float px = static_cast<float>(x) + 0.5f;
    const float py = static_cast<float>(y) + 0.5f;
    for (const auto& clip : m_clip_stack) {
        const Rect& r = clip.rect;
        if (px < r.x || py < r.y || px >= r.x + r.width || py >= r.y + r.height) {
            return false;
        }
        if (clip.ellipse) {
            // `clip-path: circle()`/`ellipse()` (Phase 1684): the ellipse
            // inscribed in the bounding box. The signed distance is the
            // implicit function's value over its gradient's length, exact
            // for a circle and first-order at the curve for an ellipse,
            // which is all a one-pixel coverage band asks of it. The centre
            // itself has no gradient and is inside by construction.
            const float rx = r.width / 2.0f;
            const float ry = r.height / 2.0f;
            if (rx <= 0.0f || ry <= 0.0f) return false;
            const float dx = px - (r.x + rx);
            const float dy = py - (r.y + ry);
            const float gx = dx / (rx * rx);
            const float gy = dy / (ry * ry);
            const float grad = 2.0f * std::sqrt(gx * gx + gy * gy);
            if (grad > 0.0f) {
                const float dist = (dx * gx + dy * gy - 1.0f) / grad;
                if (dist >= 0.5f) return false;
                coverage *= std::clamp(0.5f - dist, 0.0f, 1.0f);
                if (coverage <= 0.0f) return false;
            }
            continue;
        }
        if (clip.radius > 0.5f) {
            // An `overflow: hidden` box with a `border-radius` clips to the
            // rounded box, not to its bounding rectangle (CSS 2.1 §11.1.1 makes
            // the overflow clip the padding box shaped by the corner curves).
            // The same signed-distance field the background fill uses answers
            // it, so the ink of a child stops exactly where a background of the
            // same box would stop (finding 156) -- including on the curve
            // itself, where the answer is a fraction and not yes or no.
            const float radius = std::min({clip.radius, r.width / 2.0f, r.height / 2.0f});
            const float dist = rounded_box_sdf(px, py, r.x, r.y, r.width, r.height, radius);
            if (dist >= 0.5f) return false;
            coverage *= std::clamp(0.5f - dist, 0.0f, 1.0f);
            if (coverage <= 0.0f) return false;
        }
    }
    return true;
}

static void blend_over(Color& dest, Color color) {
    if (color.a == 0) return;
    if (color.a == 255 || dest.a == 0) {
        dest = color;
    } else if (dest.a == 255) {
        // Source-over on the usual opaque viewport. Integer arithmetic avoids
        // float truncation turning a half-red-on-white pixel into (255,126,126)
        // instead of the browser's (255,127,127).
        const unsigned a = color.a;
        auto over = [a](unsigned src, unsigned dst) -> uint8_t {
            return static_cast<uint8_t>((src * a + dst * (255u - a) + 127u) / 255u);
        };
        dest.r = over(color.r, dest.r);
        dest.g = over(color.g, dest.g);
        dest.b = over(color.b, dest.b);
    } else {
        // Iframe bitmaps and opacity layers start transparent. Preserve straight
        // alpha so they can later composite over the parent buffer rather than
        // being flattened to white. alpha_n is the output alpha with denominator
        // 255*255; each channel has the same divisor.
        const unsigned a = color.a;
        const unsigned remaining = 255u - a;
        const unsigned alpha_n = a * 255u + dest.a * remaining;
        auto over = [a, remaining, alpha_n, &dest](unsigned src, unsigned dst) -> uint8_t {
            const unsigned value = src * a * 255u + dst * dest.a * remaining;
            return static_cast<uint8_t>((value + alpha_n / 2u) / alpha_n);
        };
        dest.r = over(color.r, dest.r);
        dest.g = over(color.g, dest.g);
        dest.b = over(color.b, dest.b);
        dest.a = static_cast<uint8_t>((alpha_n + 127u) / 255u);
    }
}

static Color color_at_stops(const std::vector<GradientStop>& stops, float t);
static Color sample_conic_gradient(const ConicGradient& grad, float px, float py, const Rect& bounds);

static Color sample_linear_gradient(const LinearGradient& grad, float px, float py, const Rect& bounds) {
    if (grad.stops.empty()) return Color::transparent();
    if (grad.stops.size() == 1 || bounds.width <= 0.0f || bounds.height <= 0.0f) {
        return grad.stops.front().color;
    }
    constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
    const double rad = static_cast<double>(grad.angle_deg) * kDegToRad;
    // CSS Images 3 §3.4.1: 0deg points upward (0, -1), 90deg rightward (+1, 0),
    // 180deg downward (0, +1).
    double dx = std::sin(rad);
    double dy = -std::cos(rad);
    // sin(pi), cos(pi/2) and their multiples are not exactly zero in
    // floating point. Leaving those tiny components in the projection makes
    // an axis-aligned gradient's hard-stop sample depend on the other axis:
    // Chromium paints the same row across a vertical ramp. Remove only the
    // round-off at the cardinal directions; genuinely angled ramps keep both
    // components. The projection stays in double precision so a sample that
    // is mathematically on a diagonal hard stop does not fall to its earlier
    // side through intermediate float rounding.
    if (std::abs(dx) < 1.0e-12) dx = 0.0;
    if (std::abs(dy) < 1.0e-12) dy = 0.0;
    const double grad_len = std::abs(static_cast<double>(bounds.width) * dx) +
                            std::abs(static_cast<double>(bounds.height) * dy);
    if (grad_len <= 0.0) return grad.stops.front().color;

    const double cx = static_cast<double>(bounds.x) + static_cast<double>(bounds.width) * 0.5;
    const double cy = static_cast<double>(bounds.y) + static_cast<double>(bounds.height) * 0.5;
    const double proj = (static_cast<double>(px) - cx) * dx +
                        (static_cast<double>(py) - cy) * dy;
    const double t = (proj / grad_len) + 0.5;
    return color_at_stops(grad.stops, static_cast<float>(t));
}

/// The colour a stop list answers at position `t` on its line: clamped to the
/// end stops, interpolated between neighbours, and a same-position pair read
/// as the hard edge the later stop makes — which is what a repeating
/// gradient's tile boundary is.
static Color color_at_stops(const std::vector<GradientStop>& stops, float t) {
    // Strictly before the first stop is its colour; a sample exactly at a
    // shared position falls through to the pair below, where the span is zero
    // and the later stop answers — the hard edge is the later stop's, which
    // is what Chromium 158 paints at the boundary pixel of a 50% hard stop on
    // a wrapped inline box's strip (Phase 1153's return: the boundary sample
    // `x + 0.5` lands exactly on the stop, and the earlier stop's colour
    // there put one red column where the browser paints blue).
    if (t < stops.front().position) return stops.front().color;
    if (t >= stops.back().position) return stops.back().color;

    for (std::size_t i = 0; i + 1 < stops.size(); ++i) {
        const auto& s0 = stops[i];
        const auto& s1 = stops[i + 1];
        if (t <= s1.position) {
            const float span = s1.position - s0.position;
            const float f = (span > 0.0f) ? std::clamp((t - s0.position) / span, 0.0f, 1.0f) : 1.0f;
            auto lerp_ch = [f](uint8_t a, uint8_t b) -> uint8_t {
                return static_cast<uint8_t>(std::clamp(
                    static_cast<int>(std::lround(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * f)),
                    0, 255));
            };
            return Color(lerp_ch(s0.color.r, s1.color.r),
                         lerp_ch(s0.color.g, s1.color.g),
                         lerp_ch(s0.color.b, s1.color.b),
                         lerp_ch(s0.color.a, s1.color.a));
        }
    }
    return stops.back().color;
}

/// A radial-gradient sample (CSS Images 3 §3.5): the point's distance from
/// the centre, normalized onto the ending shape — an ellipse's axes are the
/// spec's radii resolved against the painting box. A degenerate ending shape
/// (a zero radius) is the last stop's colour, as §3.5.4 has it.
static Color sample_radial_gradient(const RadialGradient& grad, float px, float py, const Rect& bounds) {
    if (grad.stops.empty()) return Color::transparent();
    if (grad.stops.size() == 1 || bounds.width <= 0.0f || bounds.height <= 0.0f) {
        return grad.stops.front().color;
    }
    const float cx = bounds.x + (grad.pos_x_percent ? bounds.width * grad.pos_x : grad.pos_x);
    const float cy = bounds.y + (grad.pos_y_percent ? bounds.height * grad.pos_y : grad.pos_y);
    const float left = cx - bounds.x;
    const float right = bounds.x + bounds.width - cx;
    const float top = cy - bounds.y;
    const float bottom = bounds.y + bounds.height - cy;
    float rx = 0.0f;
    float ry = 0.0f;
    switch (grad.size) {
        case RadialSize::Explicit:
            rx = grad.radius_x_percent ? bounds.width * grad.radius_x / 100.0f : grad.radius_x;
            ry = grad.radius_y_percent ? bounds.height * grad.radius_y / 100.0f : grad.radius_y;
            if (grad.shape == RadialShape::Circle) ry = rx;
            break;
        case RadialSize::ClosestSide:
            rx = std::min(left, right);
            ry = std::min(top, bottom);
            if (grad.shape == RadialShape::Circle) rx = ry = std::min({left, right, top, bottom});
            break;
        case RadialSize::FarthestSide:
            rx = std::max(left, right);
            ry = std::max(top, bottom);
            if (grad.shape == RadialShape::Circle) rx = ry = std::max({left, right, top, bottom});
            break;
        case RadialSize::ClosestCorner:
            // CSS Images 3 §3.2.1: the corner keywords give the ellipse the
            // aspect ratio it would have under the corresponding side
            // keyword, sized so that it exactly meets that corner. With
            // r = rx₀/ry₀ the side radii's ratio, an ellipse of that ratio
            // through (px, py) has rx² = px² + py²r² and ry = rx/r. The
            // closest corner's sides are the minima; a circle's radius is
            // the distance to that corner's point.
            rx = std::min(left, right);
            ry = std::min(top, bottom);
            if (grad.shape == RadialShape::Circle) {
                rx = ry = std::sqrt(rx * rx + ry * ry);
            } else if (rx > 0.0f && ry > 0.0f) {
                const float px = std::min(left, right);
                const float py = std::min(top, bottom);
                const float ratio = rx / ry;
                rx = std::sqrt(px * px + py * py * ratio * ratio);
                ry = rx / ratio;
            }
            break;
        case RadialSize::FarthestCorner:
            // As above with the farthest side radii and the farthest
            // corner's sides. The grammar's default is `ellipse
            // farthest-corner`, so this is the ending shape a bare
            // `radial-gradient(red, blue)` gets.
            rx = std::max(left, right);
            ry = std::max(top, bottom);
            if (grad.shape == RadialShape::Circle) {
                rx = ry = std::sqrt(rx * rx + ry * ry);
            } else if (rx > 0.0f && ry > 0.0f) {
                const float px = std::max(left, right);
                const float py = std::max(top, bottom);
                const float ratio = rx / ry;
                rx = std::sqrt(px * px + py * py * ratio * ratio);
                ry = rx / ratio;
            }
            break;
    }
    if (rx <= 0.0f || ry <= 0.0f) return grad.stops.back().color;
    const float qx = (px - cx) / rx;
    const float qy = (py - cy) / ry;
    const float t = std::sqrt(qx * qx + qy * qy);
    return color_at_stops(grad.stops, t);
}

/// A conic-gradient sample (CSS Images 4 §3.6): the point's angle about the
/// centre — atan2 from 12 o'clock, clockwise, which screen coordinates give
/// as atan2 of (dx, -dy) — normalized into [0, 1) of the turn, minus the
/// `from` angle, then the stop list. The centre pixel itself answers the
/// first stop's colour: an angle needs a direction, and there is none.
static Color sample_conic_gradient(const ConicGradient& grad, float px, float py, const Rect& bounds) {
    if (grad.stops.empty()) return Color::transparent();
    if (grad.stops.size() == 1 || bounds.width <= 0.0f || bounds.height <= 0.0f) {
        return grad.stops.front().color;
    }
    const float cx = bounds.x + (grad.pos_x_percent ? bounds.width * grad.pos_x : grad.pos_x);
    const float cy = bounds.y + (grad.pos_y_percent ? bounds.height * grad.pos_y : grad.pos_y);
    const float dx = px - cx;
    const float dy = py - cy;
    if (dx == 0.0f && dy == 0.0f) return grad.stops.front().color;
    constexpr float kTwoPi = 2.0f * 3.14159265358979323846f;
    float a = std::atan2(dx, -dy);
    a -= grad.from_angle_deg * (3.14159265358979323846f / 180.0f);
    a = std::fmod(a, kTwoPi);
    if (a < 0.0f) a += kTwoPi;
    const float t = a / kTwoPi;
    return color_at_stops(grad.stops, t);
}

void BitmapRenderer::set_pixel(int x, int y, Color color) {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) return;
    float coverage = 1.0f;
    if (!clip_coverage(x, y, coverage)) return;
    // A border or outline band on a rounded box keeps its ink between the
    // box's outer curve and the inner one, and a pixel on a curve keeps the
    // part of it that is inside -- the same anti-aliased fraction the
    // background fill of the same box uses (finding 156). Every band painter
    // writes through here, so the shape is applied once instead of once per
    // `border-style`.
    if (m_ring_mask.active && color.a > 0) {
        const float px = static_cast<float>(x) + 0.5f;
        const float py = static_cast<float>(y) + 0.5f;
        const float outer = rounded_box_sdf(px, py, m_ring_mask.x, m_ring_mask.y,
                                           m_ring_mask.w, m_ring_mask.h, m_ring_mask.r_out);
        if (outer >= 0.5f) return;
        coverage = std::min(coverage, std::clamp(0.5f - outer, 0.0f, 1.0f));
        if (m_ring_mask.r_in > 0.5f && m_ring_mask.iw > 0.0f && m_ring_mask.ih > 0.0f) {
            const float inner = rounded_box_sdf(px, py, m_ring_mask.ix, m_ring_mask.iy,
                                               m_ring_mask.iw, m_ring_mask.ih, m_ring_mask.r_in);
            if (inner <= -0.5f) return;
            coverage = std::min(coverage, std::clamp(inner + 0.5f, 0.0f, 1.0f));
        }
        if (coverage <= 0.0f) return;
    }
    // A pixel on the curve of a rounded clip is clipped by the *part of it*
    // that is inside, so the ink keeps that fraction of its alpha rather than
    // all of it or none. This is what makes the child's edge land on the same
    // anti-aliased curve a background of the same box paints (finding 156).
    if (coverage < 1.0f && color.a > 0) {
        color.a = static_cast<uint8_t>(color.a * coverage);
    }
    if (color.a == 0) return;

    blend_over(m_pixels[y * m_width + x], color);
}

void BitmapRenderer::fill_rect(int rx, int ry, int rw, int rh, Color color) {
    int x0 = std::clamp(rx, 0, m_width);
    int y0 = std::clamp(ry, 0, m_height);
    int x1 = std::clamp(rx + rw, 0, m_width);
    int y1 = std::clamp(ry + rh, 0, m_height);

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            set_pixel(x, y, color);
        }
    }
}

// The device pixels a mapped rectangle covers: each edge is rounded on its
// own, and the size is the distance between the two rounded edges. Two
// rectangles that share an edge in layout then share it on the bitmap, and
// one that spans them covers exactly what they cover. Turning `x` and
// `width` into pixels one by one does neither: a cell at x=60.8 of 52.8
// ended at 112, where the cell that spans both columns (x=8 of 105.6) ended
// at 113 (Phase 736).
struct SnappedEdges {
    int x0, y0, x1, y1;
};

static SnappedEdges snap_edges(const Rect& r) {
    return {static_cast<int>(std::lround(r.x)),
            static_cast<int>(std::lround(r.y)),
            static_cast<int>(std::lround(r.x + r.width)),
            static_cast<int>(std::lround(r.y + r.height))};
}

/// Distance from a point to the centre line of a sine wave of amplitude
/// `amplitude` and period `period`, centred on `y` with a crest at `x`.
///
/// The point is taken in the wave's own terms -- `v` is how far it lies from
/// the centre line, counted in amplitudes -- and the nearest crest is where
/// `sin(k*du)` reaches 1. Three crests are tried, the one nearest the point
/// and its neighbours, since a point between two crests is nearest to one of
/// those and a crest outside that window is farther than one inside it. Each
/// crest is refined by sampling either side of it: a wave's amplitude is at
/// most half a stroke, so the curve never turns sharply, and a fiftieth of a
/// pixel is finer than the ink can resolve.
///
/// The sampling has to be per-crest. An earlier version fixed the crest from
/// the point's own column and sampled only around that one, which is right
/// only where the point is nearly under the crest and wrong by a whole
/// amplitude at the trough -- the line came out flat (Phase 748).
static float wave_centerline_distance(float px, float py, float x, float y, float amplitude,
                                      float period) {
    if (!(period > 0.0f) || !(amplitude > 0.0f)) return std::abs(py - y);
    constexpr float two_pi = 6.2831853f;
    constexpr float quarter_pi = 1.5707963f;
    const float k = two_pi / period;
    const float u = px - x;
    const float v = (py - y) / amplitude;
    const float nearest_crest = (k * u - quarter_pi) / two_pi;
    float best = 1e30f;
    for (int i = -1; i <= 1; ++i) {
        const float u0 = (quarter_pi + two_pi * (nearest_crest + static_cast<float>(i))) / k;
        for (int j = -20; j <= 20; ++j) {
            const float du = u0 + static_cast<float>(j) * 0.02f;
            const float dy = amplitude * (std::sin(k * du) - v);
            best = std::min(best, (du - u) * (du - u) + dy * dy);
        }
    }
    return std::sqrt(best);
}

static float rounded_box_sdf(float px, float py, float x, float y, float w, float h, float r) {
    float cx = x + w / 2.0f;
    float cy = y + h / 2.0f;
    float bx = w / 2.0f - r;
    float by = h / 2.0f - r;

    float dx = std::abs(px - cx) - bx;
    float dy = std::abs(py - cy) - by;

    float ox = std::max(dx, 0.0f);
    float oy = std::max(dy, 0.0f);
    float outside_dist = std::sqrt(ox * ox + oy * oy);
    float inside_dist = std::min(std::max(dx, dy), 0.0f);

    return outside_dist + inside_dist - r;
}

static Color sample_image_bilinear(const ImageData& img, float x, float y) {
    const int w = img.width;
    const int h = img.height;
    auto at = [&img, w, h](int px, int py) {
        return img.get_pixel_color(std::clamp(px, 0, w - 1), std::clamp(py, 0, h - 1));
    };
    const float u = x - 0.5f;
    const float v = y - 0.5f;
    const float fu = std::floor(u);
    const float fv = std::floor(v);
    const float tx = u - fu;
    const float ty = v - fv;
    const int ix = static_cast<int>(fu);
    const int iy = static_cast<int>(fv);
    const Color c00 = at(ix, iy);
    const Color c10 = at(ix + 1, iy);
    const Color c01 = at(ix, iy + 1);
    const Color c11 = at(ix + 1, iy + 1);
    auto mix = [&](uint8_t a, uint8_t b, uint8_t c, uint8_t d) -> uint8_t {
        const float top = static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * tx;
        const float bottom = static_cast<float>(c) + (static_cast<float>(d) - static_cast<float>(c)) * tx;
        const float value = top + (bottom - top) * ty;
        return static_cast<uint8_t>(std::clamp(std::lround(value), 0l, 255l));
    };
    return Color(mix(c00.r, c10.r, c01.r, c11.r), mix(c00.g, c10.g, c01.g, c11.g),
                 mix(c00.b, c10.b, c01.b, c11.b), mix(c00.a, c10.a, c01.a, c11.a));
}

void BitmapRenderer::draw_char(int x, int y, char c, Color color, int scale) {
    if (c < 32 || c > 126) c = '?';
    int glyph_idx = c - 32;

    for (int row = 0; row < 8; ++row) {
        uint8_t line = FONT_8X8[glyph_idx][row];
        for (int col = 0; col < 8; ++col) {
            if ((line >> (7 - col)) & 1) {
                fill_rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

void BitmapRenderer::execute_command(const PaintCommand& cmd) {
    std::visit([this](auto&& arg) {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, PushOpacityCommand>) {
            OpacityLayer layer;
            layer.opacity = std::clamp(arg.opacity, 0.0f, 1.0f);
            if (m_skip_depth > 0 || layer.opacity <= 0.0f) {
                layer.skipped = true;
                ++m_skip_depth;
            } else if (layer.opacity < 1.0f) {
                layer.saved_pixels = std::move(m_pixels);
                m_pixels.assign(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height),
                                Color::transparent());
            }
            m_opacity_stack.push_back(std::move(layer));
            return;
        } else if constexpr (std::is_same_v<T, PopOpacityCommand>) {
            if (m_opacity_stack.empty()) return;
            OpacityLayer layer = std::move(m_opacity_stack.back());
            m_opacity_stack.pop_back();
            if (layer.skipped) {
                if (m_skip_depth > 0) --m_skip_depth;
            } else if (!layer.saved_pixels.empty()) {
                std::vector<Color> group = std::move(m_pixels);
                m_pixels = std::move(layer.saved_pixels);
                const std::size_t count = std::min(group.size(), m_pixels.size());
                for (std::size_t i = 0; i < count; ++i) {
                    Color c = group[i];
                    if (c.a == 0) continue;
                    c.a = static_cast<uint8_t>(std::clamp(
                        static_cast<int>(std::lround(static_cast<float>(c.a) * layer.opacity)),
                        0, 255));
                    blend_over(m_pixels[i], c);
                }
            }
            return;
        } else if constexpr (std::is_same_v<T, PushTextClipCommand>) {
            TextClipLayer layer;
            layer.runs = arg.runs;
            if (m_skip_depth > 0 || layer.runs.empty()) {
                // An empty run list masks everything away: skip the group the
                // way an opacity of zero is skipped.
                layer.skipped = true;
                ++m_skip_depth;
            } else {
                layer.saved_pixels = std::move(m_pixels);
                m_pixels.assign(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height),
                                Color::transparent());
            }
            m_textclip_stack.push_back(std::move(layer));
            return;
        } else if constexpr (std::is_same_v<T, PopTextClipCommand>) {
            if (!m_textclip_stack.empty()) {
                TextClipLayer layer = std::move(m_textclip_stack.back());
                m_textclip_stack.pop_back();
                if (layer.skipped) {
                    if (m_skip_depth > 0) --m_skip_depth;
                } else {
                    // The mask: the runs' glyph coverage, max-merged, in device
                    // space — the same rasterization DrawTextCommand uses, so a
                    // glyph the text later paints is exactly a glyph the
                    // background shows through.
                    std::vector<uint8_t> mask(static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height), 0);
                    for (const DrawTextCommand& run : layer.runs) {
                        Point tp = current_transform().map_point(run.position);
                        FontRenderer::instance().draw_text(
                            tp.x,
                            tp.y,
                            run.text,
                            run.font_size,
                            run.font_weight,
                            [this, &mask](int px, int py, uint8_t coverage) {
                                if (px < 0 || py < 0 || px >= m_width || py >= m_height) return;
                                uint8_t& m = mask[static_cast<std::size_t>(py) * static_cast<std::size_t>(m_width) +
                                                  static_cast<std::size_t>(px)];
                                if (coverage > m) m = coverage;
                            },
                            run.font_family,
                            run.font_italic,
                            run.font_kerning,
                            /*visual_rtl=*/true,
                            /*pre_reversed=*/run.is_rtl_visual,
                            run.font_width_class,
                            run.font_ligatures,
                            run.baseline_offset,
                            run.script_context,
                            run.script_context_danda,
                            // The mask is the same line the fill paints, so it
                            // takes the same slant, the same separations, the
                            // same caps and the same language.
                            run.font_oblique_skew,
                            run.letter_spacing,
                            run.word_spacing,
                            run.font_caps,
                            run.language,
                            // The mask is the same run the fill paints, so it
                            // takes the same turn down the page.
                            run.runs_down
                        );
                    }
                    std::vector<Color> group = std::move(m_pixels);
                    m_pixels = std::move(layer.saved_pixels);
                    const std::size_t count = std::min(group.size(), m_pixels.size());
                    for (std::size_t i = 0; i < count; ++i) {
                        Color c = group[i];
                        if (c.a == 0) continue;
                        const uint8_t m = mask[i];
                        if (m == 0) continue;
                        c.a = static_cast<uint8_t>(std::clamp(
                            static_cast<int>(std::lround(static_cast<float>(c.a) * static_cast<float>(m) / 255.0f)),
                            0, 255));
                        blend_over(m_pixels[i], c);
                    }
                }
            }
            return;
        } else if (m_skip_depth > 0) {
            return;
        } else if constexpr (std::is_same_v<T, DrawCanvasCommand>) {
            // The canvas is in viewport/device space, not in the scroll or
            // element transform currently on the command stack. Clipping is
            // still applied by set_pixel, allowing an enclosing target clip.
            if (!arg.color.is_transparent()) fill_rect(0, 0, m_width, m_height, arg.color);
            if (arg.gradient && !arg.gradient->stops.empty()) {
                const Rect bounds(0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height));
                for (int y = 0; y < m_height; ++y) {
                    for (int x = 0; x < m_width; ++x) {
                        Color c = sample_linear_gradient(*arg.gradient, static_cast<float>(x) + 0.5f,
                                                         static_cast<float>(y) + 0.5f, bounds);
                        if (!c.is_transparent()) set_pixel(x, y, c);
                    }
                }
            }
            if (arg.radial_gradient && !arg.radial_gradient->stops.empty()) {
                const Rect bounds(0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height));
                for (int y = 0; y < m_height; ++y) {
                    for (int x = 0; x < m_width; ++x) {
                        Color c = sample_radial_gradient(*arg.radial_gradient, static_cast<float>(x) + 0.5f,
                                                         static_cast<float>(y) + 0.5f, bounds);
                        if (!c.is_transparent()) set_pixel(x, y, c);
                    }
                }
            }
            if (arg.conic_gradient && !arg.conic_gradient->stops.empty()) {
                const Rect bounds(0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height));
                for (int y = 0; y < m_height; ++y) {
                    for (int x = 0; x < m_width; ++x) {
                        Color c = sample_conic_gradient(*arg.conic_gradient, static_cast<float>(x) + 0.5f,
                                                        static_cast<float>(y) + 0.5f, bounds);
                        if (!c.is_transparent()) set_pixel(x, y, c);
                    }
                }
            }
        } else if constexpr (std::is_same_v<T, DrawBackdropCommand>) {
            // The UA `::backdrop`: a colour over the whole viewport, on top of
            // everything the document has drawn so far. Not clipped by an
            // enclosing target clip, for the same reason the canvas is not.
            fill_rect(0, 0, m_width, m_height, arg.color);
        } else if constexpr (std::is_same_v<T, PushTransformCommand>) {
            auto curr = current_transform();
            m_transform_stack.push_back(curr.multiply(arg.matrix));
        } else if constexpr (std::is_same_v<T, PopTransformCommand>) {
            if (!m_transform_stack.empty()) m_transform_stack.pop_back();
        } else if constexpr (std::is_same_v<T, PushClipCommand>) {
            ClipRegion region;
            region.rect = current_transform().map_rect(arg.rect);
            // An elliptical clip survives a translate, a scale and a flip,
            // which map its bounding box to the ellipse's bounding box. A
            // rotated or skewed ellipse is not axis-aligned and no
            // ClipRegion here can say it, so it falls back to the mapped
            // rectangle: the box keeps the clip's extent, not its curve.
            region.ellipse = arg.ellipse && current_transform().b == 0.0f &&
                             current_transform().c == 0.0f;
            // The clip is pushed in device space with the rest of the geometry,
            // so the radius has to be mapped too: a scale of 2 makes a 16px
            // corner a 32px one on the bitmap it actually clips.
            const Rect& tr = region.rect;
            const Rect& src = arg.rect;
            const float sx = src.width > 0.0f ? tr.width / src.width : 1.0f;
            const float sy = src.height > 0.0f ? tr.height / src.height : 1.0f;
            region.radius = arg.border_radius * std::min(sx, sy);
            m_clip_stack.push_back(region);
        } else if constexpr (std::is_same_v<T, PopClipCommand>) {
            if (!m_clip_stack.empty()) m_clip_stack.pop_back();
        } else if constexpr (std::is_same_v<T, DrawShadowCommand>) {
            Rect tr = current_transform().map_rect(arg.rect);
            float sx = tr.x + arg.x_offset;
            float sy = tr.y + arg.y_offset;
            float sw = tr.width;
            float sh = tr.height;
            float blur = std::max(1.0f, arg.blur);
            float r = arg.border_radius;

            int x0 = std::clamp(static_cast<int>(sx - blur), 0, m_width);
            int y0 = std::clamp(static_cast<int>(sy - blur), 0, m_height);
            int x1 = std::clamp(static_cast<int>(sx + sw + blur), 0, m_width);
            int y1 = std::clamp(static_cast<int>(sy + sh + blur), 0, m_height);

            for (int y = y0; y < y1; ++y) {
                for (int x = x0; x < x1; ++x) {
                    float dist = rounded_box_sdf(x + 0.5f, y + 0.5f, sx, sy, sw, sh, r);
                    if (dist < blur) {
                        float shadow_alpha = (dist <= 0.0f) ? 1.0f : (1.0f - dist / blur);
                        shadow_alpha = std::clamp(shadow_alpha, 0.0f, 1.0f);
                        Color c = arg.color;
                        c.a = static_cast<uint8_t>(c.a * shadow_alpha * 0.6f);
                        set_pixel(x, y, c);
                    }
                }
            }
        } else if constexpr (std::is_same_v<T, DrawWaveCommand>) {
            // The wave is geometry, not a list of rectangles: coverage from the
            // distance to the stroked sine, one pixel at a time, as the shadow
            // above does with a rounded box.
            const auto m = current_transform();
            const auto top_left = m.map_point(arg.x, arg.y);
            const auto bottom_right = m.map_point(arg.x + arg.width, arg.y);
            const float scale =
                arg.width > 0.0f ? std::fabs(bottom_right.x - top_left.x) / arg.width : 1.0f;
            const float half = 0.5f * arg.thickness * std::max(scale, 0.01f);
            const float amplitude = arg.amplitude * std::max(scale, 0.01f);
            const float period = arg.period * std::max(scale, 0.01f);
            const float x0f = std::min(top_left.x, bottom_right.x);
            const float x1f = std::max(top_left.x, bottom_right.x);
            const int y_lo = std::clamp(
                static_cast<int>(std::floor(top_left.y - amplitude - half)), 0, m_height);
            const int y_hi = std::clamp(
                static_cast<int>(std::ceil(top_left.y + amplitude + half)), 0, m_height);
            const int x_lo = std::clamp(static_cast<int>(std::floor(x0f - half)), 0, m_width);
            const int x_hi = std::clamp(static_cast<int>(std::ceil(x1f + half)), 0, m_width);
            for (int y = y_lo; y < y_hi; ++y) {
                for (int x = x_lo; x < x_hi; ++x) {
                    const float px = static_cast<float>(x) + 0.5f;
                    const float py = static_cast<float>(y) + 0.5f;
                    if (px < x0f - half || px > x1f + half) continue;
                    const float dist =
                        wave_centerline_distance(px, py, top_left.x, top_left.y, amplitude, period);
                    // Soft edge one pixel wide, as the rounded box has.
                    const float cov = std::clamp(half + 0.5f - dist, 0.0f, 1.0f);
                    if (cov <= 0.0f) continue;
                    Color c = arg.color;
                    c.a = static_cast<uint8_t>(static_cast<float>(c.a) * cov);
                    set_pixel(x, y, c);
                }
            }
        } else if constexpr (std::is_same_v<T, DrawRectCommand>) {
            Rect tr = current_transform().map_rect(arg.rect);
            const bool has_grad = arg.gradient && !arg.gradient->stops.empty();
            const bool has_radial = arg.radial_gradient && !arg.radial_gradient->stops.empty();
            const bool has_conic = arg.conic_gradient && !arg.conic_gradient->stops.empty();
            if (arg.border_radius <= 0.5f) {
                // The solid colour and the gradient of one rectangle cover the
                // same pixels, which are the rectangle's snapped edges.
                const SnappedEdges e = snap_edges(tr);
                if (!arg.color.is_transparent()) {
                    fill_rect(e.x0, e.y0, e.x1 - e.x0, e.y1 - e.y0, arg.color);
                }
                if (has_grad || has_radial || has_conic) {
                    const int gx0 = std::clamp(e.x0, 0, m_width);
                    const int gy0 = std::clamp(e.y0, 0, m_height);
                    const int gx1 = std::clamp(e.x1, 0, m_width);
                    const int gy1 = std::clamp(e.y1, 0, m_height);
                    for (int y = gy0; y < gy1; ++y) {
                        for (int x = gx0; x < gx1; ++x) {
                            const float sx = static_cast<float>(x) + 0.5f;
                            const float sy = static_cast<float>(y) + 0.5f;
                            Color c = has_radial
                                ? sample_radial_gradient(*arg.radial_gradient, sx, sy, tr)
                                : has_conic
                                    ? sample_conic_gradient(*arg.conic_gradient, sx, sy, tr)
                                    : sample_linear_gradient(*arg.gradient, sx, sy, tr);
                            if (!c.is_transparent()) set_pixel(x, y, c);
                        }
                    }
                }
            } else {
                float rx = tr.x;
                float ry = tr.y;
                float rw = tr.width;
                float rh = tr.height;
                float r = std::min({arg.border_radius, rw / 2.0f, rh / 2.0f});

                int x0 = std::clamp(static_cast<int>(rx), 0, m_width);
                int y0 = std::clamp(static_cast<int>(ry), 0, m_height);
                int x1 = std::clamp(static_cast<int>(rx + rw + 1.0f), 0, m_width);
                int y1 = std::clamp(static_cast<int>(ry + rh + 1.0f), 0, m_height);

                for (int y = y0; y < y1; ++y) {
                    for (int x = x0; x < x1; ++x) {
                        float dist = rounded_box_sdf(x + 0.5f, y + 0.5f, rx, ry, rw, rh, r);
                        if (dist <= 0.5f) {
                            float cov = std::clamp(0.5f - dist, 0.0f, 1.0f);
                            if (!arg.color.is_transparent()) {
                                Color c = arg.color;
                                c.a = static_cast<uint8_t>(c.a * cov);
                                set_pixel(x, y, c);
                            }
                            if (has_grad || has_radial || has_conic) {
                                Color c = has_radial
                                    ? sample_radial_gradient(*arg.radial_gradient,
                                                             static_cast<float>(x) + 0.5f,
                                                             static_cast<float>(y) + 0.5f, tr)
                                    : has_conic
                                        ? sample_conic_gradient(*arg.conic_gradient,
                                                                static_cast<float>(x) + 0.5f,
                                                                static_cast<float>(y) + 0.5f, tr)
                                        : sample_linear_gradient(*arg.gradient,
                                                                 static_cast<float>(x) + 0.5f,
                                                                 static_cast<float>(y) + 0.5f, tr);
                                c.a = static_cast<uint8_t>(c.a * cov);
                                set_pixel(x, y, c);
                            }
                        }
                    }
                }
            }
        } else if constexpr (std::is_same_v<T, DrawBorderCommand>) {
            Rect tr = current_transform().map_rect(arg.rect);
            // CSS box edges can land between device pixels after centered
            // layout. The border box is the same box the background is
            // painted in, so it takes the same snapped edges (Phase 736; until
            // then the origin and the extent were rounded apart, and the far
            // edge could land a pixel outside the background's).
            const SnappedEdges e = snap_edges(tr);
            const int x = e.x0;
            const int y = e.y0;
            const int w = e.x1 - e.x0;
            const int h = e.y1 - e.y0;

            // Border/outline styles (phase 512). The band of one edge is
            // painted in its own colour, and the styles that shade one edge
            // differently from another (`inset`/`outset`) or split a band in
            // two (`groove`/`ridge`) derive their tones from that same colour:
            // halfway towards black for the dark side, halfway towards white
            // for the light one. Corners overlap (the horizontal edges own
            // them, being painted first), which is the same compromise the
            // solid painter always made with overlapping opaque bands.
            const auto darken = [](Color c) {
                return Color{static_cast<uint8_t>(c.r * 0.5f), static_cast<uint8_t>(c.g * 0.5f),
                            static_cast<uint8_t>(c.b * 0.5f), c.a};
            };
            const auto lighten = [](Color c) {
                return Color{static_cast<uint8_t>(c.r + (255 - c.r) * 0.5f), static_cast<uint8_t>(c.g + (255 - c.g) * 0.5f),
                            static_cast<uint8_t>(c.b + (255 - c.b) * 0.5f), c.a};
            };
            // The full-band tone for `inset`/`outset` and the band pair for
            // `groove`/`ridge`. `outer`/`inner` are only read by the two-tone
            // styles. `dark_side` is true for the top and left edges, the
            // sides `inset` makes dark.
            struct EdgePaint {
                Color full;
                Color outer;
                Color inner;
            };
            const auto edge_paint = [&](bool dark_side, BorderStyle style, Color base) {
                EdgePaint p{base, base, base};
                switch (style) {
                    case BorderStyle::Inset:
                        p.full = dark_side ? darken(base) : lighten(base);
                        break;
                    case BorderStyle::Outset:
                        p.full = dark_side ? lighten(base) : darken(base);
                        break;
                    case BorderStyle::Groove:
                        // Carved in: the outer half of each top/left edge is
                        // dark and its inner half light; bottom/right reverse.
                        if (dark_side) { p.outer = darken(base); p.inner = lighten(base); }
                        else { p.outer = lighten(base); p.inner = darken(base); }
                        break;
                    case BorderStyle::Ridge:
                        // The exact inverse of `groove`.
                        if (dark_side) { p.outer = lighten(base); p.inner = darken(base); }
                        else { p.outer = darken(base); p.inner = lighten(base); }
                        break;
                    default:
                        break;
                }
                return p;
            };
            // A horizontal band (top/bottom edges). `outer_at_top` is true for
            // the top edge, where "outside" is the smaller y.
            const auto paint_h = [&](int bx, int by, int length, int t, Color base, BorderStyle style,
                                     bool outer_at_top, bool dark_side) {
                if (t <= 0 || length <= 0 || !border_style_draws(style)) return;
                const EdgePaint paint = edge_paint(dark_side, style, base);
                switch (style) {
                    case BorderStyle::Double: {
                        if (t < 3) { fill_rect(bx, by, length, t, paint.full); break; }
                        const int band = t / 3;
                        fill_rect(bx, by, length, band, paint.full);
                        fill_rect(bx, by + t - band, length, band, paint.full);
                        break;
                    }
                    case BorderStyle::Dashed: {
                        const float dash = std::max(2.0f, static_cast<float>(t) * 3.0f);
                        const float gap = std::max(2.0f, static_cast<float>(t) * 2.0f);
                        for (float at = 0.0f; at < static_cast<float>(length); at += dash + gap) {
                            const int seg = std::min(static_cast<int>(dash), length - static_cast<int>(at));
                            if (seg > 0) fill_rect(bx + static_cast<int>(at), by, seg, t, paint.full);
                        }
                        break;
                    }
                    case BorderStyle::Dotted: {
                        const float spacing = std::max(2.0f, static_cast<float>(t) * 2.0f);
                        const float r = static_cast<float>(t) * 0.5f;
                        const float cy = static_cast<float>(by) + r;
                        for (float cx = static_cast<float>(bx) + r; cx < static_cast<float>(bx + length);
                             cx += spacing) {
                            const int iy0 = static_cast<int>(std::floor(cy - r));
                            const int iy1 = static_cast<int>(std::ceil(cy + r));
                            for (int py = iy0; py < iy1; ++py) {
                                const float dy = static_cast<float>(py) + 0.5f - cy;
                                const float dy2 = dy * dy;
                                const int ix0 = static_cast<int>(std::floor(cx - r));
                                const int ix1 = static_cast<int>(std::ceil(cx + r));
                                for (int px = ix0; px < ix1; ++px) {
                                    const float dx = static_cast<float>(px) + 0.5f - cx;
                                    if (dx * dx + dy2 <= r * r) set_pixel(px, py, paint.full);
                                }
                            }
                        }
                        break;
                    }
                    case BorderStyle::Groove:
                    case BorderStyle::Ridge: {
                        const int outer_t = std::max(1, t / 2);
                        if (outer_at_top) {
                            fill_rect(bx, by, length, outer_t, paint.outer);
                            fill_rect(bx, by + outer_t, length, t - outer_t, paint.inner);
                        } else {
                            fill_rect(bx, by, length, t - outer_t, paint.inner);
                            fill_rect(bx, by + t - outer_t, length, outer_t, paint.outer);
                        }
                        break;
                    }
                    default:
                        fill_rect(bx, by, length, t, paint.full);
                        break;
                }
            };
            // A vertical band (left/right edges). `outer_at_left` is true for
            // the left edge, where "outside" is the smaller x.
            const auto paint_v = [&](int bx, int by, int length, int t, Color base, BorderStyle style,
                                     bool outer_at_left, bool dark_side) {
                if (t <= 0 || length <= 0 || !border_style_draws(style)) return;
                const EdgePaint paint = edge_paint(dark_side, style, base);
                switch (style) {
                    case BorderStyle::Double: {
                        if (t < 3) { fill_rect(bx, by, t, length, paint.full); break; }
                        const int band = t / 3;
                        fill_rect(bx, by, band, length, paint.full);
                        fill_rect(bx + t - band, by, band, length, paint.full);
                        break;
                    }
                    case BorderStyle::Dashed: {
                        const float dash = std::max(2.0f, static_cast<float>(t) * 3.0f);
                        const float gap = std::max(2.0f, static_cast<float>(t) * 2.0f);
                        for (float at = 0.0f; at < static_cast<float>(length); at += dash + gap) {
                            const int seg = std::min(static_cast<int>(dash), length - static_cast<int>(at));
                            if (seg > 0) fill_rect(bx, by + static_cast<int>(at), t, seg, paint.full);
                        }
                        break;
                    }
                    case BorderStyle::Dotted: {
                        const float spacing = std::max(2.0f, static_cast<float>(t) * 2.0f);
                        const float r = static_cast<float>(t) * 0.5f;
                        const float cx = static_cast<float>(bx) + r;
                        for (float cy = static_cast<float>(by) + r; cy < static_cast<float>(by + length);
                             cy += spacing) {
                            const int ix0 = static_cast<int>(std::floor(cx - r));
                            const int ix1 = static_cast<int>(std::ceil(cx + r));
                            for (int px = ix0; px < ix1; ++px) {
                                const float dx = static_cast<float>(px) + 0.5f - cx;
                                const float dx2 = dx * dx;
                                const int iy0 = static_cast<int>(std::floor(cy - r));
                                const int iy1 = static_cast<int>(std::ceil(cy + r));
                                for (int py = iy0; py < iy1; ++py) {
                                    const float dy = static_cast<float>(py) + 0.5f - cy;
                                    if (dx2 + dy * dy <= r * r) set_pixel(px, py, paint.full);
                                }
                            }
                        }
                        break;
                    }
                    case BorderStyle::Groove:
                    case BorderStyle::Ridge: {
                        const int outer_t = std::max(1, t / 2);
                        if (outer_at_left) {
                            fill_rect(bx, by, outer_t, length, paint.outer);
                            fill_rect(bx + outer_t, by, t - outer_t, length, paint.inner);
                        } else {
                            fill_rect(bx, by, t - outer_t, length, paint.inner);
                            fill_rect(bx + t - outer_t, by, outer_t, length, paint.outer);
                        }
                        break;
                    }
                    default:
                        fill_rect(bx, by, t, length, paint.full);
                        break;
                }
            };

            const BorderStyle top_style = arg.styles.top;
            const BorderStyle right_style = arg.styles.right;
            const BorderStyle bottom_style = arg.styles.bottom;
            const BorderStyle left_style = arg.styles.left;
            // A rounded corner is a curve through both the outer edge and the
            // inner one: the band's corners are bounded by the box's curve
            // outside and by the curve `border-radius - border-width` gives the
            // inner box (CSS Backgrounds 3 §5.2), floored at zero where the
            // edges meet. The four straight bands are rectangles, so a mask
            // trims their ends where the curve cuts them, and four corner caps
            // fill the piece of the band the rectangles never reached.
            const RingMask saved_mask = m_ring_mask;
            const Color top_color = arg.edge_colors ? arg.edge_colors->top : arg.color;
            const Color right_color = arg.edge_colors ? arg.edge_colors->right : arg.color;
            const Color bottom_color = arg.edge_colors ? arg.edge_colors->bottom : arg.color;
            const Color left_color = arg.edge_colors ? arg.edge_colors->left : arg.color;
            // Each band's rectangle, exactly as the four painters lay it down
            // (the same integer rectangle they are given below), so the caps
            // can tell what has been painted and leave it alone.
            struct Band {
                int x, y, w, h;
                bool contains(float px, float py) const {
                    return px >= static_cast<float>(x) && py >= static_cast<float>(y) &&
                           px < static_cast<float>(x + w) && py < static_cast<float>(y + h);
                }
            };
            const int top_t = static_cast<int>(arg.width.top);
            const int right_t = static_cast<int>(arg.width.right);
            const int bottom_t = static_cast<int>(arg.width.bottom);
            const int left_t = static_cast<int>(arg.width.left);
            Band bands[4]{
                {x, y, w, top_t},
                {x, y + h - bottom_t, w, bottom_t},
                {x, y, left_t, h},
                {x + w - right_t, y, right_t, h},
            };
            const float r_out = arg.border_radius > 0.5f
                ? std::min({arg.border_radius, tr.width / 2.0f, tr.height / 2.0f})
                : 0.0f;
            if (r_out > 0.5f) {
                RingMask mask;
                mask.active = true;
                mask.x = tr.x;
                mask.y = tr.y;
                mask.w = tr.width;
                mask.h = tr.height;
                mask.r_out = r_out;
                mask.ix = tr.x + arg.width.left;
                mask.iy = tr.y + arg.width.top;
                mask.iw = tr.width - arg.width.left - arg.width.right;
                mask.ih = tr.height - arg.width.top - arg.width.bottom;
                mask.r_in = std::max(0.0f, r_out - std::min(arg.width.left, arg.width.top));
                m_ring_mask = mask;
            }
            // The four corner squares, where a band's rectangle meets an
            // adjacent band's, with the background under them saved before
            // the bands paint: the corner split composites each edge's tone
            // over that background, so a transparent edge shows the page
            // through its half of the diagonal instead of the other edge's
            // paint or a hole punched in the canvas (finding 1326). The
            // squares are clipped to the bitmap, as `fill_rect` clips the
            // bands; the diagonals below are the box's own corners.
            struct CornerSquare {
                int x0{0}, y0{0}, x1{0}, y1{0};
                std::vector<Color> bg;
            };
            CornerSquare corners[4];
            if (r_out <= 0.5f) {
                const int cx[4] = {x, x + w - right_t, x, x + w - right_t};
                const int cy[4] = {y, y, y + h - bottom_t, y + h - bottom_t};
                const int cw[4] = {left_t, right_t, left_t, right_t};
                const int ch[4] = {top_t, top_t, bottom_t, bottom_t};
                for (int i = 0; i < 4; ++i) {
                    CornerSquare& c = corners[i];
                    c.x0 = std::max(cx[i], 0);
                    c.y0 = std::max(cy[i], 0);
                    c.x1 = std::min(cx[i] + cw[i], m_width);
                    c.y1 = std::min(cy[i] + ch[i], m_height);
                    if (c.x1 <= c.x0 || c.y1 <= c.y0) continue;
                    c.bg.reserve(static_cast<size_t>(c.x1 - c.x0) * static_cast<size_t>(c.y1 - c.y0));
                    for (int py = c.y0; py < c.y1; ++py)
                        for (int px = c.x0; px < c.x1; ++px)
                            c.bg.push_back(m_pixels[py * m_width + px]);
                }
            }
            // Top
            paint_h(x, y, w, top_t, top_color, top_style, /*outer_at_top=*/true,
                    /*dark_side=*/true);
            // Bottom (outside is the larger y, so outer_at_top=false; dark_side=false)
            paint_h(x, y + h - bottom_t, w, bottom_t,
                    bottom_color, bottom_style, /*outer_at_top=*/false,
                    /*dark_side=*/false);
            // Left
            paint_v(x, y, h, left_t, left_color, left_style, /*outer_at_left=*/true,
                    /*dark_side=*/true);
            // Right
            paint_v(x + w - right_t, y, h, right_t,
                    right_color, right_style, /*outer_at_left=*/false,
                    /*dark_side=*/false);
            if (r_out > 0.5f) {
                // One corner cap: the square the curve reaches into, less the
                // part of it the two bands at that corner already painted,
                // trimmed by the mask to the band. Only the residue is left
                // for the cap, so a translucent border is not painted twice.
                //
                // The styles that shade an edge (`inset`/`outset`) or split
                // its band in two (`groove`/`ridge`) split their tones along
                // the arc as well as along the straight runs. The corner is
                // divided by its diagonal between the two edges that meet
                // there -- the miter join, so each half takes the tone of the
                // edge it continues -- and within a half a two-tone band is
                // divided at half its depth, measured from the corner's
                // centre, which is where the straight band divides it too.
                // Other styles keep the horizontal edge's tone over the whole
                // cap, as before.
                const auto splits_tones = [](BorderStyle s) {
                    return s == BorderStyle::Groove || s == BorderStyle::Ridge ||
                           s == BorderStyle::Inset || s == BorderStyle::Outset;
                };
                const auto cap = [&](float cx, float cy, float size, int skip_a, int skip_b,
                                     Color h_base, BorderStyle h_style, bool h_dark,
                                     Color v_base, BorderStyle v_style, bool v_dark,
                                     float ccx, float ccy) {
                    if (size <= 0.0f) return;
                    const EdgePaint h_paint = edge_paint(h_dark, h_style, h_base);
                    const EdgePaint v_paint = edge_paint(v_dark, v_style, v_base);
                    const bool split = splits_tones(h_style) || splits_tones(v_style);
                    if (!split && !border_style_draws(h_style)) return;
                    // The radius at which a two-tone band divides: halfway
                    // between the outer curve and the inner one the mask
                    // bounds the band by.
                    const float split_r = (size + m_ring_mask.r_in) * 0.5f;
                    const int x0 = static_cast<int>(std::floor(cx));
                    const int y0 = static_cast<int>(std::floor(cy));
                    const int x1 = static_cast<int>(std::ceil(cx + size));
                    const int y1 = static_cast<int>(std::ceil(cy + size));
                    for (int py = y0; py < y1; ++py) {
                        for (int px = x0; px < x1; ++px) {
                            const float fx = static_cast<float>(px) + 0.5f;
                            const float fy = static_cast<float>(py) + 0.5f;
                            if (fx < cx || fy < cy || fx > cx + size || fy > cy + size) continue;
                            if (bands[skip_a].contains(fx, fy) || bands[skip_b].contains(fx, fy)) continue;
                            Color c;
                            if (!split) {
                                c = h_paint.full;
                            } else {
                                // Which edge owns this pixel: the nearer of
                                // the two sides of the corner square, the
                                // diagonal between them. The centre says
                                // which side each edge is on.
                                const float dh = (ccy > cy) ? (fy - cy) : ((cy + size) - fy);
                                const float dv = (ccx > cx) ? (fx - cx) : ((cx + size) - fx);
                                const bool horizontal = dh <= dv;
                                const BorderStyle style = horizontal ? h_style : v_style;
                                if (!border_style_draws(style)) continue;
                                const EdgePaint& paint = horizontal ? h_paint : v_paint;
                                if (style == BorderStyle::Groove || style == BorderStyle::Ridge) {
                                    const float dx = fx - ccx;
                                    const float dy = fy - ccy;
                                    c = (dx * dx + dy * dy > split_r * split_r) ? paint.outer
                                                                                   : paint.inner;
                                } else {
                                    c = paint.full;
                                }
                            }
                            set_pixel(px, py, c);
                        }
                    }
                };
                cap(tr.x, tr.y, r_out, 0, 2,
                    top_color, top_style, /*dark_side=*/true,
                    left_color, left_style, /*dark_side=*/true,
                    tr.x + r_out, tr.y + r_out);
                cap(tr.x + tr.width - r_out, tr.y, r_out, 0, 3,
                    top_color, top_style, /*dark_side=*/true,
                    right_color, right_style, /*dark_side=*/false,
                    tr.x + tr.width - r_out, tr.y + r_out);
                cap(tr.x, tr.y + tr.height - r_out, r_out, 1, 2,
                    bottom_color, bottom_style, /*dark_side=*/false,
                    left_color, left_style, /*dark_side=*/true,
                    tr.x + r_out, tr.y + tr.height - r_out);
                cap(tr.x + tr.width - r_out, tr.y + tr.height - r_out, r_out, 1, 3,
                    bottom_color, bottom_style, /*dark_side=*/false,
                    right_color, right_style, /*dark_side=*/false,
                    tr.x + tr.width - r_out, tr.y + tr.height - r_out);
            } else {
                // CSS Backgrounds 3 §5.1: where two borders of different colours
                // meet at a corner, the corner square is divided by the diagonal
                // from the inner corner to the outer corner, and each side takes
                // the colour of the edge it continues — anti-aliased along that
                // diagonal (Chromium 158, finding 1326). The bands above have
                // painted each square twice, the vertical one last; this pass
                // repaints it from the two colours alone. Corners whose two
                // edges carry the same `full` colour keep the bands' paint,
                // which already agrees with Chromium there (the `groove`
                // probe), and each edge that does not draw leaves its corner
                // to the other one, as Chromium does.
                auto split_corner = [&](const CornerSquare& c,
                                        float ox, float oy, float ix, float iy,
                                        Color h_full, BorderStyle h_style, float h_t,
                                        bool h_outer_top, bool h_dark, Color v_full,
                                        BorderStyle v_style, float v_t, bool v_outer_left,
                                        bool v_dark) {
                    const int cx0 = c.x0, cy0 = c.y0, cx1 = c.x1, cy1 = c.y1;
                    if (cx1 <= cx0 || cy1 <= cy0 || c.bg.empty()) return;
                    if (!border_style_draws(h_style) || !border_style_draws(v_style)) return;
                    // The tones each band paints: `inset`/`outset` move the
                    // whole band, `groove`/`ridge` split it into outer/inner
                    // halves, the rest use the colour as given.
                    const bool h_two_tone =
                        h_style == BorderStyle::Groove || h_style == BorderStyle::Ridge;
                    const bool v_two_tone =
                        v_style == BorderStyle::Groove || v_style == BorderStyle::Ridge;
                    const Color h_eff = edge_paint(h_dark, h_style, h_full).full;
                    const Color v_eff = edge_paint(v_dark, v_style, v_full).full;
                    // Same flat tone on both edges: the bands' paint already
                    // agrees with Chromium there. `groove`/`ridge` split their
                    // band into halves though, so equal bases still differ
                    // per pixel and the diagonal has to place them.
                    if (h_eff == v_eff && !h_two_tone && !v_two_tone) return;
                    // Which half of the diagonal belongs to the vertical (side)
                    // edge: the one holding its outer edge, tested at that
                    // edge's midpoint — the outer corner's x, halfway along
                    // the diagonal (the square itself may be clipped to the
                    // bitmap, the diagonal is the box's).
                    const float dx = ix - ox, dy = iy - oy;
                    const float side_mid = dx * ((oy + iy) * 0.5f - oy);
                    const float side_sign = side_mid >= 0.0f ? 1.0f : -1.0f;
                    Color h_outer = h_eff, h_inner = h_eff;
                    if (h_two_tone) {
                        const auto p = edge_paint(h_dark, h_style, h_full);
                        h_outer = p.outer;
                        h_inner = p.inner;
                    }
                    Color v_outer = v_eff, v_inner = v_eff;
                    if (v_two_tone) {
                        const auto p = edge_paint(v_dark, v_style, v_full);
                        v_outer = p.outer;
                        v_inner = p.inner;
                    }
                    const float h_outer_px = std::max(1.0f, h_t / 2.0f);
                    const float v_outer_px = std::max(1.0f, v_t / 2.0f);
                    for (int py = cy0; py < cy1; ++py) {
                        for (int px = cx0; px < cx1; ++px) {
                            // The pixel square's area on the side edge's half of
                            // the diagonal: clip the square to that half-plane
                            // (Sutherland-Hodgman) and take the shoelace area.
                            const float qx[4] = {float(px), float(px) + 1.0f,
                                                 float(px) + 1.0f, float(px)};
                            const float qy[4] = {float(py), float(py),
                                                 float(py) + 1.0f, float(py) + 1.0f};
                            float sx[8], sy[8];
                            int n = 0;
                            for (int i = 0; i < 4; ++i) {
                                const int j = (i + 1) & 3;
                                const float si = side_sign * (dx * (qy[i] - oy) - dy * (qx[i] - ox));
                                const float sj = side_sign * (dx * (qy[j] - oy) - dy * (qx[j] - ox));
                                if (si >= 0.0f) {
                                    sx[n] = qx[i];
                                    sy[n] = qy[i];
                                    ++n;
                                }
                                if ((si >= 0.0f) != (sj >= 0.0f)) {
                                    const float t = si / (si - sj);
                                    sx[n] = qx[i] + t * (qx[j] - qx[i]);
                                    sy[n] = qy[i] + t * (qy[j] - qy[i]);
                                    ++n;
                                }
                            }
                            float area = 0.0f;
                            for (int i = 0; i < n; ++i) {
                                const int j = (i + 1) % n;
                                area += sx[i] * sy[j] - sx[j] * sy[i];
                            }
                            const float a = std::clamp(std::fabs(area) * 0.5f, 0.0f, 1.0f);
                            Color h = h_eff;
                            if (h_two_tone) {
                                const float d = h_outer_top ? (py + 0.5f - cy0)
                                                            : (cy1 - (py + 0.5f));
                                h = d <= h_outer_px ? h_outer : h_inner;
                            }
                            Color v = v_eff;
                            if (v_two_tone) {
                                const float d = v_outer_left ? (px + 0.5f - cx0)
                                                             : (cx1 - (px + 0.5f));
                                v = d <= v_outer_px ? v_outer : v_inner;
                            }
                            // Each edge's tone composited over the background
                            // saved before the bands painted — a transparent
                            // edge shows the page through its own half of the
                            // diagonal — and the two blended by the diagonal's
                            // coverage. The bands' paint under the pixel is
                            // replaced, not kept: the other band had painted
                            // over it, and Chromium composites each edge onto
                            // the background, not onto the other edge.
                            const Color base = c.bg[(py - cy0) * (cx1 - cx0) + (px - cx0)];
                            auto over = [](Color src, Color dst) {
                                if (src.a == 255) return src;
                                if (src.a == 0) return dst;
                                const float s = src.a / 255.0f;
                                const float i = 1.0f - s;
                                const auto mix = [&](uint8_t sv, uint8_t dv) {
                                    return static_cast<uint8_t>(std::lround(s * sv + i * dv));
                                };
                                return Color(mix(src.r, dst.r), mix(src.g, dst.g),
                                            mix(src.b, dst.b),
                                            static_cast<uint8_t>(
                                                std::lround(255.0f * (s + i * (dst.a / 255.0f)))));
                            };
                            const Color hc = over(h, base);
                            const Color vc = over(v, base);
                            const float i = 1.0f - a;
                            const auto mix = [&](uint8_t sv, uint8_t hv) {
                                return static_cast<uint8_t>(std::lround(a * sv + i * hv));
                            };
                            m_pixels[py * m_width + px] =
                                Color(mix(vc.r, hc.r), mix(vc.g, hc.g), mix(vc.b, hc.b),
                                     mix(vc.a, hc.a));
                        }
                    }
                };
                // The four corner squares, from the box's outer corner to
                // the inner corner where the two band widths end.
                split_corner(corners[0],
                             float(x), float(y),
                             float(x + left_t), float(y + top_t),
                             top_color, top_style, float(top_t), /*h_outer_top=*/true,
                             /*h_dark=*/true, left_color, left_style, float(left_t),
                             /*v_outer_left=*/true, /*v_dark=*/true);
                split_corner(corners[1],
                             float(x + w), float(y),
                             float(x + w - right_t), float(y + top_t),
                             top_color, top_style, float(top_t), /*h_outer_top=*/true,
                             /*h_dark=*/true, right_color, right_style, float(right_t),
                             /*v_outer_left=*/false, /*v_dark=*/false);
                split_corner(corners[2],
                             float(x), float(y + h),
                             float(x + left_t), float(y + h - bottom_t),
                             bottom_color, bottom_style, float(bottom_t), /*h_outer_top=*/false,
                             /*h_dark=*/false, left_color, left_style, float(left_t),
                             /*v_outer_left=*/true, /*v_dark=*/true);
                split_corner(corners[3],
                             float(x + w), float(y + h),
                             float(x + w - right_t), float(y + h - bottom_t),
                             bottom_color, bottom_style, float(bottom_t), /*h_outer_top=*/false,
                             /*h_dark=*/false, right_color, right_style, float(right_t),
                             /*v_outer_left=*/false, /*v_dark=*/false);
            }
            m_ring_mask = saved_mask;

        } else if constexpr (std::is_same_v<T, DrawTextCommand>) {
            Point tp = current_transform().map_point(arg.position);
            FontRenderer::instance().draw_text(
                tp.x,
                tp.y,
                arg.text,
                arg.font_size,
                arg.font_weight,
                [this, &arg](int px, int py, uint8_t coverage) {
                    Color c = arg.color;
                    c.a = static_cast<uint8_t>((static_cast<uint32_t>(c.a) * coverage + 127u) / 255u);
                    set_pixel(px, py, c);
                },
                arg.font_family,
                arg.font_italic,
                arg.font_kerning,
                /*visual_rtl=*/true,
                /*pre_reversed=*/arg.is_rtl_visual,
                arg.font_width_class,
                arg.font_ligatures,
                arg.baseline_offset,
                arg.script_context,
                arg.script_context_danda,
                arg.font_oblique_skew,
                arg.letter_spacing,
                arg.word_spacing,
                arg.font_caps,
                arg.language,
                arg.runs_down
            );
        } else if constexpr (std::is_same_v<T, DrawImageCommand>) {
            if (arg.image && arg.image->is_valid()) {
                if (arg.rect.width <= 0.0f || arg.rect.height <= 0.0f) {
                    // nothing to draw
                } else {
                    auto m = current_transform();
                    if (std::abs(m.determinant()) < 1e-6f) {
                        // singular transform: nothing can be mapped
                    } else {
                        auto inv = m.inverse();
                        Rect tr = m.map_rect(arg.rect);
                        const int src_w = arg.image->width;
                        const int src_h = arg.image->height;
                        const float inv_rect_w = arg.rect.width;
                        const float inv_rect_h = arg.rect.height;
                        // Destination bounds: axis-aligned bbox of the mapped rect, so rotation is covered.
                        int x0 = std::clamp(static_cast<int>(std::floor(tr.x)), 0, m_width);
                        int y0 = std::clamp(static_cast<int>(std::floor(tr.y)), 0, m_height);
                        int x1 = std::clamp(static_cast<int>(std::ceil(tr.x + tr.width)), 0, m_width);
                        int y1 = std::clamp(static_cast<int>(std::ceil(tr.y + tr.height)), 0, m_height);
                        if (x0 < x1 && y0 < y1) {
                            float r = 0.0f;
                            float rx = 0.0f, ry = 0.0f, rw = 0.0f, rh = 0.0f;
                            if (arg.border_radius > 0.5f) {
                                // Border radius scales with the transform's uniform scale for the clip test.
                                // For non-uniform or rotated transforms the axis-aligned bbox radius is approximate.
                                const float sx = (arg.rect.width > 0.0f) ? tr.width / arg.rect.width : 1.0f;
                                const float sy = (arg.rect.height > 0.0f) ? tr.height / arg.rect.height : 1.0f;
                                const float scale = std::min(sx, sy);
                                r = std::min({arg.border_radius * scale, tr.width / 2.0f, tr.height / 2.0f});
                                rx = tr.x;
                                ry = tr.y;
                                rw = tr.width;
                                rh = tr.height;
                            }
                            for (int y = y0; y < y1; ++y) {
                                for (int x = x0; x < x1; ++x) {
                                    if (r > 0.5f) {
                                        float dist = rounded_box_sdf(static_cast<float>(x) + 0.5f,
                                                                     static_cast<float>(y) + 0.5f, rx, ry, rw, rh, r);
                                        if (dist > 0.0f) continue;
                                    }
                                    Point p_dev(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
                                    Point p_local = inv.map_point(p_dev);
                                    if (p_local.x < arg.rect.x || p_local.x >= arg.rect.x + arg.rect.width ||
                                        p_local.y < arg.rect.y || p_local.y >= arg.rect.y + arg.rect.height) {
                                        continue;
                                    }
                                    float src_x = (p_local.x - arg.rect.x) / inv_rect_w * static_cast<float>(src_w);
                                    float src_y = (p_local.y - arg.rect.y) / inv_rect_h * static_cast<float>(src_h);
                                    // Clamp sample point to inside the image so edge pixels don't read past; the
                                    // bilinear kernel itself clamps its four texels.
                                    src_x = std::clamp(src_x, 0.0f, static_cast<float>(src_w) - 1e-4f);
                                    src_y = std::clamp(src_y, 0.0f, static_cast<float>(src_h) - 1e-4f);
                                    // For 1:1 draws the half-pixel mapping gives exact pixel centres; for
                                    // scaled draws it gives the bilinear blend of the four neighbours.
                                    Color c = sample_image_bilinear(*arg.image, src_x, src_y);
                                    set_pixel(x, y, c);
                                }
                            }
                        }
                    }
                }
            }
        }
    }, cmd);
}

void BitmapRenderer::render(const DisplayList& display_list) {
    m_opacity_stack.clear();
    m_skip_depth = 0;
    for (const auto& cmd : display_list.commands()) {
        execute_command(cmd);
    }
    while (!m_opacity_stack.empty()) {
        execute_command(PopOpacityCommand{});
    }
}

bool BitmapRenderer::save_bmp(const std::string& filepath) const {
    std::ofstream file(filepath, std::ios::binary);
    if (!file) return false;

    // Row padding to 4 bytes
    int row_stride = (m_width * 3 + 3) & ~3;
    uint32_t image_size = row_stride * m_height;
    uint32_t file_size = 54 + image_size;

    // BMP Header (14 bytes)
    uint8_t file_header[14] = {
        'B', 'M',
        static_cast<uint8_t>(file_size & 0xFF),
        static_cast<uint8_t>((file_size >> 8) & 0xFF),
        static_cast<uint8_t>((file_size >> 16) & 0xFF),
        static_cast<uint8_t>((file_size >> 24) & 0xFF),
        0, 0, 0, 0, // Reserved
        54, 0, 0, 0 // Pixel offset
    };

    // DIB Header (40 bytes - BITMAPINFOHEADER)
    uint8_t info_header[40] = {0};
    info_header[0] = 40; // Header size
    // Width
    info_header[4] = static_cast<uint8_t>(m_width & 0xFF);
    info_header[5] = static_cast<uint8_t>((m_width >> 8) & 0xFF);
    info_header[6] = static_cast<uint8_t>((m_width >> 16) & 0xFF);
    info_header[7] = static_cast<uint8_t>((m_width >> 24) & 0xFF);
    // Height
    info_header[8] = static_cast<uint8_t>(m_height & 0xFF);
    info_header[9] = static_cast<uint8_t>((m_height >> 8) & 0xFF);
    info_header[10] = static_cast<uint8_t>((m_height >> 16) & 0xFF);
    info_header[11] = static_cast<uint8_t>((m_height >> 24) & 0xFF);
    // Planes
    info_header[12] = 1;
    // Bits per pixel (24)
    info_header[14] = 24;
    // Compression (0 = none)
    // Image size
    info_header[20] = static_cast<uint8_t>(image_size & 0xFF);
    info_header[21] = static_cast<uint8_t>((image_size >> 8) & 0xFF);
    info_header[22] = static_cast<uint8_t>((image_size >> 16) & 0xFF);
    info_header[23] = static_cast<uint8_t>((image_size >> 24) & 0xFF);

    file.write(reinterpret_cast<const char*>(file_header), 14);
    file.write(reinterpret_cast<const char*>(info_header), 40);

    // Pixels (stored bottom-to-top, BGR order)
    std::vector<uint8_t> row_buffer(row_stride, 0);
    for (int y = m_height - 1; y >= 0; --y) {
        for (int x = 0; x < m_width; ++x) {
            const auto& p = m_pixels[y * m_width + x];
            row_buffer[x * 3 + 0] = p.b;
            row_buffer[x * 3 + 1] = p.g;
            row_buffer[x * 3 + 2] = p.r;
        }
        file.write(reinterpret_cast<const char*>(row_buffer.data()), row_stride);
    }

    return true;
}

} // namespace litebird
