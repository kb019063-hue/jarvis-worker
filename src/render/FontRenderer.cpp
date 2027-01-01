#include "litebird/render/FontRenderer.hpp"
#include "litebird/render/WoffDecoder.hpp"
#include "litebird/render/Woff2Decoder.hpp"
#include "litebird/js/StringUnicodeTables.hpp"
#include "litebird/render/CffSeacTables.hpp"

#include <algorithm>
#include <map>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace litebird {

namespace {

// Embedded 8x8 fallback font for environments without system `.ttf` files.
static const uint8_t FALLBACK_FONT_8X8[96][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x3c,0x3c,0x18,0x18,0x00,0x18,0x00},
    {0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00}, {0x6c,0x6c,0xfe,0x6c,0xfe,0x6c,0x6c,0x00},
    {0x18,0x7e,0xc0,0x7c,0x06,0xfc,0x18,0x00}, {0x00,0xc6,0xcc,0x18,0x30,0x66,0xc6,0x00},
    {0x38,0x6c,0x38,0x76,0xdc,0xcc,0x76,0x00}, {0x30,0x30,0x10,0x20,0x00,0x00,0x00,0x00},
    {0x0c,0x18,0x30,0x30,0x30,0x18,0x0c,0x00}, {0x30,0x18,0x0c,0x0c,0x0c,0x18,0x30,0x00},
    {0x00,0x66,0x3c,0xff,0x3c,0x66,0x00,0x00}, {0x00,0x18,0x18,0x7e,0x18,0x18,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, {0x00,0x00,0x00,0x7e,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, {0x06,0x0c,0x18,0x30,0x60,0xc0,0x80,0x00},
    {0x7c,0xc6,0xce,0xd6,0xe6,0xc6,0x7c,0x00}, {0x18,0x38,0x18,0x18,0x18,0x18,0x7e,0x00},
    {0x7c,0xc6,0x06,0x1c,0x30,0x60,0xfe,0x00}, {0x7c,0xc6,0x06,0x3c,0x06,0xc6,0x7c,0x00},
    {0x1c,0x3c,0x6c,0xcc,0xfe,0x0c,0x1e,0x00}, {0xfe,0xc0,0xfc,0x06,0x06,0xc6,0x7c,0x00},
    {0x38,0x60,0xc0,0xfc,0xc6,0xc6,0x7c,0x00}, {0xfe,0xc6,0x0c,0x18,0x30,0x30,0x30,0x00},
    {0x7c,0xc6,0xc6,0x7c,0xc6,0xc6,0x7c,0x00}, {0x7c,0xc6,0xc6,0x7e,0x06,0x0c,0x78,0x00},
    {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}, {0x00,0x18,0x18,0x00,0x18,0x18,0x30,0x00},
    {0x0c,0x18,0x30,0x60,0x30,0x18,0x0c,0x00}, {0x00,0x00,0x7e,0x00,0x7e,0x00,0x00,0x00},
    {0x30,0x18,0x0c,0x06,0x0c,0x18,0x30,0x00}, {0x7c,0xc6,0x0c,0x18,0x18,0x00,0x18,0x00},
    {0x7c,0xc6,0xde,0xde,0xdc,0xc0,0x7c,0x00}, {0x38,0x6c,0xc6,0xfe,0xc6,0xc6,0xc6,0x00},
    {0xfc,0x66,0x66,0x7c,0x66,0x66,0xfc,0x00}, {0x3c,0x66,0xc0,0xc0,0xc0,0x66,0x3c,0x00},
    {0xf8,0x6c,0x66,0x66,0x66,0x6c,0xf8,0x00}, {0xfe,0x62,0x68,0x78,0x68,0x62,0xfe,0x00},
    {0xfe,0x62,0x68,0x78,0x68,0x60,0xf0,0x00}, {0x3c,0x66,0xc0,0xc0,0xce,0x66,0x3e,0x00},
    {0xc6,0xc6,0xc6,0xfe,0xc6,0xc6,0xc6,0x00}, {0x7e,0x18,0x18,0x18,0x18,0x18,0x7e,0x00},
    {0x1e,0x0c,0x0c,0x0c,0xcc,0xcc,0x78,0x00}, {0xe6,0x66,0x6c,0x78,0x6c,0x66,0xe6,0x00},
    {0xf0,0x60,0x60,0x60,0x62,0x66,0xfe,0x00}, {0xc6,0xee,0xfe,0xfe,0xd6,0xc6,0xc6,0x00},
    {0xc6,0xe6,0xf6,0xfe,0xde,0xce,0xc6,0x00}, {0x7c,0xc6,0xc6,0xc6,0xc6,0xc6,0x7c,0x00},
    {0xfc,0x66,0x66,0x7c,0x60,0x60,0xf0,0x00}, {0x7c,0xc6,0xc6,0xc6,0xd6,0x7c,0x0e,0x00},
    {0xfc,0x66,0x66,0x7c,0x6c,0x66,0xe6,0x00}, {0x7c,0xc6,0x60,0x38,0x0c,0xc6,0x7c,0x00},
    {0x7e,0x7e,0x5a,0x18,0x18,0x18,0x3c,0x00}, {0xc6,0xc6,0xc6,0xc6,0xc6,0xc6,0x7c,0x00},
    {0xc6,0xc6,0xc6,0xc6,0x6c,0x38,0x10,0x00}, {0xc6,0xc6,0xd6,0xfe,0xfe,0xee,0xc6,0x00},
    {0xc6,0x6c,0x38,0x38,0x6c,0xc6,0xc6,0x00}, {0x66,0x66,0x66,0x3c,0x18,0x18,0x3c,0x00},
    {0xfe,0xc6,0x8c,0x18,0x32,0x66,0xfe,0x00}, {0x3c,0x30,0x30,0x30,0x30,0x30,0x3c,0x00},
    {0xc0,0x60,0x30,0x18,0x0c,0x06,0x02,0x00}, {0x3c,0x0c,0x0c,0x0c,0x0c,0x0c,0x3c,0x00},
    {0x10,0x38,0x6c,0xc6,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0x00,0x00,0xff,0x00},
    {0x30,0x18,0x0c,0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x78,0x0c,0x7c,0xcc,0x76,0x00},
    {0xe0,0x60,0x7c,0x66,0x66,0x66,0xdc,0x00}, {0x00,0x00,0x7c,0xc6,0xc0,0xc6,0x7c,0x00},
    {0x1c,0x0c,0x7c,0xcc,0xcc,0xcc,0x76,0x00}, {0x00,0x00,0x7c,0xc6,0xfe,0xc0,0x7c,0x00},
    {0x1c,0x36,0x30,0x78,0x30,0x30,0x78,0x00}, {0x00,0x00,0x76,0xcc,0xcc,0x7c,0x0c,0xf8},
    {0xe0,0x60,0x6c,0x76,0x66,0x66,0xe6,0x00}, {0x18,0x00,0x38,0x18,0x18,0x18,0x3c,0x00},
    {0x06,0x00,0x0e,0x06,0x06,0x66,0x3c,0x00}, {0xe0,0x60,0x66,0x6c,0x78,0x6c,0xe6,0x00},
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3c,0x00}, {0x00,0x00,0xec,0xfe,0xd6,0xd6,0xd6,0x00},
    {0x00,0x00,0xdc,0x66,0x66,0x66,0x66,0x00}, {0x00,0x00,0x7c,0xc6,0xc6,0xc6,0x7c,0x00},
    {0x00,0x00,0xdc,0x66,0x66,0x7c,0x60,0xf0}, {0x00,0x00,0x76,0xcc,0xcc,0x7c,0x0c,0x1e},
    {0x00,0x00,0xdc,0x76,0x60,0x60,0xf0,0x00}, {0x00,0x00,0x7c,0xc0,0x7c,0x06,0xfc,0x00},
    {0x30,0x30,0xfc,0x30,0x30,0x34,0x18,0x00}, {0x00,0x00,0xcc,0xcc,0xcc,0xcc,0x76,0x00},
    {0x00,0x00,0xc6,0xc6,0x6c,0x38,0x10,0x00}, {0x00,0x00,0xc6,0xd6,0xfe,0xee,0xc6,0x00},
    {0x00,0x00,0xc6,0x6c,0x38,0x6c,0xc6,0x00}, {0x00,0x00,0xc6,0xc6,0x7e,0x06,0x0c,0xf8},
    {0x00,0x00,0xfe,0xcc,0x18,0x32,0xfe,0x00}, {0x0e,0x18,0x18,0x70,0x18,0x18,0x0e,0x00},
    {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, {0x70,0x18,0x18,0x0e,0x18,0x18,0x70,0x00},
    {0x76,0xdc,0x00,0x00,0x00,0x00,0x00,0x00}
};

bool is_variation_selector(uint32_t cp) {
    return (cp >= 0x180Bu && cp <= 0x180Du) || cp == 0x180Fu ||
           (cp >= 0xFE00u && cp <= 0xFE0Fu) || (cp >= 0xE0100u && cp <= 0xE01EFu);
}

uint32_t read_u24_be(const std::vector<uint8_t>& d, std::size_t off) {
    if (off + 3 > d.size()) return 0;
    return (uint32_t(d[off]) << 16) | (uint32_t(d[off + 1]) << 8) | d[off + 2];
}

uint16_t read_u16_be(const std::vector<uint8_t>& d, std::size_t off) {
    if (off + 2 > d.size()) return 0;
    return static_cast<uint16_t>((static_cast<uint16_t>(d[off]) << 8) | d[off + 1]);
}

int16_t read_i16_be(const std::vector<uint8_t>& d, std::size_t off) {
    return static_cast<int16_t>(read_u16_be(d, off));
}

uint32_t read_u32_be(const std::vector<uint8_t>& d, std::size_t off) {
    if (off + 4 > d.size()) return 0;
    return (static_cast<uint32_t>(d[off]) << 24) |
           (static_cast<uint32_t>(d[off + 1]) << 16) |
           (static_cast<uint32_t>(d[off + 2]) << 8) |
           static_cast<uint32_t>(d[off + 3]);
}

// Decodes one UTF-8 scalar value and advances `pos`. Invalid sequences emit U+FFFD.
uint32_t next_utf8_codepoint(std::string_view s, std::size_t& pos) {
    if (pos >= s.size()) return 0;
    const uint8_t b0 = static_cast<uint8_t>(s[pos++]);
    if (b0 < 0x80) return b0;
    if ((b0 & 0xE0) == 0xC0) {
        if (pos >= s.size()) return 0xFFFD;
        const uint8_t b1 = static_cast<uint8_t>(s[pos]);
        if ((b1 & 0xC0) != 0x80) return 0xFFFD;
        ++pos;
        const uint32_t cp = ((static_cast<uint32_t>(b0 & 0x1F) << 6) | (b1 & 0x3F));
        return (cp >= 0x80) ? cp : 0xFFFD;
    }
    if ((b0 & 0xF0) == 0xE0) {
        if (pos + 1 >= s.size()) { pos = s.size(); return 0xFFFD; }
        const uint8_t b1 = static_cast<uint8_t>(s[pos]);
        const uint8_t b2 = static_cast<uint8_t>(s[pos + 1]);
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) { ++pos; return 0xFFFD; }
        pos += 2;
        const uint32_t cp = (static_cast<uint32_t>(b0 & 0x0F) << 12) |
                            (static_cast<uint32_t>(b1 & 0x3F) << 6) |
                            (b2 & 0x3F);
        if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) return 0xFFFD;
        return cp;
    }
    if ((b0 & 0xF8) == 0xF0) {
        if (pos + 2 >= s.size()) { pos = s.size(); return 0xFFFD; }
        const uint8_t b1 = static_cast<uint8_t>(s[pos]);
        const uint8_t b2 = static_cast<uint8_t>(s[pos + 1]);
        const uint8_t b3 = static_cast<uint8_t>(s[pos + 2]);
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) { ++pos; return 0xFFFD; }
        pos += 3;
        const uint32_t cp = (static_cast<uint32_t>(b0 & 0x07) << 18) |
                            (static_cast<uint32_t>(b1 & 0x3F) << 12) |
                            (static_cast<uint32_t>(b2 & 0x3F) << 6) |
                            (b3 & 0x3F);
        return (cp >= 0x10000 && cp <= 0x10FFFF) ? cp : 0xFFFD;
    }
    return 0xFFFD;
}

void flatten_quad_bezier(
    float x0, float y0,
    float cx, float cy,
    float x1, float y1,
    int depth,
    std::vector<std::pair<float, float>>& pts
) {
    const float mx = 0.5f * (x0 + x1);
    const float my = 0.5f * (y0 + y1);
    const float dx = cx - mx;
    const float dy = cy - my;
    if (depth >= 6 || (dx * dx + dy * dy) <= 0.03f) {
        pts.emplace_back(x1, y1);
        return;
    }
    const float q0x = 0.5f * (x0 + cx);
    const float q0y = 0.5f * (y0 + cy);
    const float q1x = 0.5f * (cx + x1);
    const float q1y = 0.5f * (cy + y1);
    const float midx = 0.5f * (q0x + q1x);
    const float midy = 0.5f * (q0y + q1y);
    flatten_quad_bezier(x0, y0, q0x, q0y, midx, midy, depth + 1, pts);
    flatten_quad_bezier(midx, midy, q1x, q1y, x1, y1, depth + 1, pts);
}

/// Flattens a cubic bezier the way the quad flattener above flattens a conic:
/// adaptively, until both control points sit close enough to the chord that
/// the remaining error is far under a hundredth of a pixel, or the subdivision
/// depth gives out. CFF charstrings draw cubics; this is what turns them into
/// the same polyline the glyf path feeds the scanliner. The tolerance is set
/// so that a Type 2 face rasterizes its curves to the same eight-bit coverage
/// the TrueType face of the same outlines does: a quad is exactly a cubic
/// (the control points land two thirds of the way to it), so any visible
/// difference is this flattener's error, and a coarser first cut put four
/// counts of ink on fringe pixels Chromium and the TrueType path agree on.
void flatten_cubic_bezier(
    float x0, float y0,
    float c1x, float c1y,
    float c2x, float c2y,
    float x1, float y1,
    int depth,
    std::vector<std::pair<float, float>>& pts
) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len2 = dx * dx + dy * dy;
    // Distance of each control point from the chord: the cross product of
    // (control - start) with the chord direction, divided by the chord length.
    float d1x = 0.0f, d1y = 0.0f, d2x = 0.0f, d2y = 0.0f;
    if (len2 > 1e-12f) {
        const float inv = 1.0f / len2;
        float t1 = ((c1x - x0) * dx + (c1y - y0) * dy) * inv;
        float t2 = ((c2x - x0) * dx + (c2y - y0) * dy) * inv;
        t1 = std::clamp(t1, 0.0f, 1.0f);
        t2 = std::clamp(t2, 0.0f, 1.0f);
        d1x = (c1x - x0) - t1 * dx;
        d1y = (c1y - y0) - t1 * dy;
        d2x = (c2x - x0) - t2 * dx;
        d2y = (c2y - y0) - t2 * dy;
    } else {
        d1x = c1x - x0; d1y = c1y - y0;
        d2x = c2x - x0; d2y = c2y - y0;
    }
    if (depth >= 14 || (d1x * d1x + d1y * d1y) + (d2x * d2x + d2y * d2y) <= 1e-4f) {
        pts.emplace_back(x1, y1);
        return;
    }
    const float a1x = 0.5f * (x0 + c1x), a1y = 0.5f * (y0 + c1y);
    const float a2x = 0.5f * (c1x + c2x), a2y = 0.5f * (c1y + c2y);
    const float a3x = 0.5f * (c2x + x1), a3y = 0.5f * (c2y + y1);
    const float bx = 0.5f * (a1x + a2x), by = 0.5f * (a1y + a2y);
    const float cx = 0.5f * (a2x + a3x), cy = 0.5f * (a2y + a3y);
    const float mx = 0.5f * (bx + cx), my = 0.5f * (by + cy);
    flatten_cubic_bezier(x0, y0, a1x, a1y, bx, by, mx, my, depth + 1, pts);
    flatten_cubic_bezier(mx, my, cx, cy, a3x, a3y, x1, y1, depth + 1, pts);
}

/// Leans a rasterized glyph as if it had come from an italic face, by
/// `skew` px of run per px of height above the baseline.
///
/// A host with no italic face is the normal case, not the exception -- the
/// machine this was written on has six DejaVu files and not one of them is
/// slanted -- and CSS says a browser that cannot find a slanted face skews an
/// upright one rather than leave the text upright. So the shear happens on the
/// bitmap, per row: every row is the glyph at one height above the baseline,
/// which is exactly the line a shear moves along.
///
/// Rows above the baseline move right and rows below it -- a descender -- move
/// left, so the result is given room on both sides and its bearing moves with
/// it. Getting that wrong is not cosmetic: clip the descender's overhang and
/// the tail of every `g` is cut off.
void apply_synthetic_oblique(GlyphBitmap& bmp, float skew) {
    if (bmp.width <= 0 || bmp.height <= 0) return;
    if (bmp.coverage.size() < static_cast<std::size_t>(bmp.width) * static_cast<std::size_t>(bmp.height)) {
        return;
    }

    const auto shift_of_row = [&bmp, skew](int row) {
        // `bearing_y` is how far the top row is above the baseline, so row `r`
        // is `bearing_y - r` px above it, and leans right by that much times
        // the skew.
        const float above_baseline = static_cast<float>(bmp.bearing_y - row);
        return static_cast<int>(std::lround(skew * above_baseline));
    };

    int min_shift = 0;
    int max_shift = 0;
    for (int r = 0; r < bmp.height; ++r) {
        const int shift = shift_of_row(r);
        min_shift = std::min(min_shift, shift);
        max_shift = std::max(max_shift, shift);
    }

    const int new_width = bmp.width + (max_shift - min_shift);
    std::vector<uint8_t> sheared(static_cast<std::size_t>(new_width) * static_cast<std::size_t>(bmp.height), 0);
    for (int r = 0; r < bmp.height; ++r) {
        const int offset = shift_of_row(r) - min_shift;
        for (int c = 0; c < bmp.width; ++c) {
            const uint8_t coverage = bmp.coverage[static_cast<std::size_t>(r) * static_cast<std::size_t>(bmp.width) +
                                                  static_cast<std::size_t>(c)];
            if (coverage != 0) {
                sheared[static_cast<std::size_t>(r) * static_cast<std::size_t>(new_width) +
                        static_cast<std::size_t>(c + offset)] = coverage;
            }
        }
    }

    bmp.bearing_x += min_shift;
    bmp.width = new_width;
    bmp.coverage = std::move(sheared);
}

GlyphBitmap rasterize_fallback_8x8(uint32_t cp, int pixel_size, bool bold) {
    GlyphBitmap bmp;
    const int px = std::clamp(pixel_size, 6, 128);
    bmp.advance = std::max(1.0f, px * 0.55f);
    if (cp == ' ' || cp == '\t') return bmp;
    char ch = (cp >= 32 && cp <= 126) ? static_cast<char>(cp) : '?';
    const uint8_t* glyph = FALLBACK_FONT_8X8[static_cast<uint8_t>(ch) - 32];
    const int w = std::max(4, static_cast<int>(std::lround(px * 0.55f)) + (bold ? 1 : 0));
    const int h = px;
    bmp.width = w;
    bmp.height = h;
    bmp.bearing_x = 0;
    bmp.bearing_y = static_cast<int>(std::lround(px * 0.8f));
    bmp.coverage.assign(static_cast<std::size_t>(w * h), 0);
    for (int y = 0; y < h; ++y) {
        const int sy = std::clamp(y * 8 / h, 0, 7);
        for (int x = 0; x < w; ++x) {
            const int sx = std::clamp(x * 8 / std::max(1, w - (bold ? 1 : 0)), 0, 7);
            bool set = (glyph[sy] & (0x80u >> sx)) != 0;
            if (!set && bold && x > 0) {
                const int sx_prev = std::clamp((x - 1) * 8 / std::max(1, w - 1), 0, 7);
                set = (glyph[sy] & (0x80u >> sx_prev)) != 0;
            }
            if (set) bmp.coverage[static_cast<std::size_t>(y * w + x)] = 255;
        }
    }
    return bmp;
}

} // namespace

// --- the `name` table -------------------------------------------------------
//
// A CSS `font-family` list names families in English words ("DejaVu Serif",
// "monospace"). The only place a font file says which of those it is is its
// `name` table, so family selection has to read it — and to read it for every
// `.ttf` on the host without loading a single one of them, because the whole
// point of asking is to decide what to load.
//
// The table is: uint16 format, uint16 count, uint16 stringOffset, then `count`
// records of {platformID, encodingID, languageID, nameID, length, offset}, with
// the strings themselves at `stringOffset` from the start of the table.
//
// Name ids: 1 family, 2 subfamily, 16 typographic family, 17 typographic
// subfamily. Where 16/17 exist they are the better answer: a family of eight
// weights is one typographic family and four legacy families.

namespace {

constexpr uint16_t kNameFamily = 1;
constexpr uint16_t kNameSubfamily = 2;
constexpr uint16_t kNameTypoFamily = 16;
constexpr uint16_t kNameTypoSubfamily = 17;

/// How much a `name` record is preferred, higher first. Windows UCS-2 is what
/// essentially every font on the platforms this runs on has; Unicode-platform
/// records are the same encoding and equally good; Mac Roman is a last resort,
/// because decoding it properly needs a table nobody here can test.
int name_record_rank(uint16_t platform, uint16_t encoding, bool is_english) {
    if ((platform == 3 && (encoding == 1 || encoding == 0)) || platform == 0) {
        return is_english ? 30 : 20;
    }
    if (platform == 1 && encoding == 0) {
        return is_english ? 10 : 5;
    }
    return 0;                     // an encoding this cannot decode is not an answer
}

/// The bytes of a `name` record as UTF-8.
///
/// Windows and Unicode-platform strings are UTF-16BE ( UCS-4 for the two
/// encodings nobody ships, which are left out rather than guessed at). Mac
/// Roman is taken byte by byte, and a byte outside ASCII is dropped: a mangled
/// name would match the wrong family, and a short one merely fails to match,
/// which falls through to the next candidate. That is the right way to be
/// wrong.
std::string name_record_string(const std::vector<uint8_t>& table,
                               std::size_t strings, uint16_t length,
                               uint16_t offset, uint16_t platform) {
    const std::size_t start = strings + offset;
    if (offset + length > table.size() || start + length > table.size()) return {};

    if (platform == 1) {
        std::string out;
        for (uint16_t i = 0; i < length; ++i) {
            const uint8_t b = table[start + i];
            if (b < 0x80 && b != 0) out.push_back(static_cast<char>(b));
        }
        return out;
    }

    std::string out;
    for (uint16_t i = 0; i + 1 < length; i += 2) {
        const uint32_t cp = (static_cast<uint32_t>(table[start + i]) << 8) |
                            static_cast<uint32_t>(table[start + i + 1]);
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

/// Chromium 158's synthetic small capitals, measured rather than assumed:
/// `tools/shaping/caps_synthesis.py` asks the reference engine for a face with
/// no caps features and reads back 14px of advance at 20px of text, 45 at 21,
/// 48 at 23 and 69 at 33 — `round(0.7 * size)` whole pixels, the size the
/// rasterizer is handed. The glyph substituted is the uppercase one, so the
/// advance is the uppercase glyph's own at that size, which is why `abf` in a
/// face whose `a`/`b`/`f` are narrower than `A`/`B`/`F` comes out wider than
/// the lowercase run it replaced.
constexpr float kSyntheticCapsScale = 0.7f;

int synthetic_caps_px(float font_size) {
    if (!(font_size > 0.0f)) return 0;
    const int px = static_cast<int>(std::lround(font_size * kSyntheticCapsScale));
    return std::clamp(px, 1, 200);
}

/// The simple uppercase mapping of one codepoint: `a` -> `A`, `ä` -> `Ä`, and
/// a character with none answers itself. A mapping that expands to several
/// characters (`ß` -> `SS`) is not a glyph substitution and answers zero, so
/// the caller leaves that character where it was.
uint32_t simple_upper_codepoint(uint32_t cp) {
    if (cp < 0x80u) return (cp >= 'a' && cp <= 'z') ? cp - 32u : cp;
    char16_t units[2];
    std::size_t len = 0;
    if (cp <= 0xFFFFu) {
        units[len++] = static_cast<char16_t>(cp);
    } else {
        const uint32_t value = cp - 0x10000u;
        units[len++] = static_cast<char16_t>(0xD800u + (value >> 10));
        units[len++] = static_cast<char16_t>(0xDC00u + (value & 0x3FFu));
    }
    const std::u16string upper = unicode::to_upper_utf16(units, len);
    if (upper.size() == 1u) {
        if (upper[0] >= 0xD800u && upper[0] <= 0xDFFFu) return 0;
        return static_cast<uint32_t>(upper[0]);
    }
    if (upper.size() == 2u && upper[0] >= 0xD800u && upper[0] <= 0xDBFFu &&
        upper[1] >= 0xDC00u && upper[1] <= 0xDFFFu) {
        return 0x10000u + ((static_cast<uint32_t>(upper[0]) - 0xD800u) << 10) +
               (static_cast<uint32_t>(upper[1]) - 0xDC00u);
    }
    return 0;
}

/// What a face that lacks the caps feature has drawn in its place. `lower`
/// scales the letters that have an uppercase form (and draws that form),
/// `other` scales every other character without substituting one, which is
/// what Chromium does to digits, punctuation and the space under an
/// `all-` value or under `unicase`.
struct CapsSynthesis {
    bool lower{false};
    bool other{false};

    bool any() const { return lower || other; }
};

CapsSynthesis caps_synthesis_plan(uint8_t asked, uint8_t present) {
    using F = TrueTypeFont;
    CapsSynthesis plan;
    const bool small_caps = (asked & F::kCapsSmallCaps) != 0u;
    const bool caps_to_small = (asked & F::kCapsCapsToSmallCaps) != 0u;
    const bool petite = (asked & F::kCapsPetiteCaps) != 0u;
    const bool caps_to_petite = (asked & F::kCapsCapsToPetiteCaps) != 0u;
    const bool unicase = (asked & F::kCapsUnicase) != 0u;
    // `titling-caps` is never synthesised: Chromium leaves a face without
    // `titl` exactly as it was, and so does this.
    if (small_caps && (present & F::kCapsSmallCaps) == 0u) plan.lower = true;
    if (petite && (present & F::kCapsPetiteCaps) == 0u) plan.lower = true;
    if (caps_to_small && (present & F::kCapsCapsToSmallCaps) == 0u) plan.other = true;
    if (caps_to_petite && (present & F::kCapsCapsToPetiteCaps) == 0u) plan.other = true;
    if (unicase && (present & F::kCapsUnicase) == 0u) plan.other = true;
    return plan;
}

} // namespace

bool TrueTypeFont::read_names(const std::string& path, Names& out) {
    out = Names{};
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;

    uint8_t header[12];
    if (!file.read(reinterpret_cast<char*>(header), sizeof(header))) return false;
    const uint32_t sfnt = (static_cast<uint32_t>(header[0]) << 24) |
                          (static_cast<uint32_t>(header[1]) << 16) |
                          (static_cast<uint32_t>(header[2]) << 8) |
                          static_cast<uint32_t>(header[3]);
    if (sfnt != 0x00010000u && sfnt != 0x74727565u && sfnt != 0x4F54544Fu) return false;

    const uint16_t num_tables = (static_cast<uint16_t>(header[4]) << 8) | header[5];
    // Three tables, one pass over the directory: the name (to be asked for by
    // name), the weight and slant bits (`OS/2`), and the slant bit older fonts
    // put in `head` instead. The directory entries are read once and the tables
    // afterwards, because a file is a stream and this is two seeks cheaper than
    // walking it twice.
    uint32_t name_off = 0, name_len = 0;
    uint32_t os2_off = 0, os2_len = 0;
    uint32_t head_off = 0, head_len = 0;
    for (uint16_t i = 0; i < num_tables; ++i) {
        uint8_t rec[16];
        if (!file.read(reinterpret_cast<char*>(rec), sizeof(rec))) return false;
        const uint32_t off = (static_cast<uint32_t>(rec[8]) << 24) |
                             (static_cast<uint32_t>(rec[9]) << 16) |
                             (static_cast<uint32_t>(rec[10]) << 8) | rec[11];
        const uint32_t len = (static_cast<uint32_t>(rec[12]) << 24) |
                             (static_cast<uint32_t>(rec[13]) << 16) |
                             (static_cast<uint32_t>(rec[14]) << 8) | rec[15];
        if (std::memcmp(rec, "name", 4) == 0) {
            name_off = off;
            name_len = len;
        } else if (std::memcmp(rec, "OS/2", 4) == 0) {
            os2_off = off;
            os2_len = len;
        } else if (std::memcmp(rec, "head", 4) == 0) {
            head_off = off;
            head_len = len;
        }
    }
    if (name_len < 6 || name_len > 4u * 1024u * 1024u) return false;

    std::vector<uint8_t> table(name_len);
    file.clear();
    file.seekg(static_cast<std::streamoff>(name_off), std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(table.data()), static_cast<std::streamsize>(name_len))) {
        return false;
    }

    const uint16_t count = read_u16_be(table, 2);
    const uint16_t strings = read_u16_be(table, 4);
    if (6u + static_cast<std::size_t>(count) * 12u > table.size()) return false;

    // Best record seen so far for each of the four ids.
    int best_rank[18] = {0};
    std::string best[18];
    for (uint16_t i = 0; i < count; ++i) {
        const std::size_t rec = 6u + static_cast<std::size_t>(i) * 12u;
        const uint16_t platform = read_u16_be(table, rec);
        const uint16_t encoding = read_u16_be(table, rec + 2);
        const uint16_t language = read_u16_be(table, rec + 4);
        const uint16_t name_id = read_u16_be(table, rec + 6);
        const uint16_t length = read_u16_be(table, rec + 8);
        const uint16_t offset = read_u16_be(table, rec + 10);
        if (name_id >= 18) continue;

        const int rank = name_record_rank(platform, encoding, language == 0x0409);
        if (rank <= best_rank[name_id]) continue;
        std::string s = name_record_string(table, strings, length, offset, platform);
        if (s.empty()) continue;
        best_rank[name_id] = rank;
        best[name_id] = std::move(s);
    }

    out.family = best[kNameTypoFamily].empty() ? best[kNameFamily] : best[kNameTypoFamily];
    out.subfamily = best[kNameTypoSubfamily].empty() ? best[kNameSubfamily] : best[kNameTypoSubfamily];

    // The OS/2 fields that say what the face *is*, which its name only claims.
    // `usWeightClass` and `usWidthClass` are at 4 and 6; `fsSelection` is at 62
    // in every version of the table (0 through 5), and the shortest table is 78
    // bytes, so a 64-byte read is enough for all three and short files are
    // refused rather than guessed at.
    const auto read_table = [&file](uint32_t off, uint32_t len, std::size_t want) {
        std::vector<uint8_t> bytes;
        if (len < want) return bytes;
        bytes.resize(want);
        file.clear();
        file.seekg(static_cast<std::streamoff>(off), std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(want))) {
            bytes.clear();
        }
        return bytes;
    };
    if (const std::vector<uint8_t> os2 = read_table(os2_off, os2_len, 64); os2.size() == 64) {
        const uint16_t weight = read_u16_be(os2, 4);
        // 1..1000 is the scale; anything else is a table this cannot trust.
        if (weight >= 1 && weight <= 1000) out.weight = weight;
        const uint16_t width_class = read_u16_be(os2, 6);
        // OpenType defines the nine width classes, with 5 as normal. Zero and
        // out-of-range values are not values CSS can ask for.
        if (width_class >= 1 && width_class <= 9) out.width_class = width_class;
        if ((read_u16_be(os2, 62) & 0x0001u) != 0) out.italic = true;
    }
    if (const std::vector<uint8_t> head = read_table(head_off, head_len, 46); head.size() == 46) {
        if ((read_u16_be(head, 44) & 0x0002u) != 0) out.italic = true;
    }

    return !out.family.empty();
}

bool TrueTypeFont::find_table(const char tag[4], uint32_t& offset_out, uint32_t& length_out) const {
    offset_out = 0;
    length_out = 0;
    if (m_data.size() < 12) return false;
    const uint16_t num_tables = read_u16_be(m_data, 4);
    if (12u + static_cast<std::size_t>(num_tables) * 16u > m_data.size()) return false;
    for (uint16_t i = 0; i < num_tables; ++i) {
        const std::size_t rec = 12u + static_cast<std::size_t>(i) * 16u;
        if (std::memcmp(&m_data[rec], tag, 4) == 0) {
            const uint32_t off = read_u32_be(m_data, rec + 8);
            const uint32_t len = read_u32_be(m_data, rec + 12);
            if (static_cast<std::size_t>(off) + static_cast<std::size_t>(len) <= m_data.size()) {
                offset_out = off;
                length_out = len;
                return true;
            }
            return false;
        }
    }
    return false;
}

bool TrueTypeFont::load_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    const auto sz = file.tellg();
    if (sz <= 0 || sz > 32 * 1024 * 1024) return false;
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(sz));
    if (!file.read(reinterpret_cast<char*>(bytes.data()), sz)) return false;
    return load_memory(std::move(bytes));
}

bool TrueTypeFont::load_memory(std::vector<uint8_t> data) {
    m_loaded = false;
    m_variation_cmap = 0;
    if (data.size() >= 4 && read_u32_be(data, 0) == 0x774f4646u) {
        std::vector<uint8_t> sfnt;
        if (!decode_woff1(data, sfnt)) { m_data.clear(); return false; }
        data = std::move(sfnt);
    }
    if (data.size() >= 4 && read_u32_be(data, 0) == 0x774f4632u) {
        std::vector<uint8_t> sfnt;
        if (!decode_woff2(data, sfnt)) { m_data.clear(); return false; }
        data = std::move(sfnt);
    }
    m_data = std::move(data);
    if (m_data.size() < 32) return false;

    const uint32_t sfnt = read_u32_be(m_data, 0);
    // TrueType outlines, or CFF outlines in an OTTO container -- a `CFF `
    // table for CFF 1, a `CFF2` table for the variable format (Phase 1097).
    uint32_t cff_off = 0, cff_len = 0;
    const bool has_cff = find_table("CFF ", cff_off, cff_len);
    uint32_t cff2_off = 0, cff2_len = 0;
    const bool has_cff2 = find_table("CFF2", cff2_off, cff2_len);
    if (has_cff && has_cff2) return false; // one outline format or the other
    if (sfnt == 0x4F54544Fu) {
        if (!has_cff && !has_cff2) return false; // an OTTO container that names no CFF table
    } else if (sfnt != 0x00010000u && sfnt != 0x74727565u) {
        return false;
    }

    uint32_t head_off = 0, head_len = 0;
    uint32_t hhea_off = 0, hhea_len = 0;
    uint32_t maxp_off = 0, maxp_len = 0;
    uint32_t hmtx_off = 0, hmtx_len = 0;
    uint32_t cmap_off = 0, cmap_len = 0;
    if (!find_table("head", head_off, head_len) || head_len < 54) return false;
    if (!find_table("hhea", hhea_off, hhea_len) || hhea_len < 36) return false;
    if (!find_table("maxp", maxp_off, maxp_len) || maxp_len < 6) return false;
    if (!find_table("hmtx", hmtx_off, hmtx_len)) return false;
    if (!find_table("cmap", cmap_off, cmap_len) || cmap_len < 4) return false;
    if (has_cff || has_cff2) {
        // CFF outlines: no glyf or loca, and the face loader below refuses
        // the container if the CFF table does not parse against its bounds.
        m_loca_offset = 0;
        m_loca_length = 0;
        m_glyf_offset = 0;
        m_glyf_length = 0;
    } else {
        if (!find_table("loca", m_loca_offset, m_loca_length)) return false;
        if (!find_table("glyf", m_glyf_offset, m_glyf_length)) return false;
    }

    // `GSUB`, `GDEF`, `GPOS`, and `kern` are all optional and their absence is
    // not a failure: a font without them simply lays out plain advances.
    m_ligature_sets.clear();
    m_has_gdef_glyph_class = false;
    m_gdef_glyph_class = OtfClassDef{};
    m_gdef_mark_attach_class = OtfClassDef{};
    m_gdef_mark_sets.clear();
    m_has_contextual_gsub = false;
    m_gsub_singles.clear();
    m_gsub_multiples.clear();
    m_gsub_alternates.clear();
    m_gsub_ligatures.clear();
    m_gsub_contexts.clear();
    m_gsub_lookups.clear();
    m_gsub_scripts.clear();
    m_has_gpos_kern = false;
    m_has_gpos_cursive = false;
    m_has_gpos_marks = false;
    m_has_contextual_gpos = false;
    m_gpos_known_marks.clear();
    m_gpos_singles.clear();
    m_gpos_pair_fmt1.clear();
    m_gpos_pair_fmt2.clear();
    m_gpos_cursives.clear();
    m_gpos_mark_base.clear();
    m_gpos_mark_lig.clear();
    m_gpos_mark_mark.clear();
    m_gpos_contexts.clear();
    m_gpos_lookups.clear();
    m_gpos_scripts.clear();

    uint32_t gdef_off = 0, gdef_len = 0;
    if (find_table("GDEF", gdef_off, gdef_len)) load_gdef(gdef_off, gdef_len);

    uint32_t gsub_off = 0, gsub_len = 0;
    if (find_table("GSUB", gsub_off, gsub_len)) load_ligatures(gsub_off, gsub_len);

    uint32_t gpos_off = 0, gpos_len = 0;
    if (find_table("GPOS", gpos_off, gpos_len)) load_gpos(gpos_off, gpos_len);

    m_kern_pairs_offset = 0;
    m_kern_pairs = 0;
    uint32_t kern_off = 0, kern_len = 0;
    // header: version u16, nTables u16; each subtable: version, length,
    // coverage, then the format-0 pair list's own search header.
    if (find_table("kern", kern_off, kern_len) && kern_len >= 18 && read_u16_be(m_data, kern_off) == 0) {
        const uint16_t subtables = read_u16_be(m_data, kern_off + 2);
        uint32_t pos = kern_off + 4;
        for (uint16_t i = 0; i < subtables; ++i) {
            if (pos + 14 > kern_off + kern_len) break;
            const uint16_t sub_length = read_u16_be(m_data, pos + 2);
            const uint16_t coverage = read_u16_be(m_data, pos + 4);
            // Format 0 is the pair list; bit 0 is "this affects the
            // horizontal advance", which is the only direction the pen has
            // here, and bit 2 would mean a cross-stream table whose values are
            // not advances at all.
            const bool format0 = (coverage >> 8) == 0;
            const bool horizontal = (coverage & 0x1u) != 0;
            const bool crosses = (coverage & 0x4u) != 0;
            if (format0 && horizontal && !crosses && sub_length >= 14) {
                const uint16_t pairs = read_u16_be(m_data, pos + 6);
                const std::size_t pairs_end = pos + 14u + static_cast<std::size_t>(pairs) * 6u;
                if (pairs > 0 && pairs_end <= static_cast<std::size_t>(kern_off) + kern_len &&
                    pairs_end <= m_data.size()) {
                    m_kern_pairs_offset = pos + 14;
                    m_kern_pairs = pairs;
                }
                break;
            }
            if (sub_length < 6) break;
            pos += sub_length;
        }
    }

    m_units_per_em = read_u16_be(m_data, head_off + 18);
    if (m_units_per_em == 0) return false;
    m_loc_format = read_i16_be(m_data, head_off + 50);
    if (m_loc_format != 0 && m_loc_format != 1) return false;

    m_ascent = read_i16_be(m_data, hhea_off + 4);
    m_descent = read_i16_be(m_data, hhea_off + 6);
    m_line_gap = read_i16_be(m_data, hhea_off + 8);
    m_num_hmetrics = read_u16_be(m_data, hhea_off + 34);
    m_num_glyphs = read_u16_be(m_data, maxp_off + 4);
    if (m_num_glyphs == 0 || m_num_hmetrics == 0) return false;
    if (static_cast<std::size_t>(m_num_hmetrics) * 4u > hmtx_len) return false;

    m_advance_widths.resize(m_num_glyphs);
    m_left_side_bearings.resize(m_num_glyphs);
    uint16_t last_adv = 0;
    int16_t last_lsb = 0;
    for (uint16_t i = 0; i < m_num_glyphs; ++i) {
        if (i < m_num_hmetrics) {
            last_adv = read_u16_be(m_data, hmtx_off + static_cast<std::size_t>(i) * 4u);
            last_lsb = read_i16_be(m_data, hmtx_off + static_cast<std::size_t>(i) * 4u + 2u);
        }
        m_advance_widths[i] = last_adv;
        m_left_side_bearings[i] = last_lsb;
    }

    // CFF outlines: parse the table once, against its own bounds, now that
    // numGlyphs is known (the CharStrings count must equal it). A CFF2
    // table parses as its own format, sharing the interpreter and the
    // run-to-end probe.
    if (has_cff && !parse_cff(cff_off, cff_len)) return false;
    if (has_cff2 && !parse_cff2(cff2_off, cff2_len)) return false;

    // Select Unicode cmap subtable (prefer format 12 full Unicode, else format 4 BMP).
    const uint16_t num_cmap_tables = read_u16_be(m_data, cmap_off + 2);
    uint32_t best_sub = 0;
    uint16_t best_fmt = 0;
    for (uint16_t i = 0; i < num_cmap_tables; ++i) {
        const std::size_t rec = cmap_off + 4u + static_cast<std::size_t>(i) * 8u;
        if (rec + 8 > static_cast<std::size_t>(cmap_off) + cmap_len) break;
        const uint16_t pid = read_u16_be(m_data, rec);
        const uint16_t eid = read_u16_be(m_data, rec + 2);
        const uint32_t rel = read_u32_be(m_data, rec + 4);
        if (rel > cmap_len || cmap_len - rel < 4u ||
            uint64_t(cmap_off) + rel > 0xffffffffu) continue;
        const uint32_t sub = cmap_off + rel;
        const uint16_t fmt = read_u16_be(m_data, sub);
        // Format 14 supplements the ordinary cmap, rather than replacing it.
        // Scan all records even after finding format 12: UVS often follows it.
        if (pid == 0 && eid == 5 && fmt == 14 && !m_variation_cmap) {
            load_variation_cmap(sub, cmap_len - rel);
        }

        const bool is_unicode = (pid == 0) || (pid == 3 && (eid == 1 || eid == 10));
        if (!is_unicode) continue;
        if (fmt == 12 && best_fmt != 12 && cmap_len - rel >= 16u) {
            best_sub = sub;
            best_fmt = 12;
        }
        if (fmt == 4 && best_fmt == 0 && cmap_len - rel >= 14u) {
            best_sub = sub;
            best_fmt = 4;
        }
    }
    if (best_fmt == 0) return false;
    m_cmap_subtable = best_sub;
    m_cmap_format = best_fmt;
    m_loaded = true;

    for (uint32_t cp = 0; cp < 128; ++cp) {
        m_ascii_glyphs[cp] = glyph_index(cp);
    }
    return true;
}

bool TrueTypeFont::load_variation_cmap(uint32_t offset, uint32_t available) {
    if (available < 10u) return false;
    const std::size_t base = offset;
    const uint32_t length = read_u32_be(m_data, base + 2u);
    const uint32_t count = read_u32_be(m_data, base + 6u);
    if (length < 10u || length > available || count > 260u ||
        count > (length - 10u) / 11u) return false;
    const std::size_t header = 10u + std::size_t(count) * 11u;
    auto scalar_range = [](uint32_t first, uint32_t last) {
        return last <= 0x10ffffu && !(first <= 0xdfffu && last >= 0xd800u);
    };
    // Exact aliases can share an array. Reject partial overlaps, so hostile
    // records cannot make us rescan a large mapping array hundreds of times.
    // At most two descriptors per legal selector; never one per mapping.
    struct CheckedArray { uint32_t start, end; unsigned kind; };
    std::vector<CheckedArray> checked;
    checked.reserve(std::size_t(count) * 2u);
    uint32_t previous_selector = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const std::size_t record = base + 10u + std::size_t(i) * 11u;
        const uint32_t selector = read_u24_be(m_data, record);
        if (!is_variation_selector(selector) || (i && selector <= previous_selector)) return false;
        previous_selector = selector;
        for (unsigned kind = 0; kind < 2; ++kind) {
            const uint32_t rel = read_u32_be(m_data, record + 3u + 4u * kind);
            if (!rel) continue;
            if (rel < header || rel > length || length - rel < 4u) return false;
            const uint32_t n = read_u32_be(m_data, base + rel);
            const uint32_t stride = kind ? 5u : 4u;
            if (n > (length - rel - 4u) / stride) return false;
            const uint32_t end = rel + 4u + n * stride;
            bool alias = false;
            for (const auto& have : checked) {
                if (have.start == rel && have.end == end && have.kind == kind) { alias = true; break; }
                if (rel < have.end && have.start < end) return false;
            }
            if (alias) continue;
            checked.push_back({rel, end, kind});
            uint32_t previous_end = 0;
            for (uint32_t j = 0; j < n; ++j) {
                const std::size_t item = base + rel + 4u + std::size_t(j) * stride;
                const uint32_t first = read_u24_be(m_data, item);
                const uint32_t last = first + (kind ? 0u : m_data[item + 3u]);
                if (!scalar_range(first, last) || (j && first <= previous_end)) return false;
                if (kind && read_u16_be(m_data, item + 3u) >= m_num_glyphs) return false;
                previous_end = last;
            }
        }
    }
    // Publish only after the complete optional table has passed bounded checks.
    // No expanded Unicode mapping or per-glyph allocation is needed.
    m_variation_cmap = offset;
    return true;
}

uint16_t TrueTypeFont::variation_glyph_index(uint32_t codepoint, uint32_t selector) const {
    if (!m_loaded || !m_variation_cmap || !is_variation_selector(selector) ||
        codepoint > 0x10ffffu || (codepoint >= 0xd800u && codepoint <= 0xdfffu)) return 0;
    const std::size_t base = m_variation_cmap;
    uint32_t lo = 0, hi = read_u32_be(m_data, base + 6u);
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        const std::size_t record = base + 10u + std::size_t(mid) * 11u;
        const uint32_t vs = read_u24_be(m_data, record);
        if (selector < vs) { hi = mid; continue; }
        if (selector > vs) { lo = mid + 1u; continue; }
        // A supported default UVS uses the ordinary cmap; explicit UVS
        // mappings supply their own glyph. No match means unsupported.
        for (unsigned kind : {0u, 1u}) {
            const uint32_t rel = read_u32_be(m_data, record + 3u + 4u * kind);
            if (!rel) continue;
            uint32_t left = 0, right = read_u32_be(m_data, base + rel);
            const uint32_t stride = kind ? 5u : 4u;
            while (left < right) {
                const uint32_t middle = left + (right - left) / 2u;
                const std::size_t item = base + rel + 4u + std::size_t(middle) * stride;
                const uint32_t first = read_u24_be(m_data, item);
                const uint32_t last = first + (kind ? 0u : m_data[item + 3u]);
                if (codepoint < first) right = middle;
                else if (codepoint > last) left = middle + 1u;
                else return kind ? read_u16_be(m_data, item + 3u) : glyph_index(codepoint);
            }
        }
        return 0;
    }
    return 0;
}

uint16_t TrueTypeFont::glyph_index(uint32_t codepoint) const {
    if (!m_loaded) return 0;
    if (m_cmap_format == 12) {
        const uint32_t num_groups = read_u32_be(m_data, m_cmap_subtable + 12);
        const std::size_t groups_base = m_cmap_subtable + 16u;
        if (groups_base + static_cast<std::size_t>(num_groups) * 12u > m_data.size()) return 0;
        uint32_t lo = 0, hi = num_groups;
        while (lo < hi) {
            const uint32_t mid = lo + (hi - lo) / 2;
            const std::size_t g = groups_base + static_cast<std::size_t>(mid) * 12u;
            const uint32_t start_cp = read_u32_be(m_data, g);
            const uint32_t end_cp = read_u32_be(m_data, g + 4);
            if (codepoint < start_cp) {
                hi = mid;
            } else if (codepoint > end_cp) {
                lo = mid + 1;
            } else {
                const uint32_t start_gid = read_u32_be(m_data, g + 8);
                const uint32_t gid = start_gid + (codepoint - start_cp);
                return (gid < m_num_glyphs) ? static_cast<uint16_t>(gid) : 0;
            }
        }
        return 0;
    }

    if (m_cmap_format == 4 && codepoint <= 0xFFFFu) {
        const uint16_t seg_count_x2 = read_u16_be(m_data, m_cmap_subtable + 6);
        const uint16_t seg_count = seg_count_x2 / 2;
        const std::size_t end_codes = m_cmap_subtable + 14u;
        const std::size_t start_codes = end_codes + seg_count_x2 + 2u;
        const std::size_t id_deltas = start_codes + seg_count_x2;
        const std::size_t id_range_offsets = id_deltas + seg_count_x2;
        if (id_range_offsets + seg_count_x2 > m_data.size()) return 0;

        uint16_t lo = 0, hi = seg_count;
        while (lo < hi) {
            const uint16_t mid = static_cast<uint16_t>(lo + (hi - lo) / 2);
            const uint16_t end_c = read_u16_be(m_data, end_codes + mid * 2u);
            if (codepoint > end_c) {
                lo = static_cast<uint16_t>(mid + 1);
            } else {
                hi = mid;
            }
        }
        if (lo >= seg_count) return 0;
        const uint16_t start_c = read_u16_be(m_data, start_codes + lo * 2u);
        if (codepoint < start_c) return 0;
        const int16_t id_delta = read_i16_be(m_data, id_deltas + lo * 2u);
        const std::size_t ro_pos = id_range_offsets + lo * 2u;
        const uint16_t id_range_offset = read_u16_be(m_data, ro_pos);
        if (id_range_offset == 0) {
            const uint16_t gid = static_cast<uint16_t>((static_cast<int32_t>(codepoint) + id_delta) & 0xFFFF);
            return (gid < m_num_glyphs) ? gid : 0;
        }
        const std::size_t glyph_addr = ro_pos + id_range_offset + (codepoint - start_c) * 2u;
        if (glyph_addr + 2 > m_data.size()) return 0;
        uint16_t gid = read_u16_be(m_data, glyph_addr);
        if (gid == 0) return 0;
        gid = static_cast<uint16_t>((static_cast<int32_t>(gid) + id_delta) & 0xFFFF);
        return (gid < m_num_glyphs) ? gid : 0;
    }
    return 0;
}

namespace {

constexpr uint32_t ot_tag(char a, char b, char c, char d) {
    return (static_cast<uint32_t>(static_cast<uint8_t>(a)) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 8) |
           static_cast<uint32_t>(static_cast<uint8_t>(d));
}

constexpr uint32_t kTagCommon = 0u;
constexpr uint32_t kTagInherited = 1u;
constexpr uint32_t kTagDflt = ot_tag('D', 'F', 'L', 'T');
constexpr uint32_t kTagLatn = ot_tag('l', 'a', 't', 'n');
constexpr uint32_t kTagArab = ot_tag('a', 'r', 'a', 'b');
constexpr uint32_t kTagHebr = ot_tag('h', 'e', 'b', 'r');
constexpr uint32_t kTagSyrc = ot_tag('s', 'y', 'r', 'c');
constexpr uint32_t kTagThaa = ot_tag('t', 'h', 'a', 'a');
constexpr uint32_t kTagNko  = ot_tag('n', 'k', 'o', ' ');
constexpr uint32_t kTagCyrl = ot_tag('c', 'y', 'r', 'l');
constexpr uint32_t kTagGrek = ot_tag('g', 'r', 'e', 'k');
constexpr uint32_t kTagCopt = ot_tag('c', 'o', 'p', 't');
constexpr uint32_t kTagArmn = ot_tag('a', 'r', 'm', 'n');
constexpr uint32_t kTagGeor = ot_tag('g', 'e', 'o', 'r');
constexpr uint32_t kTagKana = ot_tag('k', 'a', 'n', 'a');
constexpr uint32_t kTagHang = ot_tag('h', 'a', 'n', 'g');
constexpr uint32_t kTagThai = ot_tag('t', 'h', 'a', 'i');
constexpr uint32_t kTagLao  = ot_tag('l', 'a', 'o', ' ');
constexpr uint32_t kTagKhmr = ot_tag('k', 'h', 'm', 'r');
constexpr uint32_t kTagMong = ot_tag('m', 'o', 'n', 'g');
constexpr uint32_t kTagDev2 = ot_tag('d', 'e', 'v', '2');
constexpr uint32_t kTagDeva = ot_tag('d', 'e', 'v', 'a');
constexpr uint32_t kTagZzzz = ot_tag('Z', 'z', 'z', 'z');

constexpr uint32_t kHangulLBase = 0x1100u;
constexpr uint32_t kHangulVBase = 0x1161u;
constexpr uint32_t kHangulTBase = 0x11A7u;
constexpr uint32_t kHangulLCount = 19u;
constexpr uint32_t kHangulVCount = 21u;
constexpr uint32_t kHangulTCount = 28u;
constexpr uint32_t kHangulSBase = 0xAC00u;
constexpr uint32_t kHangulNCount = kHangulVCount * kHangulTCount;
constexpr uint32_t kHangulSCount = kHangulLCount * kHangulNCount;

bool is_combining_hangul_l(uint32_t u) {
    return u >= kHangulLBase && u < kHangulLBase + kHangulLCount;
}

bool is_combining_hangul_v(uint32_t u) {
    return u >= kHangulVBase && u < kHangulVBase + kHangulVCount;
}

bool is_combining_hangul_t(uint32_t u) {
    return u >= kHangulTBase + 1u && u < kHangulTBase + kHangulTCount;
}

bool is_combined_hangul_s(uint32_t u) {
    return u >= kHangulSBase && u < kHangulSBase + kHangulSCount;
}

bool is_hangul_l(uint32_t u) {
    return (u >= 0x1100u && u <= 0x115Fu) || (u >= 0xA960u && u <= 0xA97Cu);
}

bool is_hangul_v(uint32_t u) {
    return (u >= 0x1160u && u <= 0x11A7u) || (u >= 0xD7B0u && u <= 0xD7C6u);
}

bool is_hangul_t(uint32_t u) {
    return (u >= 0x11A8u && u <= 0x11FFu) || (u >= 0xD7CBu && u <= 0xD7FBu);
}

bool is_hangul_tone(uint32_t u) {
    return u >= 0x302Eu && u <= 0x302Fu;
}

bool is_rtl_script_tag(uint32_t tag) {
    return tag == kTagArab || tag == kTagHebr || tag == kTagSyrc ||
           tag == kTagThaa || tag == kTagNko;
}

bool is_digit_codepoint(uint32_t cp) {
    return (cp >= '0' && cp <= '9') ||
           (cp >= 0x0660u && cp <= 0x0669u) ||
           (cp >= 0x06F0u && cp <= 0x06F9u);
}

constexpr uint32_t kDefaultIgnorableBit = 1u << 31;
constexpr uint32_t kSkipIgnorableBit = 1u << 30;
constexpr uint32_t kSynthesizedMarkBit = 1u << 29;
constexpr uint32_t kNoIgnoreMarksBit = 1u << 28;

bool is_thai_lao_nonspacing_mark(uint32_t cp) {
    return cp == 0x0E31u || (cp >= 0x0E34u && cp <= 0x0E3Au) || (cp >= 0x0E47u && cp <= 0x0E4Eu) ||
           cp == 0x0EB1u || (cp >= 0x0EB4u && cp <= 0x0EBCu) || (cp >= 0x0EC8u && cp <= 0x0ECEu);
}

bool is_thai_lao_above_base_mark(uint32_t cp) {
    const uint32_t t = cp & ~0x0080u;
    return t == 0x0E31u || (t >= 0x0E34u && t <= 0x0E37u) ||
           t == 0x0E3Bu || (t >= 0x0E47u && t <= 0x0E4Eu);
}

enum class ThaiConsonantType : uint8_t { NC = 0, AC = 1, RC = 2, DC = 3, NotConsonant = 4 };
enum class ThaiMarkType : uint8_t { AV = 0, BV = 1, T = 2, NotMark = 3 };
enum class ThaiAction : uint8_t { NOP = 0, SD = 1, SL = 2, SDL = 3, RD = 4 };

ThaiConsonantType get_thai_consonant_type(uint32_t u) {
    if (u == 0x0E1Bu || u == 0x0E1Du || u == 0x0E1Fu) return ThaiConsonantType::AC;
    if (u == 0x0E0Du || u == 0x0E10u) return ThaiConsonantType::RC;
    if (u == 0x0E0Eu || u == 0x0E0Fu) return ThaiConsonantType::DC;
    if (u >= 0x0E01u && u <= 0x0E2Eu) return ThaiConsonantType::NC;
    return ThaiConsonantType::NotConsonant;
}

ThaiMarkType get_thai_mark_type(uint32_t u) {
    if (u == 0x0E31u || (u >= 0x0E34u && u <= 0x0E37u) ||
        u == 0x0E47u || (u >= 0x0E4Du && u <= 0x0E4Eu)) {
        return ThaiMarkType::AV;
    }
    if (u >= 0x0E38u && u <= 0x0E3Au) return ThaiMarkType::BV;
    if (u >= 0x0E48u && u <= 0x0E4Cu) return ThaiMarkType::T;
    return ThaiMarkType::NotMark;
}

bool thai_pua_candidates(uint32_t u, ThaiAction action, uint16_t& win_pua, uint16_t& mac_pua) {
    struct PuaMap { uint16_t u; uint16_t win_pua; uint16_t mac_pua; };
    static constexpr PuaMap kSd[] = {
        {0x0E48u, 0xF70Au, 0xF88Bu},
        {0x0E49u, 0xF70Bu, 0xF88Eu},
        {0x0E4Au, 0xF70Cu, 0xF891u},
        {0x0E4Bu, 0xF70Du, 0xF894u},
        {0x0E4Cu, 0xF70Eu, 0xF897u},
        {0x0E38u, 0xF718u, 0xF89Bu},
        {0x0E39u, 0xF719u, 0xF89Cu},
        {0x0E3Au, 0xF71Au, 0xF89Du},
    };
    static constexpr PuaMap kSdl[] = {
        {0x0E48u, 0xF705u, 0xF88Cu},
        {0x0E49u, 0xF706u, 0xF88Fu},
        {0x0E4Au, 0xF707u, 0xF892u},
        {0x0E4Bu, 0xF708u, 0xF895u},
        {0x0E4Cu, 0xF709u, 0xF898u},
    };
    static constexpr PuaMap kSl[] = {
        {0x0E48u, 0xF713u, 0xF88Au},
        {0x0E49u, 0xF714u, 0xF88Du},
        {0x0E4Au, 0xF715u, 0xF890u},
        {0x0E4Bu, 0xF716u, 0xF893u},
        {0x0E4Cu, 0xF717u, 0xF896u},
        {0x0E31u, 0xF710u, 0xF884u},
        {0x0E34u, 0xF701u, 0xF885u},
        {0x0E35u, 0xF702u, 0xF886u},
        {0x0E36u, 0xF703u, 0xF887u},
        {0x0E37u, 0xF704u, 0xF888u},
        {0x0E47u, 0xF712u, 0xF889u},
        {0x0E4Du, 0xF711u, 0xF899u},
    };
    static constexpr PuaMap kRd[] = {
        {0x0E0Du, 0xF70Fu, 0xF89Au},
        {0x0E10u, 0xF700u, 0xF89Eu},
    };
    const PuaMap* table = nullptr;
    std::size_t count = 0;
    switch (action) {
    case ThaiAction::NOP: return false;
    case ThaiAction::SD:  table = kSd;  count = sizeof(kSd) / sizeof(kSd[0]);   break;
    case ThaiAction::SDL: table = kSdl; count = sizeof(kSdl) / sizeof(kSdl[0]); break;
    case ThaiAction::SL:  table = kSl;  count = sizeof(kSl) / sizeof(kSl[0]);   break;
    case ThaiAction::RD:  table = kRd;  count = sizeof(kRd) / sizeof(kRd[0]);   break;
    }
    for (std::size_t i = 0; i < count; ++i) {
        if (table[i].u == u) {
            win_pua = table[i].win_pua;
            mac_pua = table[i].mac_pua;
            return true;
        }
    }
    return false;
}

bool is_join_control(uint32_t cp) {
    return cp == 0x200Cu || cp == 0x200Du;
}

// Unicode 17.0 / HarfBuzz 15.0.0 (`HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES`)
// grapheme continuation ranges: `General_Category` in `{Mn, Mc, Me}` plus
// `U+200D` (`ZWJ`), `U+FF9E..U+FF9F`, `U+1F3FB..U+1F3FF`, and `U+E0020..U+E007F`.
// `U+200C` (`ZWNJ`) is deliberately excluded so it retains its own cluster.
static constexpr unicode::tables::CpRange kGraphemeContinuationRanges[331] = {
    {0x300u, 0x36Fu}, {0x483u, 0x489u}, {0x591u, 0x5BDu}, {0x5BFu, 0x5BFu}, {0x5C1u, 0x5C2u}, {0x5C4u, 0x5C5u},
    {0x5C7u, 0x5C7u}, {0x610u, 0x61Au}, {0x64Bu, 0x65Fu}, {0x670u, 0x670u}, {0x6D6u, 0x6DCu}, {0x6DFu, 0x6E4u},
    {0x6E7u, 0x6E8u}, {0x6EAu, 0x6EDu}, {0x711u, 0x711u}, {0x730u, 0x74Au}, {0x7A6u, 0x7B0u}, {0x7EBu, 0x7F3u},
    {0x7FDu, 0x7FDu}, {0x816u, 0x819u}, {0x81Bu, 0x823u}, {0x825u, 0x827u}, {0x829u, 0x82Du}, {0x859u, 0x85Bu},
    {0x897u, 0x89Fu}, {0x8CAu, 0x8E1u}, {0x8E3u, 0x903u}, {0x93Au, 0x93Cu}, {0x93Eu, 0x94Fu}, {0x951u, 0x957u},
    {0x962u, 0x963u}, {0x981u, 0x983u}, {0x9BCu, 0x9BCu}, {0x9BEu, 0x9C4u}, {0x9C7u, 0x9C8u}, {0x9CBu, 0x9CDu},
    {0x9D7u, 0x9D7u}, {0x9E2u, 0x9E3u}, {0x9FEu, 0x9FEu}, {0xA01u, 0xA03u}, {0xA3Cu, 0xA3Cu}, {0xA3Eu, 0xA42u},
    {0xA47u, 0xA48u}, {0xA4Bu, 0xA4Du}, {0xA51u, 0xA51u}, {0xA70u, 0xA71u}, {0xA75u, 0xA75u}, {0xA81u, 0xA83u},
    {0xABCu, 0xABCu}, {0xABEu, 0xAC5u}, {0xAC7u, 0xAC9u}, {0xACBu, 0xACDu}, {0xAE2u, 0xAE3u}, {0xAFAu, 0xAFFu},
    {0xB01u, 0xB03u}, {0xB3Cu, 0xB3Cu}, {0xB3Eu, 0xB44u}, {0xB47u, 0xB48u}, {0xB4Bu, 0xB4Du}, {0xB55u, 0xB57u},
    {0xB62u, 0xB63u}, {0xB82u, 0xB82u}, {0xBBEu, 0xBC2u}, {0xBC6u, 0xBC8u}, {0xBCAu, 0xBCDu}, {0xBD7u, 0xBD7u},
    {0xC00u, 0xC04u}, {0xC3Cu, 0xC3Cu}, {0xC3Eu, 0xC44u}, {0xC46u, 0xC48u}, {0xC4Au, 0xC4Du}, {0xC55u, 0xC56u},
    {0xC62u, 0xC63u}, {0xC81u, 0xC83u}, {0xCBCu, 0xCBCu}, {0xCBEu, 0xCC4u}, {0xCC6u, 0xCC8u}, {0xCCAu, 0xCCDu},
    {0xCD5u, 0xCD6u}, {0xCE2u, 0xCE3u}, {0xCF3u, 0xCF3u}, {0xD00u, 0xD03u}, {0xD3Bu, 0xD3Cu}, {0xD3Eu, 0xD44u},
    {0xD46u, 0xD48u}, {0xD4Au, 0xD4Du}, {0xD57u, 0xD57u}, {0xD62u, 0xD63u}, {0xD81u, 0xD83u}, {0xDCAu, 0xDCAu},
    {0xDCFu, 0xDD4u}, {0xDD6u, 0xDD6u}, {0xDD8u, 0xDDFu}, {0xDF2u, 0xDF3u}, {0xE31u, 0xE31u}, {0xE34u, 0xE3Au},
    {0xE47u, 0xE4Eu}, {0xEB1u, 0xEB1u}, {0xEB4u, 0xEBCu}, {0xEC8u, 0xECEu}, {0xF18u, 0xF19u}, {0xF35u, 0xF35u},
    {0xF37u, 0xF37u}, {0xF39u, 0xF39u}, {0xF3Eu, 0xF3Fu}, {0xF71u, 0xF84u}, {0xF86u, 0xF87u}, {0xF8Du, 0xF97u},
    {0xF99u, 0xFBCu}, {0xFC6u, 0xFC6u}, {0x102Bu, 0x103Eu}, {0x1056u, 0x1059u}, {0x105Eu, 0x1060u}, {0x1062u, 0x1064u},
    {0x1067u, 0x106Du}, {0x1071u, 0x1074u}, {0x1082u, 0x108Du}, {0x108Fu, 0x108Fu}, {0x109Au, 0x109Du}, {0x135Du, 0x135Fu},
    {0x1712u, 0x1715u}, {0x1732u, 0x1734u}, {0x1752u, 0x1753u}, {0x1772u, 0x1773u}, {0x17B4u, 0x17D3u}, {0x17DDu, 0x17DDu},
    {0x180Bu, 0x180Du}, {0x180Fu, 0x180Fu}, {0x1885u, 0x1886u}, {0x18A9u, 0x18A9u}, {0x1920u, 0x192Bu}, {0x1930u, 0x193Bu},
    {0x1A17u, 0x1A1Bu}, {0x1A55u, 0x1A5Eu}, {0x1A60u, 0x1A7Cu}, {0x1A7Fu, 0x1A7Fu}, {0x1AB0u, 0x1ADDu}, {0x1AE0u, 0x1AEBu},
    {0x1B00u, 0x1B04u}, {0x1B34u, 0x1B44u}, {0x1B6Bu, 0x1B73u}, {0x1B80u, 0x1B82u}, {0x1BA1u, 0x1BADu}, {0x1BE6u, 0x1BF3u},
    {0x1C24u, 0x1C37u}, {0x1CD0u, 0x1CD2u}, {0x1CD4u, 0x1CE8u}, {0x1CEDu, 0x1CEDu}, {0x1CF4u, 0x1CF4u}, {0x1CF7u, 0x1CF9u},
    {0x1DC0u, 0x1DFFu}, {0x200Du, 0x200Du}, {0x20D0u, 0x20F0u}, {0x2CEFu, 0x2CF1u}, {0x2D7Fu, 0x2D7Fu}, {0x2DE0u, 0x2DFFu},
    {0x302Au, 0x302Fu}, {0x3099u, 0x309Au}, {0xA66Fu, 0xA672u}, {0xA674u, 0xA67Du}, {0xA69Eu, 0xA69Fu}, {0xA6F0u, 0xA6F1u},
    {0xA802u, 0xA802u}, {0xA806u, 0xA806u}, {0xA80Bu, 0xA80Bu}, {0xA823u, 0xA827u}, {0xA82Cu, 0xA82Cu}, {0xA880u, 0xA881u},
    {0xA8B4u, 0xA8C5u}, {0xA8E0u, 0xA8F1u}, {0xA8FFu, 0xA8FFu}, {0xA926u, 0xA92Du}, {0xA947u, 0xA953u}, {0xA980u, 0xA983u},
    {0xA9B3u, 0xA9C0u}, {0xA9E5u, 0xA9E5u}, {0xAA29u, 0xAA36u}, {0xAA43u, 0xAA43u}, {0xAA4Cu, 0xAA4Du}, {0xAA7Bu, 0xAA7Du},
    {0xAAB0u, 0xAAB0u}, {0xAAB2u, 0xAAB4u}, {0xAAB7u, 0xAAB8u}, {0xAABEu, 0xAABFu}, {0xAAC1u, 0xAAC1u}, {0xAAEBu, 0xAAEFu},
    {0xAAF5u, 0xAAF6u}, {0xABE3u, 0xABEAu}, {0xABECu, 0xABEDu}, {0xFB1Eu, 0xFB1Eu}, {0xFE00u, 0xFE0Fu}, {0xFE20u, 0xFE2Fu},
    {0xFF9Eu, 0xFF9Fu}, {0x101FDu, 0x101FDu}, {0x102E0u, 0x102E0u}, {0x10376u, 0x1037Au}, {0x10A01u, 0x10A03u}, {0x10A05u, 0x10A06u},
    {0x10A0Cu, 0x10A0Fu}, {0x10A38u, 0x10A3Au}, {0x10A3Fu, 0x10A3Fu}, {0x10AE5u, 0x10AE6u}, {0x10D24u, 0x10D27u}, {0x10D69u, 0x10D6Du},
    {0x10EABu, 0x10EACu}, {0x10EFAu, 0x10EFFu}, {0x10F46u, 0x10F50u}, {0x10F82u, 0x10F85u}, {0x11000u, 0x11002u}, {0x11038u, 0x11046u},
    {0x11070u, 0x11070u}, {0x11073u, 0x11074u}, {0x1107Fu, 0x11082u}, {0x110B0u, 0x110BAu}, {0x110C2u, 0x110C2u}, {0x11100u, 0x11102u},
    {0x11127u, 0x11134u}, {0x11145u, 0x11146u}, {0x11173u, 0x11173u}, {0x11180u, 0x11182u}, {0x111B3u, 0x111C0u}, {0x111C9u, 0x111CCu},
    {0x111CEu, 0x111CFu}, {0x1122Cu, 0x11237u}, {0x1123Eu, 0x1123Eu}, {0x11241u, 0x11241u}, {0x112DFu, 0x112EAu}, {0x11300u, 0x11303u},
    {0x1133Bu, 0x1133Cu}, {0x1133Eu, 0x11344u}, {0x11347u, 0x11348u}, {0x1134Bu, 0x1134Du}, {0x11357u, 0x11357u}, {0x11362u, 0x11363u},
    {0x11366u, 0x1136Cu}, {0x11370u, 0x11374u}, {0x113B8u, 0x113C0u}, {0x113C2u, 0x113C2u}, {0x113C5u, 0x113C5u}, {0x113C7u, 0x113CAu},
    {0x113CCu, 0x113D0u}, {0x113D2u, 0x113D2u}, {0x113E1u, 0x113E2u}, {0x11435u, 0x11446u}, {0x1145Eu, 0x1145Eu}, {0x114B0u, 0x114C3u},
    {0x115AFu, 0x115B5u}, {0x115B8u, 0x115C0u}, {0x115DCu, 0x115DDu}, {0x11630u, 0x11640u}, {0x116ABu, 0x116B7u}, {0x1171Du, 0x1172Bu},
    {0x1182Cu, 0x1183Au}, {0x11930u, 0x11935u}, {0x11937u, 0x11938u}, {0x1193Bu, 0x1193Eu}, {0x11940u, 0x11940u}, {0x11942u, 0x11943u},
    {0x119D1u, 0x119D7u}, {0x119DAu, 0x119E0u}, {0x119E4u, 0x119E4u}, {0x11A01u, 0x11A0Au}, {0x11A33u, 0x11A39u}, {0x11A3Bu, 0x11A3Eu},
    {0x11A47u, 0x11A47u}, {0x11A51u, 0x11A5Bu}, {0x11A8Au, 0x11A99u}, {0x11B60u, 0x11B67u}, {0x11C2Fu, 0x11C36u}, {0x11C38u, 0x11C3Fu},
    {0x11C92u, 0x11CA7u}, {0x11CA9u, 0x11CB6u}, {0x11D31u, 0x11D36u}, {0x11D3Au, 0x11D3Au}, {0x11D3Cu, 0x11D3Du}, {0x11D3Fu, 0x11D45u},
    {0x11D47u, 0x11D47u}, {0x11D8Au, 0x11D8Eu}, {0x11D90u, 0x11D91u}, {0x11D93u, 0x11D97u}, {0x11EF3u, 0x11EF6u}, {0x11F00u, 0x11F01u},
    {0x11F03u, 0x11F03u}, {0x11F34u, 0x11F3Au}, {0x11F3Eu, 0x11F42u}, {0x11F5Au, 0x11F5Au}, {0x13440u, 0x13440u}, {0x13447u, 0x13455u},
    {0x1611Eu, 0x1612Fu}, {0x16AF0u, 0x16AF4u}, {0x16B30u, 0x16B36u}, {0x16F4Fu, 0x16F4Fu}, {0x16F51u, 0x16F87u}, {0x16F8Fu, 0x16F92u},
    {0x16FE4u, 0x16FE4u}, {0x16FF0u, 0x16FF1u}, {0x1BC9Du, 0x1BC9Eu}, {0x1CF00u, 0x1CF2Du}, {0x1CF30u, 0x1CF46u}, {0x1D165u, 0x1D169u},
    {0x1D16Du, 0x1D172u}, {0x1D17Bu, 0x1D182u}, {0x1D185u, 0x1D18Bu}, {0x1D1AAu, 0x1D1ADu}, {0x1D242u, 0x1D244u}, {0x1DA00u, 0x1DA36u},
    {0x1DA3Bu, 0x1DA6Cu}, {0x1DA75u, 0x1DA75u}, {0x1DA84u, 0x1DA84u}, {0x1DA9Bu, 0x1DA9Fu}, {0x1DAA1u, 0x1DAAFu}, {0x1E000u, 0x1E006u},
    {0x1E008u, 0x1E018u}, {0x1E01Bu, 0x1E021u}, {0x1E023u, 0x1E024u}, {0x1E026u, 0x1E02Au}, {0x1E08Fu, 0x1E08Fu}, {0x1E130u, 0x1E136u},
    {0x1E2AEu, 0x1E2AEu}, {0x1E2ECu, 0x1E2EFu}, {0x1E4ECu, 0x1E4EFu}, {0x1E5EEu, 0x1E5EFu}, {0x1E6E3u, 0x1E6E3u}, {0x1E6E6u, 0x1E6E6u},
    {0x1E6EEu, 0x1E6EFu}, {0x1E6F5u, 0x1E6F5u}, {0x1E8D0u, 0x1E8D6u}, {0x1E944u, 0x1E94Au}, {0x1F3FBu, 0x1F3FFu}, {0xE0020u, 0xE007Fu},
    {0xE0100u, 0xE01EFu},
};

static constexpr unicode::tables::CpRange kExtendedPictographicRanges[156] = {
    {0xA9u, 0xA9u}, {0xAEu, 0xAEu}, {0x203Cu, 0x203Cu}, {0x2049u, 0x2049u}, {0x2122u, 0x2122u}, {0x2139u, 0x2139u},
    {0x2194u, 0x2199u}, {0x21A9u, 0x21AAu}, {0x231Au, 0x231Bu}, {0x2328u, 0x2328u}, {0x23CFu, 0x23CFu}, {0x23E9u, 0x23F3u},
    {0x23F8u, 0x23FAu}, {0x24C2u, 0x24C2u}, {0x25AAu, 0x25ABu}, {0x25B6u, 0x25B6u}, {0x25C0u, 0x25C0u}, {0x25FBu, 0x25FEu},
    {0x2600u, 0x2604u}, {0x260Eu, 0x260Eu}, {0x2611u, 0x2611u}, {0x2614u, 0x2615u}, {0x2618u, 0x2618u}, {0x261Du, 0x261Du},
    {0x2620u, 0x2620u}, {0x2622u, 0x2623u}, {0x2626u, 0x2626u}, {0x262Au, 0x262Au}, {0x262Eu, 0x262Fu}, {0x2638u, 0x263Au},
    {0x2640u, 0x2640u}, {0x2642u, 0x2642u}, {0x2648u, 0x2653u}, {0x265Fu, 0x2660u}, {0x2663u, 0x2663u}, {0x2665u, 0x2666u},
    {0x2668u, 0x2668u}, {0x267Bu, 0x267Bu}, {0x267Eu, 0x267Fu}, {0x2692u, 0x2697u}, {0x2699u, 0x2699u}, {0x269Bu, 0x269Cu},
    {0x26A0u, 0x26A1u}, {0x26A7u, 0x26A7u}, {0x26AAu, 0x26ABu}, {0x26B0u, 0x26B1u}, {0x26BDu, 0x26BEu}, {0x26C4u, 0x26C5u},
    {0x26C8u, 0x26C8u}, {0x26CEu, 0x26CFu}, {0x26D1u, 0x26D1u}, {0x26D3u, 0x26D4u}, {0x26E9u, 0x26EAu}, {0x26F0u, 0x26F5u},
    {0x26F7u, 0x26FAu}, {0x26FDu, 0x26FDu}, {0x2702u, 0x2702u}, {0x2705u, 0x2705u}, {0x2708u, 0x270Du}, {0x270Fu, 0x270Fu},
    {0x2712u, 0x2712u}, {0x2714u, 0x2714u}, {0x2716u, 0x2716u}, {0x271Du, 0x271Du}, {0x2721u, 0x2721u}, {0x2728u, 0x2728u},
    {0x2733u, 0x2734u}, {0x2744u, 0x2744u}, {0x2747u, 0x2747u}, {0x274Cu, 0x274Cu}, {0x274Eu, 0x274Eu}, {0x2753u, 0x2755u},
    {0x2757u, 0x2757u}, {0x2763u, 0x2764u}, {0x2795u, 0x2797u}, {0x27A1u, 0x27A1u}, {0x27B0u, 0x27B0u}, {0x27BFu, 0x27BFu},
    {0x2934u, 0x2935u}, {0x2B05u, 0x2B07u}, {0x2B1Bu, 0x2B1Cu}, {0x2B50u, 0x2B50u}, {0x2B55u, 0x2B55u}, {0x3030u, 0x3030u},
    {0x303Du, 0x303Du}, {0x3297u, 0x3297u}, {0x3299u, 0x3299u}, {0x1F004u, 0x1F004u}, {0x1F02Cu, 0x1F02Fu}, {0x1F094u, 0x1F09Fu},
    {0x1F0AFu, 0x1F0B0u}, {0x1F0C0u, 0x1F0C0u}, {0x1F0CFu, 0x1F0D0u}, {0x1F0F6u, 0x1F0FFu}, {0x1F170u, 0x1F171u}, {0x1F17Eu, 0x1F17Fu},
    {0x1F18Eu, 0x1F18Eu}, {0x1F191u, 0x1F19Au}, {0x1F1AEu, 0x1F1E5u}, {0x1F201u, 0x1F20Fu}, {0x1F21Au, 0x1F21Au}, {0x1F22Fu, 0x1F22Fu},
    {0x1F232u, 0x1F23Au}, {0x1F23Cu, 0x1F23Fu}, {0x1F249u, 0x1F25Fu}, {0x1F266u, 0x1F321u}, {0x1F324u, 0x1F393u}, {0x1F396u, 0x1F397u},
    {0x1F399u, 0x1F39Bu}, {0x1F39Eu, 0x1F3F0u}, {0x1F3F3u, 0x1F3F5u}, {0x1F3F7u, 0x1F3FAu}, {0x1F400u, 0x1F4FDu}, {0x1F4FFu, 0x1F53Du},
    {0x1F549u, 0x1F54Eu}, {0x1F550u, 0x1F567u}, {0x1F56Fu, 0x1F570u}, {0x1F573u, 0x1F57Au}, {0x1F587u, 0x1F587u}, {0x1F58Au, 0x1F58Du},
    {0x1F590u, 0x1F590u}, {0x1F595u, 0x1F596u}, {0x1F5A4u, 0x1F5A5u}, {0x1F5A8u, 0x1F5A8u}, {0x1F5B1u, 0x1F5B2u}, {0x1F5BCu, 0x1F5BCu},
    {0x1F5C2u, 0x1F5C4u}, {0x1F5D1u, 0x1F5D3u}, {0x1F5DCu, 0x1F5DEu}, {0x1F5E1u, 0x1F5E1u}, {0x1F5E3u, 0x1F5E3u}, {0x1F5E8u, 0x1F5E8u},
    {0x1F5EFu, 0x1F5EFu}, {0x1F5F3u, 0x1F5F3u}, {0x1F5FAu, 0x1F64Fu}, {0x1F680u, 0x1F6C5u}, {0x1F6CBu, 0x1F6D2u}, {0x1F6D5u, 0x1F6E5u},
    {0x1F6E9u, 0x1F6E9u}, {0x1F6EBu, 0x1F6F0u}, {0x1F6F3u, 0x1F6FFu}, {0x1F7DAu, 0x1F7FFu}, {0x1F80Cu, 0x1F80Fu}, {0x1F848u, 0x1F84Fu},
    {0x1F85Au, 0x1F85Fu}, {0x1F888u, 0x1F88Fu}, {0x1F8AEu, 0x1F8AFu}, {0x1F8BCu, 0x1F8BFu}, {0x1F8C2u, 0x1F8CFu}, {0x1F8D9u, 0x1F8FFu},
    {0x1F90Cu, 0x1F93Au}, {0x1F93Cu, 0x1F945u}, {0x1F947u, 0x1F9FFu}, {0x1FA58u, 0x1FA5Fu}, {0x1FA6Eu, 0x1FAFFu}, {0x1FC00u, 0x1FFFDu},
};

bool is_grapheme_continuation(uint32_t cp) {
    if (cp < 0x0300u) return false;
    using unicode::tables::CpRange;
    const auto* end = kGraphemeContinuationRanges + std::size(kGraphemeContinuationRanges);
    const auto* r = std::lower_bound(kGraphemeContinuationRanges, end, cp,
        [](const CpRange& range, uint32_t c) { return range.hi < c; });
    return r != end && r->lo <= cp;
}

bool is_extended_pictographic(uint32_t cp) {
    if (cp < 0x00A9u) return false;
    using unicode::tables::CpRange;
    const auto* end = kExtendedPictographicRanges + std::size(kExtendedPictographicRanges);
    const auto* r = std::lower_bound(kExtendedPictographicRanges, end, cp,
        [](const CpRange& range, uint32_t c) { return range.hi < c; });
    return r != end && r->lo <= cp;
}

// HarfBuzz `hb_buffer_t::merge_clusters_impl` (`hb-buffer.cc:417-449`):
// merges `[start, end)` to `min` cluster while extending backward/forward across
// adjacent slots in `[slice_base, vec.size())` that shared the endpoint clusters
// so monotone cluster ordering is preserved across reorders and ligations.
template <typename SlotVec>
void merge_slot_clusters(SlotVec& vec, std::size_t slice_base,
                         std::size_t start, std::size_t end) {
    if (start >= end || end > vec.size() || start < slice_base) return;
    uint32_t cluster = vec[start].cluster;
    for (std::size_t i = start + 1u; i < end; ++i) {
        cluster = std::min(cluster, vec[i].cluster);
    }
    const uint32_t old_start_cluster = vec[start].cluster;
    const uint32_t old_end_cluster = vec[end - 1u].cluster;
    if (cluster != old_end_cluster) {
        while (end < vec.size() && vec[end].cluster == old_end_cluster) {
            ++end;
        }
    }
    if (cluster != old_start_cluster) {
        while (start > slice_base && vec[start - 1u].cluster == old_start_cluster) {
            --start;
        }
    }
    for (std::size_t i = start; i < end; ++i) {
        vec[i].cluster = cluster;
    }
}

bool is_default_ignorable(uint32_t cp) {
    const uint32_t plane = cp >> 16;
    if (plane == 0u) {
        switch (cp >> 8) {
        case 0x00u: return cp == 0x00ADu;
        case 0x03u: return cp == 0x034Fu;
        case 0x06u: return cp == 0x061Cu;
        case 0x17u: return cp >= 0x17B4u && cp <= 0x17B5u;
        case 0x18u: return cp >= 0x180Bu && cp <= 0x180Fu;
        case 0x20u: return (cp >= 0x200Bu && cp <= 0x200Fu) ||
                           (cp >= 0x202Au && cp <= 0x202Eu) ||
                           (cp >= 0x2060u && cp <= 0x206Fu);
        case 0xFEu: return (cp >= 0xFE00u && cp <= 0xFE0Fu) || cp == 0xFEFFu;
        case 0xFFu: return cp >= 0xFFF0u && cp <= 0xFFF8u;
        default: return false;
        }
    }
    if (plane == 1u) return cp >= 0x1D173u && cp <= 0x1D17Au;
    if (plane == 14u) return cp <= 0xE0FFFu;
    return false;
}

uint32_t classify_codepoint_script(uint32_t cp) {
    if ((cp >= 0x0300u && cp <= 0x036Fu) ||
        (cp >= 0x0485u && cp <= 0x0486u) ||
        (cp >= 0x0951u && cp <= 0x0954u) ||
        (cp >= 0x1AB0u && cp <= 0x1AFFu) ||
        (cp >= 0x1DC0u && cp <= 0x1DFFu) ||
        (cp >= 0x20D0u && cp <= 0x20FFu) ||
        (cp >= 0x3099u && cp <= 0x309Au) ||
        (cp >= 0xFE00u && cp <= 0xFE0Fu) ||
        (cp >= 0xFE20u && cp <= 0xFE2Du) ||
        (cp >= 0xE0100u && cp <= 0xE01EFu) ||
        is_join_control(cp)) {
        return kTagInherited;
    }
    if ((cp >= 0x0600u && cp <= 0x06FFu) ||
        (cp >= 0x0750u && cp <= 0x077Fu) ||
        (cp >= 0x0870u && cp <= 0x08FFu) ||
        (cp >= 0xFB50u && cp <= 0xFDFFu) ||
        (cp >= 0xFE70u && cp <= 0xFEFEu) ||
        // Unicode 17 Arabic Extended-C: assigned ranges only. Its block
        // holes stay contextual; the existing digit policy below is unchanged.
        (cp >= 0x10EC2u && cp <= 0x10EC7u) ||
        (cp >= 0x10ED0u && cp <= 0x10ED8u) ||
        (cp >= 0x10EFAu && cp <= 0x10EFFu)) {
        if (is_digit_codepoint(cp)) return kTagCommon;
        return kTagArab;
    }
    // Exact Unicode 17 Script=Hebrew; unassigned block/presentation-form
    // holes are not strong Hebrew. Leave them to the contextual policy.
    if ((cp >= 0x0591u && cp <= 0x05C7u) || (cp >= 0x05D0u && cp <= 0x05EAu) ||
        (cp >= 0x05EFu && cp <= 0x05F4u) || (cp >= 0xFB1Du && cp <= 0xFB36u) ||
        (cp >= 0xFB38u && cp <= 0xFB3Cu) || cp == 0xFB3Eu ||
        (cp >= 0xFB40u && cp <= 0xFB41u) || (cp >= 0xFB43u && cp <= 0xFB44u) ||
        (cp >= 0xFB46u && cp <= 0xFB4Fu)) return kTagHebr;
    // Exact Unicode 17 Script=Syriac includes the Supplement letters;
    // U+070E/074B/074C are unassigned, not strong Syriac. Keep them contextual.
    if ((cp >= 0x0700u && cp <= 0x070Du) || (cp >= 0x070Fu && cp <= 0x074Au) ||
        (cp >= 0x074Du && cp <= 0x074Fu) || (cp >= 0x0860u && cp <= 0x086Au)) return kTagSyrc;
    // Exact Unicode 17 Script=Thaana; U+07B2..07BF are unassigned,
    // not strong Thaana. Keep those values contextual.
    if (cp >= 0x0780u && cp <= 0x07B1u) return kTagThaa;
    // Exact Unicode 17 Script=Nko; U+07FB/07FC are unassigned,
    // not strong N’Ko. Keep those values contextual.
    if ((cp >= 0x07C0u && cp <= 0x07FAu) || (cp >= 0x07FDu && cp <= 0x07FFu)) return kTagNko;
    // Unicode 17 Script=Cyrillic includes phonetic letters, Extended-C/D,
    // and FE2E/FE2F half marks (not Inherited like FE20..FE2D above).
    if ((cp >= 0x0400u && cp <= 0x052Fu) || (cp >= 0x1C80u && cp <= 0x1C8Au) ||
        cp == 0x1D2Bu || cp == 0x1D78u || (cp >= 0x2DE0u && cp <= 0x2DFFu) ||
        (cp >= 0xA640u && cp <= 0xA69Fu) || (cp >= 0xFE2Eu && cp <= 0xFE2Fu) ||
        (cp >= 0x1E030u && cp <= 0x1E06Du) || cp == 0x1E08Fu) {
        return kTagCyrl;
    }
    // Exact Unicode 17 Script=Armenian; unassigned block holes are not
    // strong Armenian. Leave them to the existing contextual policy.
    if ((cp >= 0x0531u && cp <= 0x0556u) || (cp >= 0x0559u && cp <= 0x058Au) ||
        (cp >= 0x058Du && cp <= 0x058Fu) || (cp >= 0xFB13u && cp <= 0xFB17u)) return kTagArmn;
    // Exact Unicode 17 Script=Georgian: U+10FB is Common and the block
    // holes are unassigned, not strong Georgian. Keep those contextual.
    if ((cp >= 0x10A0u && cp <= 0x10C5u) || cp == 0x10C7u || cp == 0x10CDu ||
        (cp >= 0x10D0u && cp <= 0x10FAu) || (cp >= 0x10FCu && cp <= 0x10FFu) ||
        (cp >= 0x1C90u && cp <= 0x1CBAu) || (cp >= 0x1CBDu && cp <= 0x1CBFu) ||
        (cp >= 0x2D00u && cp <= 0x2D25u) || cp == 0x2D27u || cp == 0x2D2Du) {
        return kTagGeor;
    }
    // Unicode 17 Script=Coptic spans its own block and the older letters in
    // the Greek block. Keep a separate script identity from Greek.
    if ((cp >= 0x03E2u && cp <= 0x03EFu) || (cp >= 0x2C80u && cp <= 0x2CF3u) ||
        (cp >= 0x2CF9u && cp <= 0x2CFFu)) return kTagCopt;
    // Exact Unicode 17 Script=Greek: block membership alone includes
    // Common punctuation and unassigned holes. Leave those contextual, and
    // keep Inherited handling above. Phonetic/ancient extensions follow.
    if ((cp >= 0x0370u && cp <= 0x0373u) || (cp >= 0x0375u && cp <= 0x0377u) ||
        (cp >= 0x037Au && cp <= 0x037Du) || cp == 0x037Fu || cp == 0x0384u ||
        cp == 0x0386u || (cp >= 0x0388u && cp <= 0x038Au) || cp == 0x038Cu ||
        (cp >= 0x038Eu && cp <= 0x03A1u) || (cp >= 0x03A3u && cp <= 0x03E1u) ||
        (cp >= 0x03F0u && cp <= 0x03FFu) ||
        (cp >= 0x1F00u && cp <= 0x1F15u) || (cp >= 0x1F18u && cp <= 0x1F1Du) ||
        (cp >= 0x1F20u && cp <= 0x1F45u) || (cp >= 0x1F48u && cp <= 0x1F4Du) ||
        (cp >= 0x1F50u && cp <= 0x1F57u) || cp == 0x1F59u || cp == 0x1F5Bu ||
        cp == 0x1F5Du || (cp >= 0x1F5Fu && cp <= 0x1F7Du) ||
        (cp >= 0x1F80u && cp <= 0x1FB4u) || (cp >= 0x1FB6u && cp <= 0x1FC4u) ||
        (cp >= 0x1FC6u && cp <= 0x1FD3u) || (cp >= 0x1FD6u && cp <= 0x1FDBu) ||
        (cp >= 0x1FDDu && cp <= 0x1FEFu) || (cp >= 0x1FF2u && cp <= 0x1FF4u) ||
        (cp >= 0x1FF6u && cp <= 0x1FFEu) ||
        (cp >= 0x1D26u && cp <= 0x1D2Au) || (cp >= 0x1D5Du && cp <= 0x1D61u) ||
        (cp >= 0x1D66u && cp <= 0x1D6Au) || cp == 0x1DBFu ||
        cp == 0x2126u || cp == 0xAB65u || (cp >= 0x10140u && cp <= 0x1018Eu) ||
        cp == 0x101A0u || (cp >= 0x1D200u && cp <= 0x1D245u)) return kTagGrek;
    if ((cp >= 0x3040u && cp <= 0x30FFu) || (cp >= 0x31F0u && cp <= 0x31FFu) ||
        (cp >= 0xFF66u && cp <= 0xFF9Fu)) {
        return kTagKana;
    }
    if ((cp >= 0x1100u && cp <= 0x11FFu) || (cp >= 0x302Eu && cp <= 0x302Fu) ||
        (cp >= 0x3131u && cp <= 0x318Eu) || (cp >= 0x3200u && cp <= 0x321Eu) ||
        (cp >= 0x3260u && cp <= 0x327Eu) || (cp >= 0xA960u && cp <= 0xA97Cu) ||
        (cp >= 0xAC00u && cp <= 0xD7A3u) || (cp >= 0xD7B0u && cp <= 0xD7C6u) ||
        (cp >= 0xD7CBu && cp <= 0xD7FBu) || (cp >= 0xFFA0u && cp <= 0xFFBEu) ||
        (cp >= 0xFFC2u && cp <= 0xFFC7u) || (cp >= 0xFFCAu && cp <= 0xFFCFu) ||
        (cp >= 0xFFD2u && cp <= 0xFFD7u) || (cp >= 0xFFDAu && cp <= 0xFFDCu)) {
        return kTagHang;
    }
    // Exact Unicode 17 Script=Thai: the baht sign is Common and block
    // holes are unassigned. Neither should force a strong Thai run.
    if ((cp >= 0x0E01u && cp <= 0x0E3Au) || (cp >= 0x0E40u && cp <= 0x0E5Bu)) return kTagThai;
    // Exact Unicode 17 Script=Lao: block holes are unassigned, not
    // strong Lao. Leave those values to the existing contextual policy.
    if ((cp >= 0x0E81u && cp <= 0x0E82u) || cp == 0x0E84u ||
        (cp >= 0x0E86u && cp <= 0x0E8Au) || (cp >= 0x0E8Cu && cp <= 0x0EA3u) ||
        cp == 0x0EA5u || (cp >= 0x0EA7u && cp <= 0x0EBDu) ||
        (cp >= 0x0EC0u && cp <= 0x0EC4u) || cp == 0x0EC6u ||
        (cp >= 0x0EC8u && cp <= 0x0ECEu) || (cp >= 0x0ED0u && cp <= 0x0ED9u) ||
        (cp >= 0x0EDCu && cp <= 0x0EDFu)) return kTagLao;
    // Exact Unicode 17 Script=Devanagari, including both extension blocks.
    // Inherited signs are handled above; shared danda U+0964/0965 are Common.
    // Their supported Dev2 Script_Extensions preference is resolved below.
    if ((cp >= 0x0900u && cp <= 0x0950u) ||
        (cp >= 0x0955u && cp <= 0x0963u) || (cp >= 0x0966u && cp <= 0x097Fu) ||
        (cp >= 0xA8E0u && cp <= 0xA8FFu) ||
        (cp >= 0x11B00u && cp <= 0x11B09u)) return kTagDev2;
    // Exact Unicode 17 Script=Khmer (including U+17B4..U+17B5 vowel inherent
    // signs) and Script=Mongolian (including U+180B..U+180F variation
    // selectors / vowel separator): script runs must split across Latin and
    // other scripts, rather than coalescing through Common/Inherited.
    if ((cp >= 0x1780u && cp <= 0x17DDu) || (cp >= 0x17E0u && cp <= 0x17E9u) ||
        (cp >= 0x17F0u && cp <= 0x17F9u) || (cp >= 0x19E0u && cp <= 0x19FFu)) {
        return kTagKhmr;
    }
    if ((cp >= 0x1800u && cp <= 0x1801u) || cp == 0x1804u ||
        (cp >= 0x1806u && cp <= 0x1819u) || (cp >= 0x1820u && cp <= 0x1878u) ||
        (cp >= 0x1880u && cp <= 0x18AAu) || (cp >= 0x11660u && cp <= 0x1166Cu)) {
        return kTagMong;
    }
    // Unassigned Other_Default_Ignorable_Code_Point Cn ranges: Blink's
    // ScriptRunIterator assigns Script=Unknown (Zzzz), splitting adjacent runs
    // without disturbing unassigned holes inside assigned script blocks.
    if (cp == 0x2065u || (cp >= 0xFFF0u && cp <= 0xFFF8u) ||
        cp == 0xE0000u || (cp >= 0xE0002u && cp <= 0xE001Fu) ||
        (cp >= 0xE0080u && cp <= 0xE00FFu) || (cp >= 0xE01F0u && cp <= 0xE0FFFu)) {
        return kTagZzzz;
    }
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') ||
        cp == 0x00AAu || cp == 0x00BAu ||
        (cp >= 0x00C0u && cp <= 0x00D6u) || (cp >= 0x00D8u && cp <= 0x00F6u) ||
        (cp >= 0x00F8u && cp <= 0x02AFu) || (cp >= 0x1D00u && cp <= 0x1DBFu) ||
        (cp >= 0x1E00u && cp <= 0x1EFFu) || cp == 0x212Au || cp == 0x212Bu ||
        (cp >= 0x2C60u && cp <= 0x2C7Fu) || (cp >= 0xA720u && cp <= 0xA7FFu)) {
        return kTagLatn;
    }
    return kTagCommon;
}

std::vector<uint32_t> itemize_codepoint_scripts(const std::vector<uint32_t>& cps,
                                                uint32_t script_context = 0u,
                                                uint32_t script_context_danda = 0u) {
    const std::size_t n = cps.size();
    std::vector<uint32_t> out(n, kTagLatn);
    if (n == 0) return out;

    for (std::size_t i = 0; i < n; ++i) {
        out[i] = classify_codepoint_script(cps[i]);
    }
    // Attach Inherited (combining marks, ZWJ/ZWNJ, CGJ, variation selectors)
    // to the active strong script, skipping Common spans (spaces, digits,
    // punctuation, U+FFFC) and honoring caller script context before looking
    // forward to the first strong script in this run.
    uint32_t active_strong =
        (script_context != kTagCommon && script_context != kTagInherited &&
         script_context != kTagZzzz) ? script_context : 0u;
    for (std::size_t i = 0; i < n; ++i) {
        if (out[i] == kTagInherited) {
            if (active_strong != 0u) {
                out[i] = active_strong;
            } else {
                std::size_t k = i + 1;
                while (k < n && (out[k] == kTagInherited || out[k] == kTagCommon ||
                                 out[k] == kTagZzzz)) {
                    ++k;
                }
                out[i] = (k < n) ? out[k] : kTagLatn;
            }
        } else if (out[i] != kTagCommon && out[i] != kTagZzzz) {
            active_strong = out[i];
        }
    }
    // Resolve Common spans: spaces/punctuation bounded by identical strong scripts
    // (without digits) merge into that script so multi-word RTL stays a single run.
    std::size_t i = 0;
    while (i < n) {
        if (out[i] != kTagCommon) {
            ++i;
            continue;
        }
        std::size_t j = i;
        bool has_digit = false;
        while (j < n && out[j] == kTagCommon) {
            if (is_digit_codepoint(cps[j])) has_digit = true;
            ++j;
        }
        const uint32_t prev_strong = (i > 0) ? out[i - 1] : 0u;
        const uint32_t next_strong = (j < n) ? out[j] : 0u;
        uint32_t resolved = kTagLatn;
        if (!has_digit && prev_strong != 0u && prev_strong == next_strong &&
            prev_strong != kTagCommon) {
            resolved = prev_strong;
        }
        for (std::size_t k = i; k < j; ++k) {
            // Shared danda have Devanagari in Script_Extensions. Keep that
            // supported plan at either Dev2 boundary, including mixed runs;
            // otherwise they follow Common. This is not general scx resolution.
            const bool danda = cps[k] == 0x0964u || cps[k] == 0x0965u;
            // Layout shapes words one at a time, so a word can hold a danda with
            // no strong script on either side inside the word. The browser
            // shapes the paragraph as one run, where the danda takes the plan
            // the paragraph's neighbours give it: Devanagari at a Devanagari
            // edge, the shared neighbour script otherwise, and the default plan
            // when the paragraph has no strong script at all. The layout
            // resolves that plan from the paragraph's strong endpoints and
            // passes it in (`danda_context_plan`); a caller that passes nothing
            // keeps the legacy no-context plan.
            const bool no_boundary = prev_strong == 0u && next_strong == 0u;
            if (danda) {
                if (prev_strong == kTagDev2 || next_strong == kTagDev2) {
                    out[k] = kTagDev2;
                } else if (no_boundary) {
                    // No strong script on either side inside the run: the plan
                    // the caller's context gives it. The layout resolves the
                    // paragraph's plan and passes it in; a caller that passes
                    // nothing shapes under the default plan, as the browser's
                    // own shaping of a context-free run does.
                    out[k] = script_context_danda != 0u ? script_context_danda : kTagLatn;
                } else {
                    out[k] = resolved;
                }
            } else {
                out[k] = resolved;
            }
        }
        i = j;
    }
    return out;
}

enum class ArabicJoinType : uint8_t {
    NonJoining,  // U
    Right,       // R
    Left,        // L
    Dual,        // D
    Causing,     // C (Tatweel, ZWJ)
    Transparent  // T (combining marks)
};

ArabicJoinType classify_arabic_joining(uint32_t cp) {
    if (is_join_control(cp)) {
        return (cp == 0x200Du) ? ArabicJoinType::Causing : ArabicJoinType::NonJoining;
    }
    if ((cp >= 0x0300u && cp <= 0x036Fu) ||
        (cp >= 0x0610u && cp <= 0x061Au) ||
        cp == 0x061Cu ||
        (cp >= 0x064Bu && cp <= 0x065Fu) ||
        cp == 0x0670u ||
        (cp >= 0x06D6u && cp <= 0x06DCu) ||
        (cp >= 0x06DFu && cp <= 0x06E4u) ||
        (cp >= 0x06E7u && cp <= 0x06E8u) ||
        (cp >= 0x06EAu && cp <= 0x06EDu) ||
        (cp >= 0x07EBu && cp <= 0x07F3u) ||
        cp == 0x07FDu ||
        (cp >= 0x08D3u && cp <= 0x08E1u) ||
        (cp >= 0x08E3u && cp <= 0x08FFu) ||
        (cp >= 0xFE00u && cp <= 0xFE0Fu) ||
        (cp >= 0xFE20u && cp <= 0xFE2Fu) ||
        cp == 0xFEFFu ||
        (cp >= 0xE0100u && cp <= 0xE01EFu)) {
        return ArabicJoinType::Transparent;
    }
    if (cp == 0x0640u || cp == 0x07FAu) return ArabicJoinType::Causing;

    // Arabic U+0620..U+06FF
    if ((cp >= 0x0622u && cp <= 0x0625u) || cp == 0x0627u || cp == 0x0629u ||
        (cp >= 0x062Fu && cp <= 0x0632u) || cp == 0x0648u ||
        (cp >= 0x0671u && cp <= 0x0673u) || (cp >= 0x0675u && cp <= 0x0677u) ||
        (cp >= 0x0688u && cp <= 0x0699u) || cp == 0x06C0u ||
        (cp >= 0x06C3u && cp <= 0x06CBu) || cp == 0x06CDu || cp == 0x06CFu ||
        (cp >= 0x06D2u && cp <= 0x06D3u) || cp == 0x06D5u ||
        (cp >= 0x06EEu && cp <= 0x06EFu)) {
        return ArabicJoinType::Right;
    }
    if (cp == 0x0620u || cp == 0x0626u || cp == 0x0628u ||
        (cp >= 0x062Au && cp <= 0x062Eu) ||
        (cp >= 0x0633u && cp <= 0x063Fu) ||
        (cp >= 0x0641u && cp <= 0x0647u) ||
        (cp >= 0x0649u && cp <= 0x064Au) ||
        (cp >= 0x066Eu && cp <= 0x066Fu) ||
        (cp >= 0x0678u && cp <= 0x0687u) ||
        (cp >= 0x069Au && cp <= 0x06BFu) ||
        (cp >= 0x06C1u && cp <= 0x06C2u) ||
        cp == 0x06CCu || cp == 0x06CEu ||
        (cp >= 0x06D0u && cp <= 0x06D1u) ||
        (cp >= 0x06FAu && cp <= 0x06FCu) || cp == 0x06FFu) {
        return ArabicJoinType::Dual;
    }
    // Arabic Supplement U+0750..U+077F
    if ((cp >= 0x0750u && cp <= 0x0758u) || (cp >= 0x075Cu && cp <= 0x076Au) ||
        (cp >= 0x076Du && cp <= 0x0770u) || cp == 0x0772u ||
        (cp >= 0x0775u && cp <= 0x0777u) || (cp >= 0x077Cu && cp <= 0x077Fu)) {
        return ArabicJoinType::Dual;
    }
    if ((cp >= 0x0759u && cp <= 0x075Bu) || (cp >= 0x076Bu && cp <= 0x076Cu) ||
        cp == 0x0771u || (cp >= 0x0773u && cp <= 0x0774u) ||
        (cp >= 0x0778u && cp <= 0x077Bu)) {
        return ArabicJoinType::Right;
    }
    // Arabic Extended-A U+08A0..U+08CE
    if (cp == 0x08AAu || cp == 0x08ABu || cp == 0x08ACu || cp == 0x08AEu ||
        cp == 0x08B1u || cp == 0x08B2u || cp == 0x08B9u) {
        return ArabicJoinType::Right;
    }
    if (cp >= 0x08A0u && cp <= 0x08CEu) {
        return ArabicJoinType::Dual;
    }
    // N'Ko U+07CA..U+07EA
    if (cp >= 0x07CAu && cp <= 0x07EAu) {
        return ArabicJoinType::Dual;
    }
    return ArabicJoinType::NonJoining;
}

std::vector<uint32_t> compute_arabic_feature_masks(const std::vector<uint32_t>& cps,
                                                   std::size_t start,
                                                   std::size_t end) {
    constexpr uint32_t kMaskGlobal = 1u << 0;
    constexpr uint32_t kMaskIsol   = 1u << 1;
    constexpr uint32_t kMaskInit   = 1u << 2;
    constexpr uint32_t kMaskMedi   = 1u << 3;
    constexpr uint32_t kMaskFina   = 1u << 4;
    constexpr uint32_t kMaskCalt   = 1u << 8;

    const std::size_t len = end - start;
    std::vector<uint32_t> masks(len, kMaskGlobal | kMaskCalt);
    std::vector<ArabicJoinType> jts(len);
    for (std::size_t i = 0; i < len; ++i) {
        jts[i] = classify_arabic_joining(cps[start + i]);
    }
    for (std::size_t i = 0; i < len; ++i) {
        const ArabicJoinType jt = jts[i];
        if (jt == ArabicJoinType::NonJoining || jt == ArabicJoinType::Causing ||
            jt == ArabicJoinType::Transparent) {
            continue;
        }
        int32_t prev = static_cast<int32_t>(i) - 1;
        while (prev >= 0 && jts[static_cast<std::size_t>(prev)] == ArabicJoinType::Transparent) {
            --prev;
        }
        std::size_t next = i + 1;
        while (next < len && jts[next] == ArabicJoinType::Transparent) {
            ++next;
        }
        const bool prev_joins = (prev >= 0) &&
                                (jts[static_cast<std::size_t>(prev)] == ArabicJoinType::Dual ||
                                 jts[static_cast<std::size_t>(prev)] == ArabicJoinType::Left ||
                                 jts[static_cast<std::size_t>(prev)] == ArabicJoinType::Causing);
        const bool next_joins = (next < len) &&
                                (jts[next] == ArabicJoinType::Dual ||
                                 jts[next] == ArabicJoinType::Right ||
                                 jts[next] == ArabicJoinType::Causing);

        uint32_t form = kMaskIsol;
        if (jt == ArabicJoinType::Right) {
            form = prev_joins ? kMaskFina : kMaskIsol;
        } else if (jt == ArabicJoinType::Left) {
            form = next_joins ? kMaskInit : kMaskIsol;
        } else { // Dual
            if (prev_joins && next_joins) form = kMaskMedi;
            else if (prev_joins) form = kMaskFina;
            else if (next_joins) form = kMaskInit;
            else form = kMaskIsol;
        }
        masks[i] |= form;
    }
    return masks;
}

}  // namespace

bool TrueTypeFont::parse_context_subtable(std::size_t sub_off, std::size_t table_end,
                                          bool is_chain, uint16_t expected_type,
                                          OtfContextSubtable& out) const {
    (void)expected_type;
    out = OtfContextSubtable{};
    out.is_chain = is_chain;
    const auto within = [table_end](std::size_t pos, std::size_t need) {
        return pos <= table_end && need <= table_end - pos;
    };
    if (!within(sub_off, 6)) return false;
    const uint16_t fmt = read_u16_be(m_data, sub_off);
    out.format = fmt;

    const auto read_records = [&](std::size_t pos, uint16_t cnt,
                                  std::vector<OtfLookupRecord>& recs) -> bool {
        if (!within(pos, static_cast<std::size_t>(cnt) * 4u)) return false;
        recs.resize(cnt);
        for (uint16_t i = 0; i < cnt; ++i) {
            recs[i].sequence_index = read_u16_be(m_data, pos + 4u * i);
            recs[i].lookup_index = read_u16_be(m_data, pos + 2u + 4u * i);
        }
        return true;
    };

    if (!is_chain) {
        if (fmt == 1) {
            const uint16_t cov_off = read_u16_be(m_data, sub_off + 2);
            const uint16_t set_cnt = read_u16_be(m_data, sub_off + 4);
            if (!parse_coverage(sub_off + cov_off, table_end, out.cov)) return false;
            if (!within(sub_off + 6u, 2u * set_cnt)) return false;
            out.sets.resize(set_cnt);
            for (uint16_t si = 0; si < set_cnt; ++si) {
                const uint16_t rel = read_u16_be(m_data, sub_off + 6u + 2u * si);
                if (rel == 0) continue;
                const std::size_t rset = sub_off + rel;
                if (!within(rset, 2)) continue;
                const uint16_t rcnt = read_u16_be(m_data, rset);
                if (!within(rset + 2u, 2u * rcnt)) continue;
                out.sets[si].reserve(rcnt);
                for (uint16_t ri = 0; ri < rcnt; ++ri) {
                    const std::size_t rpos = rset + read_u16_be(m_data, rset + 2u + 2u * ri);
                    if (!within(rpos, 4)) continue;
                    const uint16_t gcnt = read_u16_be(m_data, rpos);
                    const uint16_t act_cnt = read_u16_be(m_data, rpos + 2);
                    if (gcnt < 1) continue;
                    const std::size_t inp_bytes = static_cast<std::size_t>(gcnt - 1u) * 2u;
                    if (!within(rpos + 4u, inp_bytes)) continue;
                    OtfContextRule rule;
                    rule.input.resize(gcnt - 1u);
                    for (uint16_t k = 0; k + 1 < gcnt; ++k) {
                        rule.input[k] = read_u16_be(m_data, rpos + 4u + 2u * k);
                    }
                    if (!read_records(rpos + 4u + inp_bytes, act_cnt, rule.actions)) continue;
                    out.sets[si].push_back(std::move(rule));
                }
            }
            return true;
        }
        if (fmt == 2) {
            if (!within(sub_off, 8)) return false;
            const uint16_t cov_off = read_u16_be(m_data, sub_off + 2);
            const uint16_t cd_off = read_u16_be(m_data, sub_off + 4);
            const uint16_t set_cnt = read_u16_be(m_data, sub_off + 6);
            if (!parse_coverage(sub_off + cov_off, table_end, out.cov)) return false;
            if (!parse_classdef(sub_off + cd_off, table_end, out.in_cd)) return false;
            if (!within(sub_off + 8u, 2u * set_cnt)) return false;
            out.sets.resize(set_cnt);
            for (uint16_t si = 0; si < set_cnt; ++si) {
                const uint16_t rel = read_u16_be(m_data, sub_off + 8u + 2u * si);
                if (rel == 0) continue;
                const std::size_t rset = sub_off + rel;
                if (!within(rset, 2)) continue;
                const uint16_t rcnt = read_u16_be(m_data, rset);
                if (!within(rset + 2u, 2u * rcnt)) continue;
                out.sets[si].reserve(rcnt);
                for (uint16_t ri = 0; ri < rcnt; ++ri) {
                    const std::size_t rpos = rset + read_u16_be(m_data, rset + 2u + 2u * ri);
                    if (!within(rpos, 4)) continue;
                    const uint16_t gcnt = read_u16_be(m_data, rpos);
                    const uint16_t act_cnt = read_u16_be(m_data, rpos + 2);
                    if (gcnt < 1) continue;
                    const std::size_t inp_bytes = static_cast<std::size_t>(gcnt - 1u) * 2u;
                    if (!within(rpos + 4u, inp_bytes)) continue;
                    OtfContextRule rule;
                    rule.input.resize(gcnt - 1u);
                    for (uint16_t k = 0; k + 1 < gcnt; ++k) {
                        rule.input[k] = read_u16_be(m_data, rpos + 4u + 2u * k);
                    }
                    if (!read_records(rpos + 4u + inp_bytes, act_cnt, rule.actions)) continue;
                    out.sets[si].push_back(std::move(rule));
                }
            }
            return true;
        }
        if (fmt == 3) {
            const uint16_t gcnt = read_u16_be(m_data, sub_off + 2);
            const uint16_t act_cnt = read_u16_be(m_data, sub_off + 4);
            if (gcnt < 1) return false;
            const std::size_t cov_bytes = static_cast<std::size_t>(gcnt) * 2u;
            if (!within(sub_off + 6u, cov_bytes)) return false;
            out.in_covs.resize(gcnt);
            for (uint16_t k = 0; k < gcnt; ++k) {
                const uint16_t rel = read_u16_be(m_data, sub_off + 6u + 2u * k);
                if (!parse_coverage(sub_off + rel, table_end, out.in_covs[k])) return false;
            }
            return read_records(sub_off + 6u + cov_bytes, act_cnt, out.fmt3_actions);
        }
        return false;
    }

    // Chaining Contextual (GSUB Type 6 / GPOS Type 8)
    const auto parse_chain_rule = [&](std::size_t rpos, OtfContextRule& rule) -> bool {
        if (!within(rpos, 2)) return false;
        const uint16_t bcnt = read_u16_be(m_data, rpos);
        std::size_t cur = rpos + 2u;
        if (!within(cur, static_cast<std::size_t>(bcnt) * 2u + 2u)) return false;
        rule.backtrack.resize(bcnt);
        for (uint16_t k = 0; k < bcnt; ++k) {
            rule.backtrack[k] = read_u16_be(m_data, cur + 2u * k);
        }
        cur += static_cast<std::size_t>(bcnt) * 2u;
        const uint16_t icnt = read_u16_be(m_data, cur);
        cur += 2u;
        if (icnt < 1) return false;
        if (!within(cur, static_cast<std::size_t>(icnt - 1u) * 2u + 2u)) return false;
        rule.input.resize(icnt - 1u);
        for (uint16_t k = 0; k + 1 < icnt; ++k) {
            rule.input[k] = read_u16_be(m_data, cur + 2u * k);
        }
        cur += static_cast<std::size_t>(icnt - 1u) * 2u;
        const uint16_t lcnt = read_u16_be(m_data, cur);
        cur += 2u;
        if (!within(cur, static_cast<std::size_t>(lcnt) * 2u + 2u)) return false;
        rule.lookahead.resize(lcnt);
        for (uint16_t k = 0; k < lcnt; ++k) {
            rule.lookahead[k] = read_u16_be(m_data, cur + 2u * k);
        }
        cur += static_cast<std::size_t>(lcnt) * 2u;
        const uint16_t act_cnt = read_u16_be(m_data, cur);
        cur += 2u;
        return read_records(cur, act_cnt, rule.actions);
    };

    if (fmt == 1) {
        const uint16_t cov_off = read_u16_be(m_data, sub_off + 2);
        const uint16_t set_cnt = read_u16_be(m_data, sub_off + 4);
        if (!parse_coverage(sub_off + cov_off, table_end, out.cov)) return false;
        if (!within(sub_off + 6u, 2u * set_cnt)) return false;
        out.sets.resize(set_cnt);
        for (uint16_t si = 0; si < set_cnt; ++si) {
            const uint16_t rel = read_u16_be(m_data, sub_off + 6u + 2u * si);
            if (rel == 0) continue;
            const std::size_t rset = sub_off + rel;
            if (!within(rset, 2)) continue;
            const uint16_t rcnt = read_u16_be(m_data, rset);
            if (!within(rset + 2u, 2u * rcnt)) continue;
            out.sets[si].reserve(rcnt);
            for (uint16_t ri = 0; ri < rcnt; ++ri) {
                const std::size_t rpos = rset + read_u16_be(m_data, rset + 2u + 2u * ri);
                OtfContextRule rule;
                if (parse_chain_rule(rpos, rule)) out.sets[si].push_back(std::move(rule));
            }
        }
        return true;
    }
    if (fmt == 2) {
        if (!within(sub_off, 12)) return false;
        const uint16_t cov_off = read_u16_be(m_data, sub_off + 2);
        const uint16_t bcd_off = read_u16_be(m_data, sub_off + 4);
        const uint16_t icd_off = read_u16_be(m_data, sub_off + 6);
        const uint16_t lcd_off = read_u16_be(m_data, sub_off + 8);
        const uint16_t set_cnt = read_u16_be(m_data, sub_off + 10);
        if (!parse_coverage(sub_off + cov_off, table_end, out.cov)) return false;
        if (bcd_off != 0 && !parse_classdef(sub_off + bcd_off, table_end, out.back_cd)) return false;
        if (icd_off != 0 && !parse_classdef(sub_off + icd_off, table_end, out.in_cd)) return false;
        if (lcd_off != 0 && !parse_classdef(sub_off + lcd_off, table_end, out.look_cd)) return false;
        if (!within(sub_off + 12u, 2u * set_cnt)) return false;
        out.sets.resize(set_cnt);
        for (uint16_t si = 0; si < set_cnt; ++si) {
            const uint16_t rel = read_u16_be(m_data, sub_off + 12u + 2u * si);
            if (rel == 0) continue;
            const std::size_t rset = sub_off + rel;
            if (!within(rset, 2)) continue;
            const uint16_t rcnt = read_u16_be(m_data, rset);
            if (!within(rset + 2u, 2u * rcnt)) continue;
            out.sets[si].reserve(rcnt);
            for (uint16_t ri = 0; ri < rcnt; ++ri) {
                const std::size_t rpos = rset + read_u16_be(m_data, rset + 2u + 2u * ri);
                OtfContextRule rule;
                if (parse_chain_rule(rpos, rule)) out.sets[si].push_back(std::move(rule));
            }
        }
        return true;
    }
    if (fmt == 3) {
        std::size_t cur = sub_off + 2u;
        if (!within(cur, 2)) return false;
        const uint16_t bcnt = read_u16_be(m_data, cur);
        cur += 2u;
        if (!within(cur, static_cast<std::size_t>(bcnt) * 2u + 2u)) return false;
        out.back_covs.resize(bcnt);
        for (uint16_t k = 0; k < bcnt; ++k) {
            if (!parse_coverage(sub_off + read_u16_be(m_data, cur + 2u * k), table_end, out.back_covs[k])) {
                return false;
            }
        }
        cur += static_cast<std::size_t>(bcnt) * 2u;
        const uint16_t icnt = read_u16_be(m_data, cur);
        cur += 2u;
        if (icnt < 1 || !within(cur, static_cast<std::size_t>(icnt) * 2u + 2u)) return false;
        out.in_covs.resize(icnt);
        for (uint16_t k = 0; k < icnt; ++k) {
            if (!parse_coverage(sub_off + read_u16_be(m_data, cur + 2u * k), table_end, out.in_covs[k])) {
                return false;
            }
        }
        cur += static_cast<std::size_t>(icnt) * 2u;
        const uint16_t lcnt = read_u16_be(m_data, cur);
        cur += 2u;
        if (!within(cur, static_cast<std::size_t>(lcnt) * 2u + 2u)) return false;
        out.look_covs.resize(lcnt);
        for (uint16_t k = 0; k < lcnt; ++k) {
            if (!parse_coverage(sub_off + read_u16_be(m_data, cur + 2u * k), table_end, out.look_covs[k])) {
                return false;
            }
        }
        cur += static_cast<std::size_t>(lcnt) * 2u;
        const uint16_t act_cnt = read_u16_be(m_data, cur);
        cur += 2u;
        return read_records(cur, act_cnt, out.fmt3_actions);
    }
    return false;
}

std::vector<uint32_t> ot_language_tags(std::string_view bcp47) {
    // BCP-47 to OpenType language-system tags, longest subtag prefix first.
    //
    // The send-back of 24 December 2026 on #1350 asked for this decision to be
    // cached, and it can be: what follows is a pure function of the tag, the
    // table below being a constant. A page carries one or two languages and
    // shapes a run under each of them over and over, so a repeat is the common
    // case and a memo turns it into a lookup instead of a lower-case copy of
    // the tag and a scan of sixty entries. Per thread, so no lock; capped, so
    // a source naming a new language on every run cannot grow it without bound
    // (past the cap the answers stay the same, only recomputed).
    thread_local std::map<std::string, std::vector<uint32_t>, std::less<>> cache;
    if (const auto hit = cache.find(bcp47); hit != cache.end()) return hit->second;
    // The table is the OpenType/Microsoft registry's common half: the
    // languages whose `LangSys` records real fonts carry (DejaVu's `SRB `/
    // `MKD `/`ROM `/`CAT `/`URD ` family), plus the majors a webfont may
    // name. A language with no entry answers the empty list and the run is
    // shaped under the script's `defaultLangSys`, which is the standard's
    // fallback and what an entryless record means. HarfBuzz's table is an
    // order of magnitude larger (every region and legacy alias); the
    // divergences this table accepts are written down in finding 1350.
    struct Entry { const char* subtag; const uint32_t tags[2]; };
    static constexpr Entry kEntries[] = {
        // Region/script-tagged forms first (longest prefix).
        {"zh-hans", {ot_tag('Z', 'H', 'S', ' '), 0}},
        {"zh-hant", {ot_tag('Z', 'H', 'T', ' '), 0}},
        {"zh-cn", {ot_tag('Z', 'H', 'S', ' '), 0}},
        {"zh-sg", {ot_tag('Z', 'H', 'S', ' '), 0}},
        {"zh-tw", {ot_tag('Z', 'H', 'T', ' '), 0}},
        {"zh-hk", {ot_tag('Z', 'H', 'T', ' '), 0}},
        {"zh-mo", {ot_tag('Z', 'H', 'T', ' '), 0}},
        {"pt-br", {ot_tag('P', 'T', 'B', ' '), 0}},
        {"fr-ca", {ot_tag('F', 'R', 'C', ' '), ot_tag('F', 'R', 'A', ' ')}},
        {"ro-md", {ot_tag('M', 'O', 'L', ' '), ot_tag('R', 'O', 'M', ' ')}},
        {"es-419", {ot_tag('E', 'C', 'P', ' '), ot_tag('E', 'S', 'P', ' ')}},
        // Primary subtags.
        {"am", {ot_tag('E', 'T', 'H', ' '), 0}},
        {"ar", {ot_tag('A', 'R', 'A', ' '), 0}},
        {"as", {ot_tag('A', 'S', 'M', ' '), 0}},
        {"az", {ot_tag('A', 'Z', 'E', ' '), 0}},
        {"be", {ot_tag('B', 'E', 'L', ' '), 0}},
        {"bg", {ot_tag('B', 'G', 'R', ' '), 0}},
        {"bn", {ot_tag('B', 'E', 'N', ' '), 0}},
        {"bo", {ot_tag('T', 'I', 'B', ' '), 0}},
        {"ca", {ot_tag('C', 'A', 'T', ' '), 0}},
        {"chr", {ot_tag('C', 'H', 'R', ' '), 0}},
        {"cs", {ot_tag('C', 'S', 'Y', ' '), 0}},
        {"cy", {ot_tag('W', 'E', 'L', ' '), 0}},
        {"da", {ot_tag('D', 'K', 'D', ' '), 0}},
        {"de", {ot_tag('D', 'E', 'U', ' '), 0}},
        {"el", {ot_tag('E', 'L', 'L', ' '), 0}},
        {"en", {ot_tag('E', 'N', 'G', ' '), 0}},
        {"es", {ot_tag('E', 'S', 'P', ' '), 0}},
        {"et", {ot_tag('E', 'T', 'I', ' '), 0}},
        {"eu", {ot_tag('E', 'U', 'Q', ' '), 0}},
        {"fa", {ot_tag('F', 'A', 'R', ' '), 0}},
        {"fi", {ot_tag('F', 'I', 'N', ' '), 0}},
        {"fr", {ot_tag('F', 'R', 'A', ' '), 0}},
        {"ga", {ot_tag('I', 'R', 'I', ' '), 0}},
        {"gl", {ot_tag('G', 'A', 'L', ' '), 0}},
        {"gu", {ot_tag('G', 'U', 'J', ' '), 0}},
        {"he", {ot_tag('I', 'W', 'R', ' '), 0}},
        {"hi", {ot_tag('H', 'I', 'N', ' '), 0}},
        {"hr", {ot_tag('H', 'R', 'V', ' '), 0}},
        {"hu", {ot_tag('H', 'U', 'N', ' '), 0}},
        {"hy", {ot_tag('H', 'Y', 'E', ' '), 0}},
        {"id", {ot_tag('I', 'N', 'D', ' '), 0}},
        {"is", {ot_tag('I', 'S', 'L', ' '), 0}},
        {"it", {ot_tag('I', 'T', 'A', ' '), 0}},
        {"ja", {ot_tag('J', 'A', 'N', ' '), 0}},
        {"ka", {ot_tag('K', 'A', 'T', ' '), 0}},
        {"kk", {ot_tag('K', 'A', 'Z', ' '), 0}},
        {"km", {ot_tag('K', 'H', 'M', ' '), 0}},
        {"kn", {ot_tag('K', 'A', 'N', ' '), 0}},
        {"ko", {ot_tag('K', 'O', 'R', ' '), 0}},
        {"ku", {ot_tag('K', 'U', 'R', ' '), 0}},
        {"lo", {ot_tag('L', 'A', 'O', ' '), 0}},
        {"lt", {ot_tag('L', 'T', 'H', ' '), 0}},
        {"lv", {ot_tag('L', 'V', 'I', ' '), 0}},
        {"mk", {ot_tag('M', 'K', 'D', ' '), 0}},
        {"ml", {ot_tag('M', 'M', 'L', ' '), 0}},
        {"mn", {ot_tag('M', 'N', 'G', ' '), 0}},
        {"mo", {ot_tag('M', 'O', 'L', ' '), ot_tag('R', 'O', 'M', ' ')}},
        {"mr", {ot_tag('M', 'A', 'R', ' '), 0}},
        {"ms", {ot_tag('M', 'L', 'Y', ' '), 0}},
        {"my", {ot_tag('B', 'R', 'M', ' '), 0}},
        {"nb", {ot_tag('N', 'O', 'R', ' '), 0}},
        {"ne", {ot_tag('N', 'E', 'P', ' '), 0}},
        {"nl", {ot_tag('N', 'L', 'D', ' '), 0}},
        {"nn", {ot_tag('N', 'O', 'R', ' '), 0}},
        {"no", {ot_tag('N', 'O', 'R', ' '), 0}},
        {"or", {ot_tag('O', 'R', 'I', ' '), 0}},
        {"pa", {ot_tag('P', 'A', 'N', ' '), 0}},
        {"pl", {ot_tag('P', 'L', 'K', ' '), 0}},
        {"pt", {ot_tag('P', 'T', 'G', ' '), 0}},
        {"ro", {ot_tag('R', 'O', 'M', ' '), 0}},
        {"ru", {ot_tag('R', 'U', 'S', ' '), 0}},
        {"sa", {ot_tag('S', 'A', 'N', ' '), 0}},
        {"sd", {ot_tag('S', 'N', 'D', ' '), 0}},
        {"si", {ot_tag('S', 'N', 'H', ' '), 0}},
        {"sk", {ot_tag('S', 'K', 'Y', ' '), ot_tag('S', 'K', 'S', ' ')}},
        {"sl", {ot_tag('S', 'L', 'V', ' '), 0}},
        {"sq", {ot_tag('S', 'Q', 'I', ' '), 0}},
        {"sr", {ot_tag('S', 'R', 'B', ' '), 0}},
        {"sv", {ot_tag('S', 'V', 'D', ' '), 0}},
        {"sw", {ot_tag('S', 'W', 'K', ' '), 0}},
        {"ta", {ot_tag('T', 'A', 'M', ' '), 0}},
        {"te", {ot_tag('T', 'E', 'L', ' '), 0}},
        {"th", {ot_tag('T', 'H', 'A', ' '), 0}},
        {"tl", {ot_tag('T', 'G', 'L', ' '), 0}},
        {"tr", {ot_tag('T', 'R', 'K', ' '), 0}},
        {"ug", {ot_tag('U', 'I', 'G', ' '), 0}},
        {"uk", {ot_tag('U', 'K', 'R', ' '), 0}},
        {"ur", {ot_tag('U', 'R', 'D', ' '), 0}},
        {"vi", {ot_tag('V', 'I', 'T', ' '), 0}},
        {"zh", {ot_tag('Z', 'H', 'S', ' '), 0}},
    };

    std::string lowered;
    lowered.reserve(bcp47.size());
    for (char c : bcp47) {
        if (c == '_') c = '-';  // the HTML attribute may be written either way
        lowered.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c);
    }
    std::vector<uint32_t> out;
    // Longest-prefix: try the whole subtag chain (`zh-hans`, `zh-hant-u-nu-…`
    // still answers on `zh-hans`), then the primary subtag alone.
    for (std::size_t cut = lowered.size(); cut > 0 && out.empty();) {
        const std::string_view prefix(lowered.data(), cut);
        for (const Entry& e : kEntries) {
            if (prefix == e.subtag) {
                for (uint32_t tag : e.tags) {
                    if (tag != 0) out.push_back(tag);
                }
                break;
            }
        }
        // Step back over the last `-`-delimited subtag.
        if (out.empty()) {
            const std::size_t dash = lowered.rfind('-', cut - 1);
            cut = (dash == std::string::npos) ? 0 : dash;
        }
    }
    if (cache.size() < 64) cache.emplace(bcp47, out);
    return out;
}

bool TrueTypeFont::load_ligatures(uint32_t gsub_offset, uint32_t gsub_length) {
    m_ligature_sets.clear();
    m_has_contextual_gsub = false;
    m_gsub_singles.clear();
    m_gsub_multiples.clear();
    m_gsub_alternates.clear();
    m_gsub_ligatures.clear();
    m_gsub_contexts.clear();
    m_gsub_lookups.clear();
    m_gsub_scripts.clear();

    const std::size_t table_end = static_cast<std::size_t>(gsub_offset) + gsub_length;
    if (gsub_length < 10 || table_end > m_data.size()) return false;
    const uint32_t version = read_u32_be(m_data, gsub_offset);
    if (version != 0x00010000u && version != 0x00010001u) return false;

    const auto within = [table_end](std::size_t pos, std::size_t need) {
        return pos <= table_end && need <= table_end - pos;
    };
    const uint32_t script_list = gsub_offset + read_u16_be(m_data, gsub_offset + 4);
    const uint32_t feature_list = gsub_offset + read_u16_be(m_data, gsub_offset + 6);
    const uint32_t lookup_list = gsub_offset + read_u16_be(m_data, gsub_offset + 8);
    if (!within(script_list, 2) || !within(feature_list, 2) || !within(lookup_list, 2)) return false;

    // 1. Parse all GSUB lookups (Types 1..7) indexed by LookupList index so
    //    nested contextual lookup records resolve directly.
    const uint16_t lookup_count = read_u16_be(m_data, lookup_list);
    if (!within(lookup_list + 2u, 2u * lookup_count)) return false;
    m_gsub_lookups.resize(lookup_count);

    for (uint16_t li = 0; li < lookup_count; ++li) {
        const std::size_t lpos = lookup_list + read_u16_be(m_data, lookup_list + 2u + 2u * li);
        if (!within(lpos, 6)) continue;
        const uint16_t raw_type = read_u16_be(m_data, lpos);
        const uint16_t flag = read_u16_be(m_data, lpos + 2);
        const uint16_t sub_count = read_u16_be(m_data, lpos + 4);
        if (!within(lpos + 6u, 2u * sub_count)) continue;

        uint16_t mark_filtering_set = 0;
        if ((flag & 0x0010u) != 0) {
            if (!within(lpos + 6u + 2u * sub_count, 2)) continue;
            mark_filtering_set = read_u16_be(m_data, lpos + 6u + 2u * sub_count);
        }

        GsubLookup& lk = m_gsub_lookups[li];
        lk.flag = flag;
        lk.mark_filtering_set = mark_filtering_set;

        for (uint16_t s = 0; s < sub_count; ++s) {
            std::size_t sub = lpos + read_u16_be(m_data, lpos + 6u + 2u * s);
            uint16_t ltype = raw_type;
            if (ltype == 7) { // ExtensionSubst
                if (!within(sub, 8) || read_u16_be(m_data, sub) != 1) continue;
                ltype = read_u16_be(m_data, sub + 2);
                const uint32_t ext_rel = read_u32_be(m_data, sub + 4);
                if (ext_rel > table_end - sub) continue;
                sub += ext_rel;
            }
            if (!within(sub, 4)) continue;
            if (lk.type == 0) lk.type = ltype;

            if (ltype == 1) { // SingleSubst
                const uint16_t fmt = read_u16_be(m_data, sub);
                if (!within(sub, 6)) continue;
                GsubSingleSubtable st;
                st.format = fmt;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.cov)) continue;
                if (fmt == 1) {
                    st.delta = read_i16_be(m_data, sub + 4);
                    const uint32_t idx = static_cast<uint32_t>(m_gsub_singles.size());
                    m_gsub_singles.push_back(std::move(st));
                    lk.subtables.push_back({GsubSubRef::Kind::Single, idx});
                } else if (fmt == 2) {
                    const uint16_t gcnt = read_u16_be(m_data, sub + 4);
                    if (!within(sub + 6u, 2u * gcnt)) continue;
                    st.substitutes.resize(gcnt);
                    for (uint16_t k = 0; k < gcnt; ++k) {
                        st.substitutes[k] = read_u16_be(m_data, sub + 6u + 2u * k);
                    }
                    const uint32_t idx = static_cast<uint32_t>(m_gsub_singles.size());
                    m_gsub_singles.push_back(std::move(st));
                    lk.subtables.push_back({GsubSubRef::Kind::Single, idx});
                }
            } else if (ltype == 2) { // MultipleSubst
                if (read_u16_be(m_data, sub) != 1 || !within(sub, 6)) continue;
                GsubMultipleSubtable st;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.cov)) continue;
                const uint16_t scnt = read_u16_be(m_data, sub + 4);
                if (!within(sub + 6u, 2u * scnt)) continue;
                st.sequences.resize(scnt);
                for (uint16_t k = 0; k < scnt; ++k) {
                    const std::size_t seq_pos = sub + read_u16_be(m_data, sub + 6u + 2u * k);
                    if (!within(seq_pos, 2)) continue;
                    const uint16_t gc = read_u16_be(m_data, seq_pos);
                    if (gc > 64 || !within(seq_pos + 2u, 2u * gc)) continue;
                    st.sequences[k].resize(gc);
                    for (uint16_t j = 0; j < gc; ++j) {
                        st.sequences[k][j] = read_u16_be(m_data, seq_pos + 2u + 2u * j);
                    }
                }
                const uint32_t idx = static_cast<uint32_t>(m_gsub_multiples.size());
                m_gsub_multiples.push_back(std::move(st));
                lk.subtables.push_back({GsubSubRef::Kind::Multiple, idx});
            } else if (ltype == 3) { // AlternateSubst
                if (read_u16_be(m_data, sub) != 1 || !within(sub, 6)) continue;
                GsubAlternateSubtable st;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.cov)) continue;
                const uint16_t acnt = read_u16_be(m_data, sub + 4);
                if (!within(sub + 6u, 2u * acnt)) continue;
                st.alternates.resize(acnt);
                for (uint16_t k = 0; k < acnt; ++k) {
                    const std::size_t aset = sub + read_u16_be(m_data, sub + 6u + 2u * k);
                    if (!within(aset, 2)) continue;
                    const uint16_t gc = read_u16_be(m_data, aset);
                    if (!within(aset + 2u, 2u * gc)) continue;
                    st.alternates[k].resize(gc);
                    for (uint16_t j = 0; j < gc; ++j) {
                        st.alternates[k][j] = read_u16_be(m_data, aset + 2u + 2u * j);
                    }
                }
                const uint32_t idx = static_cast<uint32_t>(m_gsub_alternates.size());
                m_gsub_alternates.push_back(std::move(st));
                lk.subtables.push_back({GsubSubRef::Kind::Alternate, idx});
            } else if (ltype == 4) { // LigatureSubst
                if (read_u16_be(m_data, sub) != 1 || !within(sub, 6)) continue;
                GsubLigatureSubtable st;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.cov)) continue;
                const uint16_t set_count = read_u16_be(m_data, sub + 4);
                if (!within(sub + 6u, 2u * set_count)) continue;
                st.sets.resize(set_count);
                const bool ignore_marks = (flag & 0x0008u) != 0;
                for (uint16_t si = 0; si < set_count; ++si) {
                    const std::size_t set_pos = sub + read_u16_be(m_data, sub + 6u + 2u * si);
                    if (!within(set_pos, 2)) continue;
                    const uint16_t lcnt = read_u16_be(m_data, set_pos);
                    if (!within(set_pos + 2u, 2u * lcnt)) continue;
                    auto& ligs = st.sets[si];
                    ligs.reserve(lcnt);
                    for (uint16_t l = 0; l < lcnt; ++l) {
                        const std::size_t lpos2 = set_pos + read_u16_be(m_data, set_pos + 2u + 2u * l);
                        if (!within(lpos2, 4)) continue;
                        const uint16_t produced = read_u16_be(m_data, lpos2);
                        const uint16_t comps = read_u16_be(m_data, lpos2 + 2);
                        if (comps < 2 || comps > 32) continue;
                        if (!within(lpos2 + 4u, 2u * (comps - 1u))) continue;
                        Ligature lig;
                        lig.glyph = produced;
                        lig.ignore_marks = ignore_marks;
                        lig.rest.reserve(comps - 1u);
                        for (uint16_t c = 1; c < comps; ++c) {
                            lig.rest.push_back(read_u16_be(m_data, lpos2 + 2u + 2u * c));
                        }
                        ligs.push_back(std::move(lig));
                    }
                    std::stable_sort(ligs.begin(), ligs.end(),
                                     [](const Ligature& a, const Ligature& b) {
                                         return a.rest.size() > b.rest.size();
                                     });
                }
                const uint32_t idx = static_cast<uint32_t>(m_gsub_ligatures.size());
                m_gsub_ligatures.push_back(std::move(st));
                lk.subtables.push_back({GsubSubRef::Kind::Ligature, idx});
            } else if (ltype == 5 || ltype == 6) {
                OtfContextSubtable ctx;
                if (parse_context_subtable(sub, table_end, ltype == 6, ltype, ctx)) {
                    const uint32_t idx = static_cast<uint32_t>(m_gsub_contexts.size());
                    m_gsub_contexts.push_back(std::move(ctx));
                    lk.subtables.push_back({GsubSubRef::Kind::Context, idx});
                    m_has_contextual_gsub = true;
                }
            }
        }
    }

    // 2. Collect per-script active GSUB feature plans.
    const uint16_t script_count = read_u16_be(m_data, script_list);
    const uint16_t total_features = read_u16_be(m_data, feature_list);
    std::vector<uint16_t> latn_liga_lookups;
    std::vector<uint16_t> dflt_liga_lookups;

    for (uint16_t si = 0; si < script_count; ++si) {
        const std::size_t rec = script_list + 2u + 6u * si;
        if (!within(rec, 6)) break;
        const uint32_t stag = read_u32_be(m_data, rec);
        const std::size_t spos = script_list + read_u16_be(m_data, rec + 4);
        if (!within(spos, 4)) continue;
        // Phase 1350: an absent `defaultLangSys` is NO feature set. It is
        // not the first named record — the old fallback promoted one
        // language's lookups to every language's. Named records below still
        // give their own language its lookups; a language with no record
        // shapes with none, which is what HarfBuzz answers.
        const uint16_t ls_off = read_u16_be(m_data, spos);
        if (ls_off != 0 && !within(spos + ls_off, 6)) continue;
        const std::size_t lang_sys = spos + ls_off;
        // `defaultLangSys`'s map is the plan's `lookups`; each named record
        // becomes a `langs` entry a run's language selects. The legacy
        // `m_ligature_sets` feed stays on the default pass.
        std::map<uint16_t, uint32_t> active;
        std::map<uint16_t, uint32_t> early_lookups;
        std::map<uint16_t, uint32_t> rlig_lookups;
        bool default_langsys_pass = true;
        const auto add_feat = [&](uint16_t fi, bool is_required) {
            if (fi >= total_features) return;
            const std::size_t frec = feature_list + 2u + 6u * fi;
            if (!within(frec, 6)) return;
            const uint32_t ftag = read_u32_be(m_data, frec);
            uint32_t fmask = kGsubFeatNone;
            if (is_required) fmask |= kGsubFeatGlobal;
            if (ftag == ot_tag('c', 'c', 'm', 'p') ||
                ftag == ot_tag('l', 'o', 'c', 'l') ||
                ftag == ot_tag('r', 'l', 'i', 'g') ||
                ftag == ot_tag('r', 'c', 'l', 't')) {
                fmask |= kGsubFeatGlobal;
            } else if (ftag == ot_tag('l', 'i', 'g', 'a')) {
                fmask |= kGsubFeatLiga;
            } else if (ftag == ot_tag('c', 'l', 'i', 'g')) {
                fmask |= kGsubFeatClig;
            } else if (ftag == ot_tag('c', 'a', 'l', 't')) {
                fmask |= kGsubFeatCalt;
            } else if (ftag == ot_tag('d', 'l', 'i', 'g')) {
                fmask |= kGsubFeatDlig;
            } else if (ftag == ot_tag('h', 'l', 'i', 'g')) {
                fmask |= kGsubFeatHlig;
            } else if (ftag == ot_tag('s', 'm', 'c', 'p')) {
                // CSS Fonts 4 §6.2's caps features. None of them is required,
                // so each is on only where `font-variant-caps` asked for it.
                fmask |= kGsubFeatSmcp;
            } else if (ftag == ot_tag('c', '2', 's', 'c')) {
                fmask |= kGsubFeatC2sc;
            } else if (ftag == ot_tag('p', 'c', 'a', 'p')) {
                fmask |= kGsubFeatPcap;
            } else if (ftag == ot_tag('c', '2', 'p', 'c')) {
                fmask |= kGsubFeatC2pc;
            } else if (ftag == ot_tag('u', 'n', 'i', 'c')) {
                fmask |= kGsubFeatUnic;
            } else if (ftag == ot_tag('t', 'i', 't', 'l')) {
                fmask |= kGsubFeatTitl;
            } else if (ftag == ot_tag('l', 'j', 'm', 'o')) {
                fmask |= kGsubFeatLjmo;
            } else if (ftag == ot_tag('v', 'j', 'm', 'o')) {
                fmask |= kGsubFeatVjmo;
            } else if (ftag == ot_tag('t', 'j', 'm', 'o')) {
                fmask |= kGsubFeatTjmo;
            } else if (ftag == ot_tag('i', 's', 'o', 'l')) {
                fmask |= kGsubFeatIsol;
            } else if (ftag == ot_tag('i', 'n', 'i', 't')) {
                fmask |= kGsubFeatInit;
            } else if (ftag == ot_tag('m', 'e', 'd', 'i')) {
                fmask |= kGsubFeatMedi;
            } else if (ftag == ot_tag('f', 'i', 'n', 'a')) {
                fmask |= kGsubFeatFina;
            }
            if (fmask == kGsubFeatNone) return;

            const std::size_t fpos = feature_list + read_u16_be(m_data, frec + 4);
            if (!within(fpos, 4)) return;
            const uint16_t lcnt = read_u16_be(m_data, fpos + 2);
            for (uint16_t k = 0; k < lcnt; ++k) {
                if (!within(fpos + 4u + 2u * k, 2)) break;
                const uint16_t li = read_u16_be(m_data, fpos + 4u + 2u * k);
                if (li >= lookup_count) continue;
                active[li] |= fmask;
                if (ftag == ot_tag('r', 'l', 'i', 'g')) rlig_lookups[li] |= fmask;
                else early_lookups[li] |= fmask;
                if (default_langsys_pass &&
                    (ftag == ot_tag('l', 'i', 'g', 'a') || ftag == ot_tag('r', 'l', 'i', 'g'))) {
                    if (stag == kTagLatn) latn_liga_lookups.push_back(li);
                    else if (stag == kTagDflt) dflt_liga_lookups.push_back(li);
                }
            }
        };

        const auto collect = [&](std::size_t ls_pos) {
            active.clear();
            early_lookups.clear();
            rlig_lookups.clear();
            const uint16_t req = read_u16_be(m_data, ls_pos + 2);
            if (req != 0xFFFFu) add_feat(req, true);
            const uint16_t fc = read_u16_be(m_data, ls_pos + 4);
            for (uint16_t i = 0; i < fc; ++i) {
                if (!within(ls_pos + 6u + 2u * i, 2)) break;
                add_feat(read_u16_be(m_data, ls_pos + 6u + 2u * i), false);
            }
        };
        const auto deferred_lookups = [&]() {
            std::vector<uint16_t> out;
            for (const auto& [li, mask] : rlig_lookups) {
                (void)mask;
                if (!early_lookups.count(li)) out.push_back(li);
            }
            return out;
        };
        if (ls_off != 0) collect(lang_sys);

        GsubScriptPlan plan;
        plan.post_reorder_lookups = deferred_lookups();
        plan.script_tag = stag;
        plan.lookups.assign(active.begin(), active.end());

        // Every named `LangSys` record gets its own resolved map.
        default_langsys_pass = false;
        const uint16_t ls_rec_count = read_u16_be(m_data, spos + 2);
        for (uint16_t l = 0; l < ls_rec_count; ++l) {
            const std::size_t lrec = spos + 4u + 6u * l;
            if (!within(lrec, 6)) break;
            const uint32_t ltag = read_u32_be(m_data, lrec);
            const uint16_t loff = read_u16_be(m_data, lrec + 4);
            if (loff == 0 || !within(spos + loff, 6)) continue;
            collect(spos + loff);
            if (!active.empty()) {
                GsubScriptPlan::LangLookups lang;
                lang.lang_tag = ltag;
                lang.lookups.assign(active.begin(), active.end());
                lang.post_reorder_lookups = deferred_lookups();
                plan.langs.push_back(std::move(lang));
            }
        }

        if (!plan.lookups.empty() || !plan.langs.empty()) {
            m_gsub_scripts.push_back(std::move(plan));
        }
    }

    // 3. Populate `m_ligature_sets` for `latn` (or `DFLT`) `liga`/`rlig` so
    //    `has_ligatures()` and `apply_ligatures()` remain identical to callers.
    const std::vector<uint16_t>& liga_lks =
        !latn_liga_lookups.empty() ? latn_liga_lookups : dflt_liga_lookups;
    if (!liga_lks.empty()) {
        std::map<uint16_t, std::vector<Ligature>> by_first;
        for (uint16_t li : liga_lks) {
            if (li >= m_gsub_lookups.size()) continue;
            const GsubLookup& lk = m_gsub_lookups[li];
            if (lk.type != 4) continue;
            for (const GsubSubRef& ref : lk.subtables) {
                if (ref.kind != GsubSubRef::Kind::Ligature) continue;
                const auto& st = m_gsub_ligatures[ref.index];
                if (st.cov.format == 1) {
                    for (std::size_t idx = 0; idx < st.cov.glyphs.size() && idx < st.sets.size(); ++idx) {
                        auto& dst = by_first[st.cov.glyphs[idx]];
                        dst.insert(dst.end(), st.sets[idx].begin(), st.sets[idx].end());
                    }
                } else if (st.cov.format == 2) {
                    for (const auto& r : st.cov.ranges) {
                        for (uint32_t g = r.start; g <= r.end; ++g) {
                            const std::size_t idx = r.start_index + (g - r.start);
                            if (idx < st.sets.size()) {
                                auto& dst = by_first[static_cast<uint16_t>(g)];
                                dst.insert(dst.end(), st.sets[idx].begin(), st.sets[idx].end());
                            }
                        }
                    }
                }
            }
        }
        m_ligature_sets.reserve(by_first.size());
        for (auto& [first_glyph, ligatures] : by_first) {
            LigatureSet set;
            set.first = first_glyph;
            std::stable_sort(ligatures.begin(), ligatures.end(),
                             [](const Ligature& a, const Ligature& b) {
                                 return a.rest.size() > b.rest.size();
                             });
            set.ligatures = std::move(ligatures);
            m_ligature_sets.push_back(std::move(set));
        }
        std::sort(m_ligature_sets.begin(), m_ligature_sets.end(),
                  [](const LigatureSet& a, const LigatureSet& b) { return a.first < b.first; });
    }
    return !m_gsub_lookups.empty();
}

void TrueTypeFont::apply_ligatures(std::vector<uint16_t>& glyphs) const {
    if (m_ligature_sets.empty() || glyphs.size() < 2) return;
    std::vector<uint16_t> out;
    out.reserve(glyphs.size());
    std::size_t i = 0;
    while (i < glyphs.size()) {
        std::size_t lo = 0, hi = m_ligature_sets.size();
        while (lo < hi) {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (m_ligature_sets[mid].first < glyphs[i]) lo = mid + 1;
            else hi = mid;
        }
        bool matched = false;
        if (lo < m_ligature_sets.size() && m_ligature_sets[lo].first == glyphs[i]) {
            for (const Ligature& lig : m_ligature_sets[lo].ligatures) {
                if (i + 1u + lig.rest.size() > glyphs.size()) continue;
                bool same = true;
                for (std::size_t k = 0; k < lig.rest.size(); ++k) {
                    if (glyphs[i + 1u + k] != lig.rest[k]) {
                        same = false;
                        break;
                    }
                }
                if (same) {
                    out.push_back(lig.glyph);
                    i += 1u + lig.rest.size();
                    matched = true;
                    break;
                }
            }
        }
        if (!matched) {
            out.push_back(glyphs[i]);
            ++i;
        }
    }
    glyphs.swap(out);
}

int TrueTypeFont::OtfCoverage::index(uint16_t glyph) const {
    if (format == 1) {
        if (sorted) {
            auto it = std::lower_bound(glyphs.begin(), glyphs.end(), glyph);
            if (it != glyphs.end() && *it == glyph) {
                return static_cast<int>(it - glyphs.begin());
            }
            return -1;
        }
        for (std::size_t i = 0; i < glyphs.size(); ++i) {
            if (glyphs[i] == glyph) return static_cast<int>(i);
        }
        return -1;
    }
    if (format == 2) {
        if (sorted) {
            std::size_t lo = 0, hi = ranges.size();
            while (lo < hi) {
                const std::size_t mid = lo + (hi - lo) / 2;
                if (ranges[mid].start <= glyph) lo = mid + 1;
                else hi = mid;
            }
            if (lo > 0) {
                const Range& r = ranges[lo - 1];
                if (glyph >= r.start && glyph <= r.end) {
                    return static_cast<int>(r.start_index + (glyph - r.start));
                }
            }
            return -1;
        }
        for (const Range& r : ranges) {
            if (glyph >= r.start && glyph <= r.end) {
                return static_cast<int>(r.start_index + (glyph - r.start));
            }
        }
    }
    return -1;
}

uint16_t TrueTypeFont::OtfClassDef::class_of(uint16_t glyph) const {
    if (format == 1) {
        if (glyph < start_glyph) return 0;
        const std::size_t idx = static_cast<std::size_t>(glyph - start_glyph);
        return idx < classes.size() ? classes[idx] : 0;
    }
    if (format == 2) {
        if (sorted) {
            std::size_t lo = 0, hi = ranges.size();
            while (lo < hi) {
                const std::size_t mid = lo + (hi - lo) / 2;
                if (ranges[mid].start <= glyph) lo = mid + 1;
                else hi = mid;
            }
            if (lo > 0) {
                const Range& r = ranges[lo - 1];
                if (glyph >= r.start && glyph <= r.end) return r.cls;
            }
            return 0;
        }
        for (const Range& r : ranges) {
            if (glyph >= r.start && glyph <= r.end) return r.cls;
        }
    }
    return 0;
}

bool TrueTypeFont::parse_coverage(std::size_t cov_off, std::size_t table_end, OtfCoverage& out) const {
    out = OtfCoverage{};
    if (cov_off > table_end || table_end - cov_off < 4) return false;
    const uint16_t fmt = read_u16_be(m_data, cov_off);
    const uint16_t count = read_u16_be(m_data, cov_off + 2);
    if (fmt == 1) {
        if (static_cast<std::size_t>(count) * 2u > table_end - (cov_off + 4u)) return false;
        out.format = 1;
        out.glyphs.resize(count);
        for (uint16_t i = 0; i < count; ++i) {
            const uint16_t g = read_u16_be(m_data, cov_off + 4u + 2u * i);
            out.glyphs[i] = g;
            if (i > 0 && g <= out.glyphs[i - 1]) out.sorted = false;
        }
        return true;
    }
    if (fmt == 2) {
        if (static_cast<std::size_t>(count) * 6u > table_end - (cov_off + 4u)) return false;
        out.format = 2;
        out.ranges.resize(count);
        for (uint16_t i = 0; i < count; ++i) {
            const std::size_t rec = cov_off + 4u + 6u * i;
            OtfCoverage::Range r;
            r.start = read_u16_be(m_data, rec);
            r.end = read_u16_be(m_data, rec + 2);
            r.start_index = read_u16_be(m_data, rec + 4);
            if (r.end < r.start) return false;
            if (i > 0 && r.start <= out.ranges[i - 1].end) out.sorted = false;
            out.ranges[i] = r;
        }
        return true;
    }
    return false;
}

bool TrueTypeFont::parse_classdef(std::size_t cd_off, std::size_t table_end, OtfClassDef& out) const {
    out = OtfClassDef{};
    if (cd_off > table_end || table_end - cd_off < 4) return false;
    const uint16_t fmt = read_u16_be(m_data, cd_off);
    if (fmt == 1) {
        if (table_end - cd_off < 6) return false;
        const uint16_t start_g = read_u16_be(m_data, cd_off + 2);
        const uint16_t count = read_u16_be(m_data, cd_off + 4);
        if (static_cast<std::size_t>(count) * 2u > table_end - (cd_off + 6u)) return false;
        out.format = 1;
        out.start_glyph = start_g;
        out.classes.resize(count);
        for (uint16_t i = 0; i < count; ++i) {
            out.classes[i] = read_u16_be(m_data, cd_off + 6u + 2u * i);
        }
        return true;
    }
    if (fmt == 2) {
        const uint16_t count = read_u16_be(m_data, cd_off + 2);
        if (static_cast<std::size_t>(count) * 6u > table_end - (cd_off + 4u)) return false;
        out.format = 2;
        out.ranges.resize(count);
        for (uint16_t i = 0; i < count; ++i) {
            const std::size_t rec = cd_off + 4u + 6u * i;
            OtfClassDef::Range r;
            r.start = read_u16_be(m_data, rec);
            r.end = read_u16_be(m_data, rec + 2);
            r.cls = read_u16_be(m_data, rec + 4);
            if (r.end < r.start) return false;
            if (i > 0 && r.start <= out.ranges[i - 1].end) out.sorted = false;
            out.ranges[i] = r;
        }
        return true;
    }
    return false;
}

namespace {

std::size_t gpos_value_size(uint16_t vf) {
    std::size_t count = 0;
    for (unsigned b = 0; b < 8; ++b) {
        if ((vf & (1u << b)) != 0) ++count;
    }
    return count * 2u;
}

bool gpos_value_nonzero(const auto& v) {
    return v.x_placement != 0 || v.y_placement != 0 || v.x_advance != 0 || v.y_advance != 0;
}

}  // namespace

bool TrueTypeFont::read_gpos_value(std::size_t pos, std::size_t table_end, uint16_t vf,
                                   GposValue& out) const {
    out = GposValue{};
    if ((vf & 0xFF00u) != 0) return false;
    const std::size_t sz = gpos_value_size(vf);
    if (pos > table_end || sz > table_end - pos) return false;
    std::size_t cur = pos;
    if (vf & 0x0001u) { out.x_placement = read_i16_be(m_data, cur); cur += 2; }
    if (vf & 0x0002u) { out.y_placement = read_i16_be(m_data, cur); cur += 2; }
    if (vf & 0x0004u) { out.x_advance = read_i16_be(m_data, cur); cur += 2; }
    if (vf & 0x0008u) { out.y_advance = read_i16_be(m_data, cur); cur += 2; }
    return true;
}

bool TrueTypeFont::read_gpos_anchor(std::size_t pos, std::size_t table_end, GposAnchor& out) const {
    out = GposAnchor{};
    if (pos > table_end || table_end - pos < 6) return false;
    const uint16_t fmt = read_u16_be(m_data, pos);
    if (fmt != 1 && fmt != 2 && fmt != 3) return false;
    out.present = true;
    out.x = read_i16_be(m_data, pos + 2);
    out.y = read_i16_be(m_data, pos + 4);
    return true;
}

bool TrueTypeFont::is_mark_glyph(uint16_t gid) const {
    if (m_has_gdef_glyph_class) return m_gdef_glyph_class.class_of(gid) == 3;
    return std::binary_search(m_gpos_known_marks.begin(), m_gpos_known_marks.end(), gid);
}

bool TrueTypeFont::is_ignored_by_lookup(uint16_t gid, uint16_t flag,
                                        uint16_t mark_filtering_set) const {
    const uint16_t cls = m_has_gdef_glyph_class
                             ? m_gdef_glyph_class.class_of(gid)
                             : (is_mark_glyph(gid) ? 3u : 0u);
    if ((flag & 0x0002u) && cls == 1) return true; // IgnoreBaseGlyphs
    if ((flag & 0x0004u) && cls == 2) return true; // IgnoreLigatures
    if ((flag & 0x0008u) && cls == 3) return true; // IgnoreMarks
    if (cls == 3) {
        const uint16_t mark_attach_type = static_cast<uint16_t>((flag >> 8) & 0xFFu);
        if (mark_attach_type != 0 && m_gdef_mark_attach_class.class_of(gid) != mark_attach_type) {
            return true;
        }
        if ((flag & 0x0010u) && mark_filtering_set < m_gdef_mark_sets.size() &&
            m_gdef_mark_sets[mark_filtering_set].index(gid) < 0) {
            return true;
        }
    }
    return false;
}

bool TrueTypeFont::load_gdef(uint32_t gdef_offset, uint32_t gdef_length) {
    if (gdef_length < 12) return false;
    const std::size_t table_end = static_cast<std::size_t>(gdef_offset) + gdef_length;
    if (table_end > m_data.size()) return false;
    const uint32_t version = read_u32_be(m_data, gdef_offset);
    if (version != 0x00010000u && version != 0x00010002u && version != 0x00010003u) return false;

    const uint16_t glyph_class_off = read_u16_be(m_data, gdef_offset + 4);
    const uint16_t mark_attach_off = read_u16_be(m_data, gdef_offset + 10);
    if (glyph_class_off != 0) {
        if (parse_classdef(gdef_offset + glyph_class_off, table_end, m_gdef_glyph_class)) {
            m_has_gdef_glyph_class = true;
        }
    }
    if (mark_attach_off != 0) {
        parse_classdef(gdef_offset + mark_attach_off, table_end, m_gdef_mark_attach_class);
    }
    if (version >= 0x00010002u && gdef_length >= 14) {
        const uint16_t mark_sets_off = read_u16_be(m_data, gdef_offset + 12);
        if (mark_sets_off != 0) {
            const std::size_t mgs = gdef_offset + mark_sets_off;
            if (mgs + 4 <= table_end && read_u16_be(m_data, mgs) == 1) {
                const uint16_t cnt = read_u16_be(m_data, mgs + 2);
                if (static_cast<std::size_t>(cnt) * 4u <= table_end - (mgs + 4u)) {
                    m_gdef_mark_sets.resize(cnt);
                    for (uint16_t i = 0; i < cnt; ++i) {
                        const uint32_t rel = read_u32_be(m_data, mgs + 4u + 4u * i);
                        if (rel < table_end - mgs) {
                            parse_coverage(mgs + rel, table_end, m_gdef_mark_sets[i]);
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool TrueTypeFont::load_gpos(uint32_t gpos_offset, uint32_t gpos_length) {
    m_has_gpos_kern = false;
    m_has_gpos_cursive = false;
    m_has_gpos_marks = false;
    m_has_contextual_gpos = false;
    m_gpos_known_marks.clear();
    m_gpos_singles.clear();
    m_gpos_pair_fmt1.clear();
    m_gpos_pair_fmt2.clear();
    m_gpos_cursives.clear();
    m_gpos_mark_base.clear();
    m_gpos_mark_lig.clear();
    m_gpos_mark_mark.clear();
    m_gpos_contexts.clear();
    m_gpos_lookups.clear();
    m_gpos_scripts.clear();

    if (gpos_length < 10) return false;
    const std::size_t table_end = static_cast<std::size_t>(gpos_offset) + gpos_length;
    if (table_end > m_data.size()) return false;
    const uint32_t version = read_u32_be(m_data, gpos_offset);
    if (version != 0x00010000u && version != 0x00010001u) return false;

    const auto within = [table_end](std::size_t pos, std::size_t need) {
        return pos <= table_end && need <= table_end - pos;
    };

    const std::size_t script_list = gpos_offset + read_u16_be(m_data, gpos_offset + 4);
    const std::size_t feature_list = gpos_offset + read_u16_be(m_data, gpos_offset + 6);
    const std::size_t lookup_list = gpos_offset + read_u16_be(m_data, gpos_offset + 8);
    if (!within(script_list, 2) || !within(feature_list, 2) || !within(lookup_list, 2)) return false;

    const auto parse_mark_array = [&](std::size_t ma_pos, uint16_t expect_count,
                                      std::vector<GposMarkRecord>& out) -> bool {
        if (!within(ma_pos, 2)) return false;
        const uint16_t mark_count = read_u16_be(m_data, ma_pos);
        if (mark_count < expect_count) return false;
        if (static_cast<std::size_t>(mark_count) * 4u > table_end - (ma_pos + 2u)) return false;
        out.resize(expect_count);
        for (uint16_t i = 0; i < expect_count; ++i) {
            const uint16_t mcls = read_u16_be(m_data, ma_pos + 2u + 4u * i);
            const uint16_t aoff = read_u16_be(m_data, ma_pos + 4u + 4u * i);
            out[i].mark_class = mcls;
            if (aoff != 0) read_gpos_anchor(ma_pos + aoff, table_end, out[i].anchor);
        }
        return true;
    };

    const auto collect_cov_glyphs = [](const OtfCoverage& cov, std::vector<uint16_t>& dst) {
        if (cov.format == 1) {
            dst.insert(dst.end(), cov.glyphs.begin(), cov.glyphs.end());
        } else if (cov.format == 2) {
            for (const auto& r : cov.ranges) {
                for (uint32_t g = r.start; g <= r.end; ++g) dst.push_back(static_cast<uint16_t>(g));
            }
        }
    };

    // 1. Parse ALL lookups (0..lookup_count-1) so contextual PosLookupRecords
    //    can call nested lookups directly by LookupList index.
    const uint16_t lookup_count = read_u16_be(m_data, lookup_list);
    if (!within(lookup_list + 2u, 2u * lookup_count)) return false;
    m_gpos_lookups.resize(lookup_count);
    std::vector<uint16_t> known_marks;

    for (uint16_t lookup_index = 0; lookup_index < lookup_count; ++lookup_index) {
        const std::size_t lpos = lookup_list + read_u16_be(m_data, lookup_list + 2u + 2u * lookup_index);
        if (!within(lpos, 6)) continue;

        const uint16_t raw_type = read_u16_be(m_data, lpos);
        const uint16_t flag = read_u16_be(m_data, lpos + 2);
        const uint16_t sub_count = read_u16_be(m_data, lpos + 4);
        if (!within(lpos + 6u, 2u * sub_count)) continue;

        uint16_t mark_filtering_set = 0;
        if ((flag & 0x0010u) != 0) {
            if (!within(lpos + 6u + 2u * sub_count, 2)) continue;
            mark_filtering_set = read_u16_be(m_data, lpos + 6u + 2u * sub_count);
        }

        GposLookup& parsed_lookup = m_gpos_lookups[lookup_index];
        parsed_lookup.flag = flag;
        parsed_lookup.mark_filtering_set = mark_filtering_set;
        parsed_lookup.feature = GposLookup::Feature::Other;

        for (uint16_t s = 0; s < sub_count; ++s) {
            std::size_t sub = lpos + read_u16_be(m_data, lpos + 6u + 2u * s);
            uint16_t ltype = raw_type;
            if (ltype == 9) { // Extension Positioning
                if (!within(sub, 8) || read_u16_be(m_data, sub) != 1) continue;
                ltype = read_u16_be(m_data, sub + 2);
                const uint32_t ext_rel = read_u32_be(m_data, sub + 4);
                if (ext_rel > table_end - sub) continue;
                sub += ext_rel;
            }
            if (!within(sub, 4)) continue;
            if (parsed_lookup.type == 0) parsed_lookup.type = ltype;

            if (ltype == 1) { // Single Adjustment
                const uint16_t fmt = read_u16_be(m_data, sub);
                if (!within(sub, 6)) continue;
                const uint16_t cov_off = read_u16_be(m_data, sub + 2);
                const uint16_t vf = read_u16_be(m_data, sub + 4);
                if ((vf & 0xFF00u) != 0) continue;
                GposSingleSubtable st;
                st.format = fmt;
                if (!parse_coverage(sub + cov_off, table_end, st.cov)) continue;
                if (fmt == 1) {
                    if (!read_gpos_value(sub + 6, table_end, vf, st.single_val)) continue;
                    const uint32_t idx = static_cast<uint32_t>(m_gpos_singles.size());
                    m_gpos_singles.push_back(std::move(st));
                    parsed_lookup.subtables.push_back({GposSubRef::Kind::Single, idx});
                } else if (fmt == 2) {
                    if (!within(sub, 8)) continue;
                    const uint16_t vcnt = read_u16_be(m_data, sub + 6);
                    const std::size_t vsz = gpos_value_size(vf);
                    if (static_cast<std::size_t>(vcnt) * vsz > table_end - (sub + 8u)) continue;
                    st.vals.resize(vcnt);
                    bool ok = true;
                    for (uint16_t k = 0; k < vcnt; ++k) {
                        if (!read_gpos_value(sub + 8u + static_cast<std::size_t>(k) * vsz, table_end,
                                             vf, st.vals[k])) {
                            ok = false;
                            break;
                        }
                    }
                    if (!ok) continue;
                    const uint32_t idx = static_cast<uint32_t>(m_gpos_singles.size());
                    m_gpos_singles.push_back(std::move(st));
                    parsed_lookup.subtables.push_back({GposSubRef::Kind::Single, idx});
                }
            } else if (ltype == 2) { // Pair Adjustment
                const uint16_t fmt = read_u16_be(m_data, sub);
                if (!within(sub, 10)) continue;
                const uint16_t cov_off = read_u16_be(m_data, sub + 2);
                const uint16_t vf1 = read_u16_be(m_data, sub + 4);
                const uint16_t vf2 = read_u16_be(m_data, sub + 6);
                if ((vf1 & 0xFF00u) != 0 || (vf2 & 0xFF00u) != 0) continue;
                const std::size_t vsz1 = gpos_value_size(vf1);
                const std::size_t vsz2 = gpos_value_size(vf2);
                if (fmt == 1) {
                    const uint16_t pscnt = read_u16_be(m_data, sub + 8);
                    if (!within(sub + 10u, 2u * pscnt)) continue;
                    GposPairFmt1Subtable st;
                    if (!parse_coverage(sub + cov_off, table_end, st.cov)) continue;
                    st.has_v2 = (vf2 != 0);
                    st.pair_sets.resize(pscnt);
                    const std::size_t rec_sz = 2u + vsz1 + vsz2;
                    for (uint16_t pi = 0; pi < pscnt; ++pi) {
                        const std::size_t pset = sub + read_u16_be(m_data, sub + 10u + 2u * pi);
                        if (!within(pset, 2)) continue;
                        const uint16_t pvc = read_u16_be(m_data, pset);
                        if (static_cast<std::size_t>(pvc) * rec_sz > table_end - (pset + 2u)) continue;
                        auto& entries = st.pair_sets[pi];
                        entries.reserve(pvc);
                        for (uint16_t k = 0; k < pvc; ++k) {
                            const std::size_t rec = pset + 2u + static_cast<std::size_t>(k) * rec_sz;
                            GposPairEntry e;
                            e.second = read_u16_be(m_data, rec);
                            read_gpos_value(rec + 2u, table_end, vf1, e.v1);
                            if (vf2 != 0) read_gpos_value(rec + 2u + vsz1, table_end, vf2, e.v2);
                            entries.push_back(e);
                        }
                        std::stable_sort(entries.begin(), entries.end(),
                                         [](const GposPairEntry& a, const GposPairEntry& b) {
                                             return a.second < b.second;
                                         });
                    }
                    const uint32_t idx = static_cast<uint32_t>(m_gpos_pair_fmt1.size());
                    m_gpos_pair_fmt1.push_back(std::move(st));
                    parsed_lookup.subtables.push_back({GposSubRef::Kind::PairFmt1, idx});
                } else if (fmt == 2) {
                    if (!within(sub, 16)) continue;
                    GposPairFmt2Subtable st;
                    if (!parse_coverage(sub + cov_off, table_end, st.cov)) continue;
                    const uint16_t cd1_off = read_u16_be(m_data, sub + 8);
                    const uint16_t cd2_off = read_u16_be(m_data, sub + 10);
                    if (!parse_classdef(sub + cd1_off, table_end, st.class1)) continue;
                    if (!parse_classdef(sub + cd2_off, table_end, st.class2)) continue;
                    st.c1_count = read_u16_be(m_data, sub + 12);
                    st.c2_count = read_u16_be(m_data, sub + 14);
                    st.vf1 = vf1;
                    st.vf2 = vf2;
                    st.matrix_offset = static_cast<uint32_t>(sub + 16u);
                    const std::size_t rec_sz = vsz1 + vsz2;
                    const std::size_t total_cells = static_cast<std::size_t>(st.c1_count) * st.c2_count;
                    if (rec_sz > 0 && st.c1_count > 0 && st.c2_count > 0 &&
                        (total_cells / st.c1_count != st.c2_count ||
                         total_cells > (table_end - (sub + 16u)) / rec_sz)) {
                        continue;
                    }
                    const uint32_t idx = static_cast<uint32_t>(m_gpos_pair_fmt2.size());
                    m_gpos_pair_fmt2.push_back(std::move(st));
                    parsed_lookup.subtables.push_back({GposSubRef::Kind::PairFmt2, idx});
                }
            } else if (ltype == 3) { // Cursive Attachment
                if (!within(sub, 6) || read_u16_be(m_data, sub) != 1) continue;
                GposCursiveSubtable st;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.cov)) continue;
                const uint16_t ee_count = read_u16_be(m_data, sub + 4);
                if (!within(sub + 6u, static_cast<std::size_t>(ee_count) * 4u)) continue;
                st.records.resize(ee_count);
                for (uint16_t k = 0; k < ee_count; ++k) {
                    const uint16_t eoff = read_u16_be(m_data, sub + 6u + 4u * k);
                    const uint16_t xoff = read_u16_be(m_data, sub + 8u + 4u * k);
                    if (eoff != 0) read_gpos_anchor(sub + eoff, table_end, st.records[k].entry);
                    if (xoff != 0) read_gpos_anchor(sub + xoff, table_end, st.records[k].exit);
                }
                const uint32_t idx = static_cast<uint32_t>(m_gpos_cursives.size());
                m_gpos_cursives.push_back(std::move(st));
                parsed_lookup.subtables.push_back({GposSubRef::Kind::Cursive, idx});
                m_has_gpos_cursive = true;
            } else if (ltype == 4) { // MarkToBase
                if (!within(sub, 12) || read_u16_be(m_data, sub) != 1) continue;
                GposMarkBaseSubtable st;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.mark_cov)) continue;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 4), table_end, st.base_cov)) continue;
                st.class_count = read_u16_be(m_data, sub + 6);
                const std::size_t ma_pos = sub + read_u16_be(m_data, sub + 8);
                const std::size_t ba_pos = sub + read_u16_be(m_data, sub + 10);
                if (!within(ba_pos, 2)) continue;
                const uint16_t base_count = read_u16_be(m_data, ba_pos);
                const std::size_t mark_cov_count =
                    st.mark_cov.format == 1 ? st.mark_cov.glyphs.size()
                                            : [&]() {
                                                  std::size_t c = 0;
                                                  for (const auto& r : st.mark_cov.ranges) {
                                                      c = std::max<std::size_t>(c, r.start_index + (r.end - r.start) + 1u);
                                                  }
                                                  return c;
                                              }();
                if (mark_cov_count > 0xFFFFu) continue;
                if (!parse_mark_array(ma_pos, static_cast<uint16_t>(mark_cov_count), st.marks)) continue;
                const std::size_t num_base_anchors =
                    static_cast<std::size_t>(base_count) * st.class_count;
                if (st.class_count > 0 &&
                    (num_base_anchors / st.class_count != base_count ||
                     num_base_anchors > (table_end - (ba_pos + 2u)) / 2u)) {
                    continue;
                }
                st.base_anchors.resize(num_base_anchors);
                for (std::size_t k = 0; k < num_base_anchors; ++k) {
                    const uint16_t aoff = read_u16_be(m_data, ba_pos + 2u + 2u * k);
                    if (aoff != 0) read_gpos_anchor(ba_pos + aoff, table_end, st.base_anchors[k]);
                }
                collect_cov_glyphs(st.mark_cov, known_marks);
                const uint32_t idx = static_cast<uint32_t>(m_gpos_mark_base.size());
                m_gpos_mark_base.push_back(std::move(st));
                parsed_lookup.subtables.push_back({GposSubRef::Kind::MarkBase, idx});
                m_has_gpos_marks = true;
            } else if (ltype == 5) { // MarkToLig
                if (!within(sub, 12) || read_u16_be(m_data, sub) != 1) continue;
                GposMarkLigSubtable st;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.mark_cov)) continue;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 4), table_end, st.lig_cov)) continue;
                st.class_count = read_u16_be(m_data, sub + 6);
                const std::size_t ma_pos = sub + read_u16_be(m_data, sub + 8);
                const std::size_t la_pos = sub + read_u16_be(m_data, sub + 10);
                if (!within(la_pos, 2)) continue;
                const uint16_t lig_count = read_u16_be(m_data, la_pos);
                if (static_cast<std::size_t>(lig_count) * 2u > table_end - (la_pos + 2u)) continue;
                const std::size_t mark_cov_count =
                    st.mark_cov.format == 1 ? st.mark_cov.glyphs.size()
                                            : [&]() {
                                                  std::size_t c = 0;
                                                  for (const auto& r : st.mark_cov.ranges) {
                                                      c = std::max<std::size_t>(c, r.start_index + (r.end - r.start) + 1u);
                                                  }
                                                  return c;
                                              }();
                if (mark_cov_count > 0xFFFFu) continue;
                if (!parse_mark_array(ma_pos, static_cast<uint16_t>(mark_cov_count), st.marks)) continue;
                st.lig_attaches.resize(lig_count);
                for (uint16_t li = 0; li < lig_count; ++li) {
                    const uint16_t lat_off = read_u16_be(m_data, la_pos + 2u + 2u * li);
                    if (lat_off == 0) continue;
                    const std::size_t lat = la_pos + lat_off;
                    if (!within(lat, 2)) continue;
                    const uint16_t comp_cnt = read_u16_be(m_data, lat);
                    const std::size_t tot = static_cast<std::size_t>(comp_cnt) * st.class_count;
                    if (st.class_count > 0 &&
                        (tot / st.class_count != comp_cnt ||
                         tot > (table_end - (lat + 2u)) / 2u)) {
                        continue;
                    }
                    auto& attach = st.lig_attaches[li];
                    attach.component_count = comp_cnt;
                    attach.anchors.resize(tot);
                    for (std::size_t k = 0; k < tot; ++k) {
                        const uint16_t aoff = read_u16_be(m_data, lat + 2u + 2u * k);
                        if (aoff != 0) read_gpos_anchor(lat + aoff, table_end, attach.anchors[k]);
                    }
                }
                collect_cov_glyphs(st.mark_cov, known_marks);
                const uint32_t idx = static_cast<uint32_t>(m_gpos_mark_lig.size());
                m_gpos_mark_lig.push_back(std::move(st));
                parsed_lookup.subtables.push_back({GposSubRef::Kind::MarkLig, idx});
                m_has_gpos_marks = true;
            } else if (ltype == 6) { // MarkToMark
                if (!within(sub, 12) || read_u16_be(m_data, sub) != 1) continue;
                GposMarkMarkSubtable st;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 2), table_end, st.mark1_cov)) continue;
                if (!parse_coverage(sub + read_u16_be(m_data, sub + 4), table_end, st.mark2_cov)) continue;
                st.class_count = read_u16_be(m_data, sub + 6);
                const std::size_t m1_pos = sub + read_u16_be(m_data, sub + 8);
                const std::size_t m2_pos = sub + read_u16_be(m_data, sub + 10);
                if (!within(m2_pos, 2)) continue;
                const uint16_t m2_count = read_u16_be(m_data, m2_pos);
                const std::size_t m1_cov_count =
                    st.mark1_cov.format == 1 ? st.mark1_cov.glyphs.size()
                                             : [&]() {
                                                   std::size_t c = 0;
                                                   for (const auto& r : st.mark1_cov.ranges) {
                                                       c = std::max<std::size_t>(c, r.start_index + (r.end - r.start) + 1u);
                                                   }
                                                   return c;
                                               }();
                if (m1_cov_count > 0xFFFFu) continue;
                if (!parse_mark_array(m1_pos, static_cast<uint16_t>(m1_cov_count), st.mark1s)) continue;
                const std::size_t num_m2 = static_cast<std::size_t>(m2_count) * st.class_count;
                if (st.class_count > 0 &&
                    (num_m2 / st.class_count != m2_count ||
                     num_m2 > (table_end - (m2_pos + 2u)) / 2u)) {
                    continue;
                }
                st.mark2_anchors.resize(num_m2);
                for (std::size_t k = 0; k < num_m2; ++k) {
                    const uint16_t aoff = read_u16_be(m_data, m2_pos + 2u + 2u * k);
                    if (aoff != 0) read_gpos_anchor(m2_pos + aoff, table_end, st.mark2_anchors[k]);
                }
                collect_cov_glyphs(st.mark1_cov, known_marks);
                collect_cov_glyphs(st.mark2_cov, known_marks);
                const uint32_t idx = static_cast<uint32_t>(m_gpos_mark_mark.size());
                m_gpos_mark_mark.push_back(std::move(st));
                parsed_lookup.subtables.push_back({GposSubRef::Kind::MarkMark, idx});
                m_has_gpos_marks = true;
            } else if (ltype == 7 || ltype == 8) { // ContextPos / ChainContextPos
                OtfContextSubtable ctx;
                if (parse_context_subtable(sub, table_end, ltype == 8, ltype, ctx)) {
                    const uint32_t idx = static_cast<uint32_t>(m_gpos_contexts.size());
                    m_gpos_contexts.push_back(std::move(ctx));
                    parsed_lookup.subtables.push_back({GposSubRef::Kind::Context, idx});
                    m_has_contextual_gpos = true;
                }
            }
        }
    }

    // 2. Collect per-script GPOS feature plans across all scripts in ScriptList.
    const uint16_t script_count = read_u16_be(m_data, script_list);
    const uint16_t total_features = read_u16_be(m_data, feature_list);
    bool latn_has_kern = false;
    bool dflt_has_kern = false;

    for (uint16_t si = 0; si < script_count; ++si) {
        const std::size_t rec = script_list + 2u + 6u * si;
        if (!within(rec, 6)) break;
        const uint32_t stag = read_u32_be(m_data, rec);
        const std::size_t spos = script_list + read_u16_be(m_data, rec + 4);
        if (!within(spos, 4)) continue;
        // Phase 1350: an absent `defaultLangSys` is NO feature set here too
        // (see the GSUB builder): named records below carry their language's
        // lookups; everything else shapes with none.
        const uint16_t ls_off = read_u16_be(m_data, spos);
        if (ls_off != 0 && !within(spos + ls_off, 6)) continue;
        const std::size_t lang_sys = spos + ls_off;
        // One resolved entry map per `LangSys` record; the legacy-`kern`
        // capability flags stay on the default pass.
        std::map<uint16_t, std::pair<GposLookup::Feature, uint32_t>> active;
        bool default_langsys_pass = true;
        const auto add_feat = [&](uint16_t fi, bool is_required) {
            if (fi >= total_features) return;
            const std::size_t frec = feature_list + 2u + 6u * fi;
            if (!within(frec, 6)) return;
            const uint32_t ftag = read_u32_be(m_data, frec);
            GposLookup::Feature feat = GposLookup::Feature::Other;
            uint32_t fmask = is_required ? kGsubFeatGlobal : kGsubFeatNone;
            if (ftag == ot_tag('k', 'e', 'r', 'n')) {
                feat = GposLookup::Feature::Kern;
                fmask |= kGsubFeatGlobal;
            } else if (ftag == ot_tag('c', 'u', 'r', 's')) {
                feat = GposLookup::Feature::Cursive;
                fmask |= kGsubFeatGlobal;
            } else if (ftag == ot_tag('m', 'a', 'r', 'k')) {
                feat = GposLookup::Feature::Mark;
                fmask |= kGsubFeatGlobal;
            } else if (ftag == ot_tag('m', 'k', 'm', 'k')) {
                feat = GposLookup::Feature::Mkmk;
                fmask |= kGsubFeatGlobal;
            } else if (ftag == ot_tag('c', 'a', 'l', 't')) {
                feat = GposLookup::Feature::Other;
                fmask |= kGsubFeatCalt;
            } else if (ftag == ot_tag('l', 'j', 'm', 'o')) {
                feat = GposLookup::Feature::Other;
                fmask |= kGsubFeatLjmo;
            } else if (ftag == ot_tag('v', 'j', 'm', 'o')) {
                feat = GposLookup::Feature::Other;
                fmask |= kGsubFeatVjmo;
            } else if (ftag == ot_tag('t', 'j', 'm', 'o')) {
                feat = GposLookup::Feature::Other;
                fmask |= kGsubFeatTjmo;
            } else if (ftag == ot_tag('d', 'i', 's', 't') ||
                       ftag == ot_tag('a', 'b', 'v', 'm') ||
                       ftag == ot_tag('b', 'l', 'w', 'm')) {
                feat = GposLookup::Feature::Other;
                fmask |= kGsubFeatGlobal;
            }
            if (fmask == kGsubFeatNone) return;

            const std::size_t fpos = feature_list + read_u16_be(m_data, frec + 4);
            if (!within(fpos, 4)) return;
            const uint16_t lcnt = read_u16_be(m_data, fpos + 2);
            for (uint16_t k = 0; k < lcnt; ++k) {
                if (!within(fpos + 4u + 2u * k, 2)) break;
                const uint16_t li = read_u16_be(m_data, fpos + 4u + 2u * k);
                if (li >= lookup_count || m_gpos_lookups[li].subtables.empty()) continue;
                auto [it, inserted] = active.emplace(li, std::make_pair(feat, fmask));
                if (!inserted) {
                    it->second.second |= fmask;
                }
                if (feat == GposLookup::Feature::Kern) {
                    if (default_langsys_pass) {
                        if (stag == kTagLatn) latn_has_kern = true;
                        else if (stag == kTagDflt) dflt_has_kern = true;
                    }
                    if (m_gpos_lookups[li].feature == GposLookup::Feature::Other) {
                        m_gpos_lookups[li].feature = feat;
                    }
                } else if (m_gpos_lookups[li].feature == GposLookup::Feature::Other) {
                    m_gpos_lookups[li].feature = feat;
                }
            }
        };

        const auto collect = [&](std::size_t ls_pos) {
            active.clear();
            const uint16_t req = read_u16_be(m_data, ls_pos + 2);
            if (req != 0xFFFFu) add_feat(req, true);
            const uint16_t fc = read_u16_be(m_data, ls_pos + 4);
            for (uint16_t i = 0; i < fc; ++i) {
                if (!within(ls_pos + 6u + 2u * i, 2)) break;
                add_feat(read_u16_be(m_data, ls_pos + 6u + 2u * i), false);
            }
        };
        if (ls_off != 0) collect(lang_sys);

        GposScriptPlan plan;
        plan.script_tag = stag;
        plan.lookups.reserve(active.size());
        for (const auto& [li, info] : active) {
            plan.lookups.push_back({li, info.first, info.second});
        }

        // Every named `LangSys` record gets its own resolved map.
        default_langsys_pass = false;
        const uint16_t ls_rec_count = read_u16_be(m_data, spos + 2);
        for (uint16_t l = 0; l < ls_rec_count; ++l) {
            const std::size_t lrec = spos + 4u + 6u * l;
            if (!within(lrec, 6)) break;
            const uint32_t ltag = read_u32_be(m_data, lrec);
            const uint16_t loff = read_u16_be(m_data, lrec + 4);
            if (loff == 0 || !within(spos + loff, 6)) continue;
            collect(spos + loff);
            if (!active.empty()) {
                GposScriptPlan::LangLookups lang;
                lang.lang_tag = ltag;
                lang.lookups.reserve(active.size());
                for (const auto& [li, info] : active) {
                    lang.lookups.push_back({li, info.first, info.second});
                }
                plan.langs.push_back(std::move(lang));
            }
        }

        if (!plan.lookups.empty() || !plan.langs.empty()) {
            m_gpos_scripts.push_back(std::move(plan));
        }
    }

    m_has_gpos_kern = latn_has_kern || dflt_has_kern;

    if (!known_marks.empty()) {
        std::sort(known_marks.begin(), known_marks.end());
        known_marks.erase(std::unique(known_marks.begin(), known_marks.end()), known_marks.end());
        m_gpos_known_marks = std::move(known_marks);
    }
    return !m_gpos_scripts.empty();
}

const TrueTypeFont::GsubScriptPlan* TrueTypeFont::find_gsub_script(uint32_t script_tag) const {
    const GsubScriptPlan* dflt = nullptr;
    const GsubScriptPlan* deva = nullptr;
    for (const auto& plan : m_gsub_scripts) {
        if (plan.script_tag == script_tag) return &plan;
        if (plan.script_tag == kTagDflt) dflt = &plan;
        if (script_tag == kTagDev2 && plan.script_tag == kTagDeva) deva = &plan;
    }
    if (deva) return deva;
    return dflt;
}

const TrueTypeFont::GposScriptPlan* TrueTypeFont::find_gpos_script(uint32_t script_tag) const {
    const GposScriptPlan* dflt = nullptr;
    const GposScriptPlan* deva = nullptr;
    for (const auto& plan : m_gpos_scripts) {
        if (plan.script_tag == script_tag) return &plan;
        if (plan.script_tag == kTagDflt) dflt = &plan;
        if (script_tag == kTagDev2 && plan.script_tag == kTagDeva) deva = &plan;
    }
    // HarfBuzz's Hebrew shaper sets `gpos_tag = 'hebr'`: faces with a `DFLT`
    // GPOS table but no `hebr` GPOS script disable GPOS and use presentation
    // forms rather than running unrelated `DFLT` positioning on Hebrew runs.
    if (script_tag == kTagHebr) return nullptr;
    if (deva) return deva;
    return dflt;
}

const std::vector<std::pair<uint16_t, uint32_t>>*
TrueTypeFont::GsubScriptPlan::lookups_for(std::span<const uint32_t> language_tags) const {
    // First candidate tag with a `LangSys` record in this script wins — the
    // order of `language_tags` is the mapping's priority order (a regional
    // form asks for its own tag before the plain one). No record, no
    // language: the script's `defaultLangSys`.
    for (uint32_t tag : language_tags) {
        for (const LangLookups& lang : langs) {
            if (lang.lang_tag == tag) return &lang.lookups;
        }
    }
    return &lookups;
}

const std::vector<uint16_t>*
TrueTypeFont::GsubScriptPlan::post_reorder_lookups_for(
    std::span<const uint32_t> language_tags) const {
    for (uint32_t tag : language_tags) {
        for (const LangLookups& lang : langs) {
            if (lang.lang_tag == tag) return &lang.post_reorder_lookups;
        }
    }
    return &post_reorder_lookups;
}

const std::vector<TrueTypeFont::GposScriptPlan::Entry>*
TrueTypeFont::GposScriptPlan::lookups_for(std::span<const uint32_t> language_tags) const {
    for (uint32_t tag : language_tags) {
        for (const LangLookups& lang : langs) {
            if (lang.lang_tag == tag) return &lang.lookups;
        }
    }
    return &lookups;
}

int32_t TrueTypeFont::next_unignored(const std::vector<ShapingGlyph>& run, std::size_t idx,
                                     uint16_t flag, uint16_t mark_filtering_set) const {
    for (std::size_t k = idx + 1; k < run.size(); ++k) {
        if ((run[k].feature_mask & kSkipIgnorableBit) == 0u &&
            ((run[k].feature_mask & kNoIgnoreMarksBit) != 0u ||
             !is_ignored_by_lookup(run[k].glyph, flag, mark_filtering_set))) {
            return static_cast<int32_t>(k);
        }
    }
    return -1;
}

int32_t TrueTypeFont::prev_unignored(const std::vector<ShapingGlyph>& run, std::size_t idx,
                                     uint16_t flag, uint16_t mark_filtering_set) const {
    std::size_t k = idx;
    while (k > 0) {
        --k;
        if ((run[k].feature_mask & kSkipIgnorableBit) == 0u &&
            ((run[k].feature_mask & kNoIgnoreMarksBit) != 0u ||
             !is_ignored_by_lookup(run[k].glyph, flag, mark_filtering_set))) {
            return static_cast<int32_t>(k);
        }
    }
    return -1;
}

bool TrueTypeFont::match_context_subtable(const OtfContextSubtable& ctx,
                                          const std::vector<ShapingGlyph>& run,
                                          std::size_t pos,
                                          uint16_t flag,
                                          uint16_t mark_filtering_set,
                                          std::vector<std::size_t>& match_positions,
                                          const std::vector<OtfLookupRecord>*& out_actions) const {
    if (pos >= run.size()) return false;
    match_positions.clear();

    if (ctx.format == 3) {
        if (ctx.in_covs.empty()) return false;
        if (ctx.in_covs[0].index(run[pos].glyph) < 0) return false;
        match_positions.push_back(pos);
        std::size_t cur = pos;
        for (std::size_t k = 1; k < ctx.in_covs.size(); ++k) {
            const int32_t nx = next_unignored(run, cur, flag, mark_filtering_set);
            if (nx < 0) return false;
            cur = static_cast<std::size_t>(nx);
            if (ctx.in_covs[k].index(run[cur].glyph) < 0) return false;
            match_positions.push_back(cur);
        }
        if (ctx.is_chain) {
            std::size_t bcur = pos;
            for (std::size_t k = 0; k < ctx.back_covs.size(); ++k) {
                const int32_t pv = prev_unignored(run, bcur, flag, mark_filtering_set);
                if (pv < 0) return false;
                bcur = static_cast<std::size_t>(pv);
                if (ctx.back_covs[k].index(run[bcur].glyph) < 0) return false;
            }
            std::size_t lcur = match_positions.back();
            for (std::size_t k = 0; k < ctx.look_covs.size(); ++k) {
                const int32_t nx = next_unignored(run, lcur, flag, mark_filtering_set);
                if (nx < 0) return false;
                lcur = static_cast<std::size_t>(nx);
                if (ctx.look_covs[k].index(run[lcur].glyph) < 0) return false;
            }
        }
        out_actions = &ctx.fmt3_actions;
        return true;
    }

    const int cov_idx = ctx.cov.index(run[pos].glyph);
    if (cov_idx < 0) return false;

    std::size_t set_idx = 0;
    bool by_class = false;
    if (ctx.format == 1) {
        set_idx = static_cast<std::size_t>(cov_idx);
    } else if (ctx.format == 2) {
        set_idx = static_cast<std::size_t>(ctx.in_cd.class_of(run[pos].glyph));
        by_class = true;
    } else {
        return false;
    }
    if (set_idx >= ctx.sets.size()) return false;

    for (const OtfContextRule& rule : ctx.sets[set_idx]) {
        match_positions.clear();
        match_positions.push_back(pos);
        std::size_t cur = pos;
        bool ok = true;
        for (uint16_t expected : rule.input) {
            const int32_t nx = next_unignored(run, cur, flag, mark_filtering_set);
            if (nx < 0) { ok = false; break; }
            cur = static_cast<std::size_t>(nx);
            const uint16_t got = by_class ? ctx.in_cd.class_of(run[cur].glyph) : run[cur].glyph;
            if (got != expected) { ok = false; break; }
            match_positions.push_back(cur);
        }
        if (!ok) continue;

        if (ctx.is_chain) {
            std::size_t bcur = pos;
            for (uint16_t expected : rule.backtrack) {
                const int32_t pv = prev_unignored(run, bcur, flag, mark_filtering_set);
                if (pv < 0) { ok = false; break; }
                bcur = static_cast<std::size_t>(pv);
                const uint16_t got = by_class ? ctx.back_cd.class_of(run[bcur].glyph) : run[bcur].glyph;
                if (got != expected) { ok = false; break; }
            }
            if (!ok) continue;

            std::size_t lcur = match_positions.back();
            for (uint16_t expected : rule.lookahead) {
                const int32_t nx = next_unignored(run, lcur, flag, mark_filtering_set);
                if (nx < 0) { ok = false; break; }
                lcur = static_cast<std::size_t>(nx);
                const uint16_t got = by_class ? ctx.look_cd.class_of(run[lcur].glyph) : run[lcur].glyph;
                if (got != expected) { ok = false; break; }
            }
            if (!ok) continue;
        }

        out_actions = &rule.actions;
        return true;
    }
    return false;
}

bool TrueTypeFont::apply_gsub_lookup_at(uint16_t lookup_index,
                                        std::vector<ShapingGlyph>& run,
                                        std::size_t pos,
                                        uint16_t& next_lig_id,
                                        bool check_feat_mask,
                                        uint32_t feat_mask,
                                        int depth,
                                        std::size_t max_glyphs,
                                        std::size_t& out_next_pos) const {
    out_next_pos = pos + 1u;
    if (pos >= run.size() || lookup_index >= m_gsub_lookups.size()) return false;
    const GsubLookup& lk = m_gsub_lookups[lookup_index];
    if (lk.subtables.empty()) return false;
    if ((run[pos].feature_mask & kNoIgnoreMarksBit) == 0u &&
        is_ignored_by_lookup(run[pos].glyph, lk.flag, lk.mark_filtering_set)) {
        return false;
    }
    if (check_feat_mask && (run[pos].feature_mask & feat_mask) == 0u) return false;

    for (const GsubSubRef& ref : lk.subtables) {
        if (ref.kind == GsubSubRef::Kind::Single) {
            const auto& st = m_gsub_singles[ref.index];
            const int ci = st.cov.index(run[pos].glyph);
            if (ci < 0) continue;
            if (st.format == 1) {
                run[pos].glyph = static_cast<uint16_t>(
                    (static_cast<int32_t>(run[pos].glyph) + st.delta) & 0xFFFF);
                run[pos].feature_mask &= ~(kDefaultIgnorableBit | kSkipIgnorableBit | kNoIgnoreMarksBit);
                return true;
            }
            if (st.format == 2 && static_cast<std::size_t>(ci) < st.substitutes.size()) {
                run[pos].glyph = st.substitutes[static_cast<std::size_t>(ci)];
                run[pos].feature_mask &= ~(kDefaultIgnorableBit | kSkipIgnorableBit | kNoIgnoreMarksBit);
                return true;
            }
        } else if (ref.kind == GsubSubRef::Kind::Multiple) {
            const auto& st = m_gsub_multiples[ref.index];
            const int ci = st.cov.index(run[pos].glyph);
            if (ci < 0 || static_cast<std::size_t>(ci) >= st.sequences.size()) continue;
            const auto& seq = st.sequences[static_cast<std::size_t>(ci)];
            if (seq.empty()) {
                const uint32_t cluster = run[pos].cluster;
                const bool shared_left = (pos > 0u && run[pos - 1u].cluster == cluster);
                const bool shared_right = (pos + 1u < run.size() && run[pos + 1u].cluster == cluster);
                if (!shared_left && !shared_right) {
                    if (pos > 0u) {
                        if (cluster < run[pos - 1u].cluster) {
                            const uint32_t old_prev = run[pos - 1u].cluster;
                            std::size_t k = pos;
                            while (k > 0u && run[k - 1u].cluster == old_prev) {
                                run[--k].cluster = cluster;
                            }
                        }
                    } else if (pos + 1u < run.size()) {
                        merge_slot_clusters(run, 0u, 0u, 2u);
                    }
                }
                run.erase(run.begin() + static_cast<std::ptrdiff_t>(pos));
                out_next_pos = pos;
                return true;
            }
            if (run.size() - 1u + seq.size() > max_glyphs) return false;
            ShapingGlyph base = run[pos];
            base.feature_mask &= ~(kDefaultIgnorableBit | kSkipIgnorableBit | kNoIgnoreMarksBit);
            if (seq.size() > 1u && !m_has_gdef_glyph_class) {
                base.feature_mask &= ~kSynthesizedMarkBit;
            }
            run[pos].glyph = seq[0];
            run[pos].feature_mask = base.feature_mask;
            if (seq.size() > 1u) {
                std::vector<ShapingGlyph> extra(seq.size() - 1u, base);
                for (std::size_t k = 1; k < seq.size(); ++k) extra[k - 1u].glyph = seq[k];
                run.insert(run.begin() + static_cast<std::ptrdiff_t>(pos + 1u),
                           extra.begin(), extra.end());
            }
            out_next_pos = pos + seq.size();
            return true;
        } else if (ref.kind == GsubSubRef::Kind::Alternate) {
            const auto& st = m_gsub_alternates[ref.index];
            const int ci = st.cov.index(run[pos].glyph);
            if (ci < 0 || static_cast<std::size_t>(ci) >= st.alternates.size()) continue;
            const auto& alts = st.alternates[static_cast<std::size_t>(ci)];
            if (alts.empty()) continue;
            run[pos].glyph = alts[0];
            run[pos].feature_mask &= ~(kDefaultIgnorableBit | kSkipIgnorableBit | kNoIgnoreMarksBit);
            return true;
        } else if (ref.kind == GsubSubRef::Kind::Ligature) {
            const auto& st = m_gsub_ligatures[ref.index];
            const int ci = st.cov.index(run[pos].glyph);
            if (ci < 0 || static_cast<std::size_t>(ci) >= st.sets.size()) continue;
            for (const Ligature& lig : st.sets[static_cast<std::size_t>(ci)]) {
                std::vector<std::size_t> comp_idx;
                comp_idx.reserve(1u + lig.rest.size());
                comp_idx.push_back(pos);
                std::size_t cur = pos;
                bool matched = true;
                for (std::size_t k = 0; k < lig.rest.size(); ++k) {
                    const int32_t nx = next_unignored(run, cur, lk.flag, lk.mark_filtering_set);
                    if (nx < 0) { matched = false; break; }
                    cur = static_cast<std::size_t>(nx);
                    if (run[cur].glyph != lig.rest[k] ||
                        (check_feat_mask && (run[cur].feature_mask & feat_mask) == 0u)) {
                        matched = false;
                        break;
                    }
                    comp_idx.push_back(cur);
                }
                if (!matched) continue;

                const std::size_t end_pos = comp_idx.back();
                merge_slot_clusters(run, 0u, pos, end_pos + 1u);
                const uint16_t lid = next_lig_id ? next_lig_id++ : 1u;
                if (next_lig_id == 0) next_lig_id = 1u;
                bool all_mark_components = !m_has_gdef_glyph_class;
                if (all_mark_components) {
                    for (std::size_t ci_p : comp_idx) {
                        if ((run[ci_p].feature_mask & kSynthesizedMarkBit) == 0u) {
                            all_mark_components = false;
                            break;
                        }
                    }
                }

                std::vector<ShapingGlyph> preserved;
                std::size_t comp_cursor = 0;
                for (std::size_t p = pos + 1u; p <= end_pos; ++p) {
                    while (comp_cursor + 1u < comp_idx.size() && p >= comp_idx[comp_cursor + 1u]) {
                        ++comp_cursor;
                    }
                    bool is_comp = false;
                    for (std::size_t ci_p : comp_idx) {
                        if (p == ci_p) { is_comp = true; break; }
                    }
                    if (!is_comp) {
                        ShapingGlyph sg = run[p];
                        if (is_mark_glyph(sg.glyph) || (sg.feature_mask & kSynthesizedMarkBit) != 0u) {
                            sg.lig_id = lid;
                            sg.lig_comp = static_cast<uint16_t>(
                                comp_cursor > 0 ? comp_cursor - 1u : 0u);
                        }
                        preserved.push_back(sg);
                    }
                }

                run[pos].glyph = lig.glyph;
                run[pos].feature_mask &= ~(kDefaultIgnorableBit | kSkipIgnorableBit | kNoIgnoreMarksBit);
                if (!m_has_gdef_glyph_class && !all_mark_components) {
                    run[pos].feature_mask &= ~kSynthesizedMarkBit;
                }
                run[pos].lig_id = lid;
                run[pos].lig_comp = 0;
                run.erase(run.begin() + static_cast<std::ptrdiff_t>(pos + 1u),
                          run.begin() + static_cast<std::ptrdiff_t>(end_pos + 1u));
                if (!preserved.empty()) {
                    run.insert(run.begin() + static_cast<std::ptrdiff_t>(pos + 1u),
                               preserved.begin(), preserved.end());
                }
                out_next_pos = pos + 1u;
                return true;
            }
        } else if (ref.kind == GsubSubRef::Kind::Context) {
            const auto& ctx = m_gsub_contexts[ref.index];
            std::vector<std::size_t> match_pos;
            const std::vector<OtfLookupRecord>* actions = nullptr;
            if (!match_context_subtable(ctx, run, pos, lk.flag, lk.mark_filtering_set,
                                        match_pos, actions)) {
                continue;
            }
            if (check_feat_mask) {
                bool mask_ok = true;
                for (std::size_t mp : match_pos) {
                    if ((run[mp].feature_mask & feat_mask) == 0u) {
                        mask_ok = false;
                        break;
                    }
                }
                if (!mask_ok) continue;
            }
            if (depth < 16 && actions) {
                for (const OtfLookupRecord& act : *actions) {
                    if (act.sequence_index >= match_pos.size()) continue;
                    const std::size_t target = match_pos[act.sequence_index];
                    if (target >= run.size()) continue;
                    const std::size_t before = run.size();
                    std::size_t dummy_next = target + 1u;
                    apply_gsub_lookup_at(act.lookup_index, run, target, next_lig_id,
                                         false, 0u, depth + 1, max_glyphs, dummy_next);
                    const std::ptrdiff_t delta =
                        static_cast<std::ptrdiff_t>(run.size()) - static_cast<std::ptrdiff_t>(before);
                    if (delta != 0) {
                        for (std::size_t m = act.sequence_index + 1u; m < match_pos.size(); ++m) {
                            const std::ptrdiff_t adj = static_cast<std::ptrdiff_t>(match_pos[m]) + delta;
                            match_pos[m] = adj >= 0 ? static_cast<std::size_t>(adj) : 0u;
                        }
                    }
                }
            }
            out_next_pos = match_pos.empty() ? (pos + 1u)
                                             : std::min(run.size(), match_pos.back() + 1u);
            return true;
        }
    }
    return false;
}

void TrueTypeFont::apply_gsub_plan(const std::vector<std::pair<uint16_t, uint32_t>>* lookups,
                                   std::vector<ShapingGlyph>& run,
                                   uint16_t& next_lig_id) const {
    if (!lookups || run.empty()) return;
    const std::size_t max_glyphs = std::max<std::size_t>(run.size() * 8u + 64u, 4096u);
    for (const auto& [lookup_idx, feat_mask] : *lookups) {
        std::size_t pos = 0;
        while (pos < run.size()) {
            std::size_t next_pos = pos + 1u;
            apply_gsub_lookup_at(lookup_idx, run, pos, next_lig_id,
                                 true, feat_mask, 0, max_glyphs, next_pos);
            pos = (next_pos > pos) ? next_pos : (pos + 1u);
        }
    }
}

bool TrueTypeFont::match_pair_subtable(const GposSubRef& ref, uint16_t left, uint16_t right,
                                       GposValue& v1, GposValue& v2, bool& advance_two) const {
    v1 = GposValue{};
    v2 = GposValue{};
    advance_two = false;
    if (ref.kind == GposSubRef::Kind::PairFmt1) {
        const auto& st = m_gpos_pair_fmt1[ref.index];
        const int cov_idx = st.cov.index(left);
        if (cov_idx < 0 || static_cast<std::size_t>(cov_idx) >= st.pair_sets.size()) return false;
        const auto& entries = st.pair_sets[static_cast<std::size_t>(cov_idx)];
        auto it = std::lower_bound(entries.begin(), entries.end(), right,
                                   [](const GposPairEntry& e, uint16_t g) { return e.second < g; });
        if (it == entries.end() || it->second != right) return false;
        v1 = it->v1;
        v2 = it->v2;
        advance_two = st.has_v2 && gpos_value_nonzero(v2);
        return true;
    }
    if (ref.kind == GposSubRef::Kind::PairFmt2) {
        const auto& st = m_gpos_pair_fmt2[ref.index];
        if (st.cov.index(left) < 0) return false;
        const uint16_t c1 = st.class1.class_of(left);
        const uint16_t c2 = st.class2.class_of(right);
        if (c1 >= st.c1_count || c2 >= st.c2_count) return false;
        const std::size_t vsz1 = gpos_value_size(st.vf1);
        const std::size_t vsz2 = gpos_value_size(st.vf2);
        const std::size_t cell = static_cast<std::size_t>(st.matrix_offset) +
                                 (static_cast<std::size_t>(c1) * st.c2_count + c2) * (vsz1 + vsz2);
        if (st.vf1 != 0) read_gpos_value(cell, m_data.size(), st.vf1, v1);
        if (st.vf2 != 0) read_gpos_value(cell + vsz1, m_data.size(), st.vf2, v2);
        advance_two = (st.vf2 != 0) && gpos_value_nonzero(v2);
        return true;
    }
    return false;
}

bool TrueTypeFont::apply_gpos_lookup_at(uint16_t lookup_index,
                                        std::vector<ShapingGlyph>& run,
                                        std::size_t pos,
                                        bool is_rtl,
                                        bool kerning,
                                        bool check_feat_mask,
                                        uint32_t feat_mask,
                                        int depth,
                                        std::size_t& out_next_pos) const {
    (void)is_rtl;
    out_next_pos = pos + 1u;
    if (pos >= run.size() || lookup_index >= m_gpos_lookups.size()) return false;
    const GposLookup& lk = m_gpos_lookups[lookup_index];
    if (lk.subtables.empty()) return false;
    if ((check_feat_mask && (run[pos].feature_mask & feat_mask) == 0u) ||
        (run[pos].feature_mask & kSkipIgnorableBit) != 0u ||
        is_ignored_by_lookup(run[pos].glyph, lk.flag, lk.mark_filtering_set)) {
        return false;
    }

    const auto apply_value = [](const GposValue& v, ShapingGlyph& st) {
        st.x_offset += v.x_placement;
        st.y_offset += v.y_placement;
        st.x_advance += v.x_advance;
        st.y_advance += v.y_advance;
    };

    if (lk.type == 1) { // SinglePos
        for (const GposSubRef& ref : lk.subtables) {
            const auto& st = m_gpos_singles[ref.index];
            const int idx = st.cov.index(run[pos].glyph);
            if (idx < 0) continue;
            if (st.format == 1) {
                apply_value(st.single_val, run[pos]);
                return true;
            }
            if (st.format == 2 && static_cast<std::size_t>(idx) < st.vals.size()) {
                apply_value(st.vals[static_cast<std::size_t>(idx)], run[pos]);
                return true;
            }
        }
        return false;
    }

    if (lk.type == 2) { // PairPos
        if (!kerning && lk.feature == GposLookup::Feature::Kern) return false;
        const int32_t nx = next_unignored(run, pos, lk.flag, lk.mark_filtering_set);
        if (nx < 0) return false;
        const std::size_t j = static_cast<std::size_t>(nx);
        if (check_feat_mask && (run[j].feature_mask & feat_mask) == 0u) return false;
        for (const GposSubRef& ref : lk.subtables) {
            GposValue v1, v2;
            bool step_two = false;
            if (match_pair_subtable(ref, run[pos].glyph, run[j].glyph, v1, v2, step_two)) {
                apply_value(v1, run[pos]);
                apply_value(v2, run[j]);
                out_next_pos = step_two ? (j + 1u) : (pos + 1u);
                return true;
            }
        }
        return false;
    }

    if (lk.type == 3) { // Cursive Attachment
        const int32_t nx = next_unignored(run, pos, lk.flag, lk.mark_filtering_set);
        if (nx < 0) return false;
        const std::size_t j = static_cast<std::size_t>(nx);
        const bool rtl_lookup = (lk.flag & 0x0001u) != 0;
        for (const GposSubRef& ref : lk.subtables) {
            const auto& st = m_gpos_cursives[ref.index];
            const int ii = st.cov.index(run[pos].glyph);
            const int ji = st.cov.index(run[j].glyph);
            if (ii < 0 || ji < 0) continue;
            if (static_cast<std::size_t>(ii) >= st.records.size() ||
                static_cast<std::size_t>(ji) >= st.records.size()) {
                continue;
            }
            const auto& exit_anc = st.records[static_cast<std::size_t>(ii)].exit;
            const auto& entry_anc = st.records[static_cast<std::size_t>(ji)].entry;
            if (!exit_anc.present || !entry_anc.present) continue;

            if (rtl_lookup) {
                run[pos].cursive_chain = static_cast<int32_t>(j);
                run[pos].cursive_dy = static_cast<int32_t>(entry_anc.y) - exit_anc.y;
                run[pos].x_offset -= exit_anc.x;
                run[pos].x_advance -= exit_anc.x;
                run[j].x_advance = static_cast<int32_t>(entry_anc.x) + run[j].x_offset;
            } else {
                run[j].cursive_chain = static_cast<int32_t>(pos);
                run[j].cursive_dy = static_cast<int32_t>(exit_anc.y) - entry_anc.y;
                run[pos].x_advance = static_cast<int32_t>(exit_anc.x) + run[pos].x_offset;
                run[j].x_offset -= entry_anc.x;
                run[j].x_advance -= entry_anc.x;
            }
            return true;
        }
        return false;
    }

    if (lk.type == 4 || lk.type == 5) { // MarkToBase / MarkToLig
        if (pos == 0) return false;
        std::size_t j = pos;
        bool found_base = false;
        while (j > 0) {
            --j;
            if (is_mark_glyph(run[j].glyph) ||
                (run[j].feature_mask & (kSkipIgnorableBit | kSynthesizedMarkBit)) != 0u) {
                continue;
            }
            found_base = true;
            break;
        }
        if (!found_base || is_ignored_by_lookup(run[j].glyph, lk.flag, lk.mark_filtering_set)) {
            return false;
        }
        if (lk.type == 4) {
            // BaseCoverage, not GDEF's glyph class, decides whether this
            // non-mark glyph can be a MarkToBase target. Fonts may include
            // ligature-class glyphs here; lookup flags still apply above.
            for (const GposSubRef& ref : lk.subtables) {
                const auto& st = m_gpos_mark_base[ref.index];
                const int mi = st.mark_cov.index(run[pos].glyph);
                if (mi < 0 || static_cast<std::size_t>(mi) >= st.marks.size()) continue;
                const int bi = st.base_cov.index(run[j].glyph);
                if (bi < 0) continue;
                const GposMarkRecord& mrec = st.marks[static_cast<std::size_t>(mi)];
                if (!mrec.anchor.present || mrec.mark_class >= st.class_count) continue;
                const std::size_t bidx =
                    static_cast<std::size_t>(bi) * st.class_count + mrec.mark_class;
                if (bidx >= st.base_anchors.size() || !st.base_anchors[bidx].present) continue;
                run[pos].mark_base = static_cast<int32_t>(j);
                run[pos].cursive_dx = static_cast<int32_t>(st.base_anchors[bidx].x) - mrec.anchor.x;
                run[pos].cursive_dy = static_cast<int32_t>(st.base_anchors[bidx].y) - mrec.anchor.y;
                return true;
            }
            return false;
        }

        for (const GposSubRef& ref : lk.subtables) {
            const auto& st = m_gpos_mark_lig[ref.index];
            const int mi = st.mark_cov.index(run[pos].glyph);
            if (mi < 0 || static_cast<std::size_t>(mi) >= st.marks.size()) continue;
            const int li = st.lig_cov.index(run[j].glyph);
            if (li < 0 || static_cast<std::size_t>(li) >= st.lig_attaches.size()) continue;
            const GposMarkRecord& mrec = st.marks[static_cast<std::size_t>(mi)];
            if (!mrec.anchor.present || mrec.mark_class >= st.class_count) continue;
            const auto& attach = st.lig_attaches[static_cast<std::size_t>(li)];
            if (attach.component_count == 0) continue;

            GposAnchor lanc;
            if (run[j].lig_id != 0 && run[pos].lig_id == run[j].lig_id) {
                const uint16_t comp =
                    std::min<uint16_t>(run[pos].lig_comp, attach.component_count - 1u);
                const std::size_t idx =
                    static_cast<std::size_t>(comp) * st.class_count + mrec.mark_class;
                if (idx < attach.anchors.size()) lanc = attach.anchors[idx];
            } else {
                for (int comp = static_cast<int>(attach.component_count) - 1; comp >= 0; --comp) {
                    const std::size_t idx =
                        static_cast<std::size_t>(comp) * st.class_count + mrec.mark_class;
                    if (idx < attach.anchors.size() && attach.anchors[idx].present) {
                        lanc = attach.anchors[idx];
                        break;
                    }
                }
            }
            if (!lanc.present) continue;
            run[pos].mark_base = static_cast<int32_t>(j);
            run[pos].cursive_dx = static_cast<int32_t>(lanc.x) - mrec.anchor.x;
            run[pos].cursive_dy = static_cast<int32_t>(lanc.y) - mrec.anchor.y;
            return true;
        }
        return false;
    }

    if (lk.type == 6) { // MarkToMark
        if (pos == 0) return false;
        const int32_t pv = prev_unignored(run, pos, lk.flag, lk.mark_filtering_set);
        if (pv < 0) return false;
        const std::size_t j = static_cast<std::size_t>(pv);
        if (!is_mark_glyph(run[j].glyph) && (run[j].feature_mask & kSynthesizedMarkBit) == 0u) {
            return false;
        }
        if (run[pos].lig_id != 0 && run[j].lig_id == run[pos].lig_id &&
            run[pos].lig_comp != run[j].lig_comp) {
            return false;
        }
        for (const GposSubRef& ref : lk.subtables) {
            const auto& st = m_gpos_mark_mark[ref.index];
            const int m1i = st.mark1_cov.index(run[pos].glyph);
            if (m1i < 0 || static_cast<std::size_t>(m1i) >= st.mark1s.size()) continue;
            const int m2i = st.mark2_cov.index(run[j].glyph);
            if (m2i < 0) continue;
            const GposMarkRecord& mrec = st.mark1s[static_cast<std::size_t>(m1i)];
            if (!mrec.anchor.present || mrec.mark_class >= st.class_count) continue;
            const std::size_t m2idx =
                static_cast<std::size_t>(m2i) * st.class_count + mrec.mark_class;
            if (m2idx >= st.mark2_anchors.size() || !st.mark2_anchors[m2idx].present) continue;
            run[pos].mark_base = static_cast<int32_t>(j);
            run[pos].cursive_dx = static_cast<int32_t>(st.mark2_anchors[m2idx].x) - mrec.anchor.x;
            run[pos].cursive_dy = static_cast<int32_t>(st.mark2_anchors[m2idx].y) - mrec.anchor.y;
            return true;
        }
        return false;
    }

    if (lk.type == 7 || lk.type == 8) { // ContextPos / ChainContextPos
        for (const GposSubRef& ref : lk.subtables) {
            const auto& ctx = m_gpos_contexts[ref.index];
            std::vector<std::size_t> match_pos;
            const std::vector<OtfLookupRecord>* actions = nullptr;
            if (!match_context_subtable(ctx, run, pos, lk.flag, lk.mark_filtering_set,
                                        match_pos, actions)) {
                continue;
            }
            if (check_feat_mask) {
                bool mask_ok = true;
                for (std::size_t mp : match_pos) {
                    if ((run[mp].feature_mask & feat_mask) == 0u) {
                        mask_ok = false;
                        break;
                    }
                }
                if (!mask_ok) continue;
            }
            if (depth < 16 && actions) {
                for (const OtfLookupRecord& act : *actions) {
                    if (act.sequence_index >= match_pos.size()) continue;
                    const std::size_t target = match_pos[act.sequence_index];
                    std::size_t dummy_next = target + 1u;
                    apply_gpos_lookup_at(act.lookup_index, run, target, is_rtl, kerning,
                                         false, 0u, depth + 1, dummy_next);
                }
            }
            out_next_pos = match_pos.empty() ? (pos + 1u)
                                             : std::min(run.size(), match_pos.back() + 1u);
            return true;
        }
    }
    return false;
}

uint8_t TrueTypeFont::caps_feature_mask() const {
    if (m_caps_feature_cache >= 0) return static_cast<uint8_t>(m_caps_feature_cache);
    uint8_t bits = kCapsNone;
    // A feature is here when a lookup carries it: a `smcp` record with an empty
    // lookup list substitutes nothing, and synthesising is what a browser does
    // for that face as well.
    for (const GsubScriptPlan& plan : m_gsub_scripts) {
        // `lookups` is (lookup index, the features that ask for it).
        for (const auto& [lookup_index, feature_mask] : plan.lookups) {
            (void)lookup_index;
            if ((feature_mask & kGsubFeatSmcp) != 0u) bits |= kCapsSmallCaps;
            if ((feature_mask & kGsubFeatC2sc) != 0u) bits |= kCapsCapsToSmallCaps;
            if ((feature_mask & kGsubFeatPcap) != 0u) bits |= kCapsPetiteCaps;
            if ((feature_mask & kGsubFeatC2pc) != 0u) bits |= kCapsCapsToPetiteCaps;
            if ((feature_mask & kGsubFeatUnic) != 0u) bits |= kCapsUnicase;
            if ((feature_mask & kGsubFeatTitl) != 0u) bits |= kCapsTitlingCaps;
        }
    }
    m_caps_feature_cache = static_cast<int>(bits);
    return bits;
}

std::vector<TrueTypeFont::PositionedGlyph> TrueTypeFont::shape_glyphs(
    const std::vector<uint32_t>& original, bool kerning, bool visual_rtl,
    uint8_t ligature_flags, std::span<const uint32_t> pre_itemized_scripts,
    uint8_t caps_flags, std::span<const uint32_t> language_tags) const {
    std::vector<PositionedGlyph> result;
    if (!m_loaded || original.empty()) return result;

    auto combining_class = [](uint32_t cp) -> uint8_t {
        using namespace unicode::tables;
        const auto* r = std::lower_bound(kCccRanges, kCccRanges + kCccRangesCount,
            cp, [](const CccRange& range, uint32_t c) { return range.hi < c; });
        return r != kCccRanges + kCccRangesCount && r->lo <= cp ? r->ccc : 0;
    };
    // HarfBuzz `modified_combining_class` (`hb-unicode.hh:318`, `hb-unicode.cc:287`):
    // SBL Hebrew ordering (`CCC 10..26`), Arabic shadda/vowel ordering (`CCC 27..33`),
    // Telugu (`84 -> 4`, `91 -> 5`), Thai (`103 -> 3`), Tibetan (`130 -> 132`,
    // `132 -> 131`, `0x0F39 -> 127`, `0x0FC6 -> 254`), and Tai Tham (`0x1A60 -> 254`).
    auto modified_combining_class = [&](uint32_t cp) -> uint8_t {
        static constexpr uint8_t kHebrMap[17] = {
            22u, // 10: sheva
            15u, // 11: hataf segol
            16u, // 12: hataf patah
            17u, // 13: hataf qamats
            23u, // 14: hiriq
            18u, // 15: tsere
            19u, // 16: segol
            20u, // 17: patah
            21u, // 18: qamats & qamats qatan
            14u, // 19: holam & holam haser for vav
            24u, // 20: qubuts
            12u, // 21: dagesh
            25u, // 22: meteg
            13u, // 23: rafe
            10u, // 24: shin dot
            11u, // 25: sin dot
            26u, // 26: point varika (U+FB1E)
        };
        if (cp == 0x1A60u || cp == 0x0FC6u) return 254u;
        if (cp == 0x0F39u) return 127u;
        const uint8_t ccc = combining_class(cp);
        if (ccc >= 10u && ccc <= 26u) return kHebrMap[ccc - 10u];
        if (ccc >= 27u && ccc <= 32u) return static_cast<uint8_t>(ccc + 1u);
        if (ccc == 33u) return 27u;
        if (ccc == 84u) return 4u;
        if (ccc == 91u) return 5u;
        if (ccc == 103u) return 3u;
        if (ccc == 130u) return 132u;
        if (ccc == 132u) return 131u;
        return ccc;
    };
    // Cluster mark predicate (`_hb_ot_shape_normalize` cluster boundary):
    // nonzero-CCC marks plus non-Brahmic `CCC == 0` combining/enclosing marks
    // (`U+034F` CGJ, Cyrillic enclosing signs, Thaana vowels, Thai/Lao `Mn`
    // marks, `U+20DD..U+20E4`) and variation selectors.
    auto is_cluster_mark = [&](uint32_t cp) -> bool {
        return combining_class(cp) != 0u ||
               cp == 0x034Fu ||
               (cp >= 0x0488u && cp <= 0x0489u) ||
               (cp >= 0x07A6u && cp <= 0x07B0u) ||
               is_thai_lao_nonspacing_mark(cp) ||
               (cp >= 0x20DDu && cp <= 0x20E0u) ||
               (cp >= 0x20E2u && cp <= 0x20E4u) ||
               (cp >= 0xA670u && cp <= 0xA672u) ||
               is_variation_selector(cp);
    };
    // The Indic normalizer needs General_Category=Mark, including CCC=0
    // matras and selectors, not GDEF glyph classes or grapheme continuations
    // such as ZWJ / emoji modifiers / tags / halfwidth sound marks.
    auto is_indic_normalization_mark = [](uint32_t cp) -> bool {
        return is_grapheme_continuation(cp) && cp != 0x200Du &&
               !(cp >= 0xFF9Eu && cp <= 0xFF9Fu) &&
               !(cp >= 0x1F3FBu && cp <= 0x1F3FFu) &&
               !(cp >= 0xE0020u && cp <= 0xE007Fu);
    };
    auto is_synthesized_nonspacing_mark = [&](uint32_t cp) -> bool {
        if (is_default_ignorable(cp)) return false;
        return is_thai_lao_nonspacing_mark(cp) ||
               combining_class(cp) != 0u ||
               (cp >= 0x0300u && cp <= 0x036Fu) ||
               (cp >= 0x1AB0u && cp <= 0x1AFFu) ||
               (cp >= 0x1DC0u && cp <= 0x1DFFu) ||
               (cp >= 0x20D0u && cp <= 0x20DCu) ||
               cp == 0x20E1u ||
               (cp >= 0x20E5u && cp <= 0x20F0u) ||
               (cp >= 0xFE20u && cp <= 0xFE2Fu);
    };
    int cached_has_thai_gsub = -1;
    auto has_thai_gsub_script = [&]() -> bool {
        if (cached_has_thai_gsub >= 0) return cached_has_thai_gsub != 0;
        for (const auto& plan : m_gsub_scripts) {
            if (plan.script_tag == kTagThai) {
                cached_has_thai_gsub = 1;
                return true;
            }
        }
        uint32_t gsub_off = 0, gsub_len = 0;
        if (!find_table("GSUB", gsub_off, gsub_len) || gsub_len < 10u) {
            cached_has_thai_gsub = 0;
            return false;
        }
        const std::size_t table_end = static_cast<std::size_t>(gsub_off) + gsub_len;
        if (table_end > m_data.size()) {
            cached_has_thai_gsub = 0;
            return false;
        }
        const std::size_t script_list =
            static_cast<std::size_t>(gsub_off) + read_u16_be(m_data, gsub_off + 4u);
        if (script_list + 2u > table_end) {
            cached_has_thai_gsub = 0;
            return false;
        }
        const uint16_t scnt = read_u16_be(m_data, script_list);
        for (uint16_t si = 0; si < scnt; ++si) {
            const std::size_t rec = script_list + 2u + 6u * static_cast<std::size_t>(si);
            if (rec + 6u > table_end) break;
            if (read_u32_be(m_data, rec) == kTagThai) {
                cached_has_thai_gsub = 1;
                return true;
            }
        }
        cached_has_thai_gsub = 0;
        return false;
    };
    int cached_has_gpos = -1;
    auto has_gpos_table = [&]() -> bool {
        if (cached_has_gpos >= 0) return cached_has_gpos != 0;
        if (!m_gpos_scripts.empty() || !m_gpos_lookups.empty()) {
            cached_has_gpos = 1;
            return true;
        }
        uint32_t gpos_off = 0, gpos_len = 0;
        cached_has_gpos = (find_table("GPOS", gpos_off, gpos_len) && gpos_len >= 10u) ? 1 : 0;
        return cached_has_gpos != 0;
    };
    // UTR #53 Modifier Combining Marks (MCM): move to the front of an Arabic
    // mark span (before shadda and vowels) without crossing equal-CCC non-MCM
    // marks such as U+0653 MADDAH ABOVE or U+0656 SUBSCRIPT ALEF.
    auto is_arabic_modifier_combining_mark = [](uint32_t cp) -> bool {
        switch (cp) {
        case 0x0654u:
        case 0x0655u:
        case 0x0658u:
        case 0x06DCu:
        case 0x06E3u:
        case 0x06E7u:
        case 0x06E8u:
        case 0x08CAu:
        case 0x08CBu:
        case 0x08CDu:
        case 0x08CEu:
        case 0x08CFu:
        case 0x08D3u:
        case 0x08F3u:
            return true;
        default:
            return false;
        }
    };
    bool has_hebrew_gpos_mark = false;
    if (const GposScriptPlan* hebr_gpos = find_gpos_script(kTagHebr)) {
        for (const auto& entry : hebr_gpos->lookups) {
            if (entry.feature == GposLookup::Feature::Mark) {
                has_hebrew_gpos_mark = true;
                break;
            }
        }
    }
    auto compose_hebrew_fallback = [](uint32_t a, uint32_t b) -> uint32_t {
        static constexpr uint16_t kDageshForms[27] = {
            0xFB30u, // 05D0 ALEF
            0xFB31u, // 05D1 BET
            0xFB32u, // 05D2 GIMEL
            0xFB33u, // 05D3 DALET
            0xFB34u, // 05D4 HE
            0xFB35u, // 05D5 VAV
            0xFB36u, // 05D6 ZAYIN
            0x0000u, // 05D7 HET
            0xFB38u, // 05D8 TET
            0xFB39u, // 05D9 YOD
            0xFB3Au, // 05DA FINAL KAF
            0xFB3Bu, // 05DB KAF
            0xFB3Cu, // 05DC LAMED
            0x0000u, // 05DD FINAL MEM
            0xFB3Eu, // 05DE MEM
            0x0000u, // 05DF FINAL NUN
            0xFB40u, // 05E0 NUN
            0xFB41u, // 05E1 SAMEKH
            0x0000u, // 05E2 AYIN
            0xFB43u, // 05E3 FINAL PE
            0xFB44u, // 05E4 PE
            0x0000u, // 05E5 FINAL TSADI
            0xFB46u, // 05E6 TSADI
            0xFB47u, // 05E7 QOF
            0xFB48u, // 05E8 RESH
            0xFB49u, // 05E9 SHIN
            0xFB4Au, // 05EA TAV
        };
        switch (b) {
        case 0x05B4u: return (a == 0x05D9u) ? 0xFB1Du : 0u;
        case 0x05B7u:
            if (a == 0x05F2u) return 0xFB1Fu;
            if (a == 0x05D0u) return 0xFB2Eu;
            return 0u;
        case 0x05B8u: return (a == 0x05D0u) ? 0xFB2Fu : 0u;
        case 0x05B9u: return (a == 0x05D5u) ? 0xFB4Bu : 0u;
        case 0x05BCu:
            if (a >= 0x05D0u && a <= 0x05EAu) return kDageshForms[a - 0x05D0u];
            if (a == 0xFB2Au) return 0xFB2Cu;
            if (a == 0xFB2Bu) return 0xFB2Du;
            return 0u;
        case 0x05BFu:
            if (a == 0x05D1u) return 0xFB4Cu;
            if (a == 0x05DBu) return 0xFB4Du;
            if (a == 0x05E4u) return 0xFB4Eu;
            return 0u;
        case 0x05C1u:
            if (a == 0x05E9u) return 0xFB2Au;
            if (a == 0xFB49u) return 0xFB2Cu;
            return 0u;
        case 0x05C2u:
            if (a == 0x05E9u) return 0xFB2Bu;
            if (a == 0xFB49u) return 0xFB2Du;
            return 0u;
        default:
            return 0u;
        }
    };
    // Unicode 17.0 1-step canonical binary decomposition (`hb_ucd_decompose`):
    // recovers exact UCD `(a, b)` (`b == 0` for singletons) from `kCanonDecomp`
    // + `kComposePairs`, handling the 29 Unicode 17.0 CompositionExclusions
    // singletons and 3-leaf Hebrew/Musical entries.
    auto decompose_one_step = [](uint32_t cp, uint32_t& a, uint32_t& b) -> bool {
        switch (cp) {
        case 0x1F71u: a = 0x03ACu; b = 0u; return true;
        case 0x1F73u: a = 0x03ADu; b = 0u; return true;
        case 0x1F75u: a = 0x03AEu; b = 0u; return true;
        case 0x1F77u: a = 0x03AFu; b = 0u; return true;
        case 0x1F79u: a = 0x03CCu; b = 0u; return true;
        case 0x1F7Bu: a = 0x03CDu; b = 0u; return true;
        case 0x1F7Du: a = 0x03CEu; b = 0u; return true;
        case 0x1FBBu: a = 0x0386u; b = 0u; return true;
        case 0x1FC9u: a = 0x0388u; b = 0u; return true;
        case 0x1FCBu: a = 0x0389u; b = 0u; return true;
        case 0x1FD3u: a = 0x0390u; b = 0u; return true;
        case 0x1FDBu: a = 0x038Au; b = 0u; return true;
        case 0x1FE3u: a = 0x03B0u; b = 0u; return true;
        case 0x1FEBu: a = 0x038Eu; b = 0u; return true;
        case 0x1FEEu: a = 0x0385u; b = 0u; return true;
        case 0x1FF9u: a = 0x038Cu; b = 0u; return true;
        case 0x1FFBu: a = 0x038Fu; b = 0u; return true;
        case 0x212Bu: a = 0x00C5u; b = 0u; return true;
        case 0xFB2Cu: a = 0xFB49u; b = 0x05C1u; return true;
        case 0xFB2Du: a = 0xFB49u; b = 0x05C2u; return true;
        case 0x1D160u: a = 0x1D15Fu; b = 0x1D16Eu; return true;
        case 0x1D161u: a = 0x1D15Fu; b = 0x1D16Fu; return true;
        case 0x1D162u: a = 0x1D15Fu; b = 0x1D170u; return true;
        case 0x1D163u: a = 0x1D15Fu; b = 0x1D171u; return true;
        case 0x1D164u: a = 0x1D15Fu; b = 0x1D172u; return true;
        case 0x1D1BDu: a = 0x1D1BBu; b = 0x1D16Eu; return true;
        case 0x1D1BEu: a = 0x1D1BBu; b = 0x1D16Fu; return true;
        case 0x1D1BFu: a = 0x1D1BCu; b = 0x1D16Eu; return true;
        case 0x1D1C0u: a = 0x1D1BCu; b = 0x1D16Fu; return true;
        default: break;
        }
        using namespace unicode::tables;
        const auto* entry = std::lower_bound(kCanonDecomp, kCanonDecomp + kCanonDecompCount,
            cp, [](const DecompEntry& d, uint32_t c) { return d.cp < c; });
        if (entry == kCanonDecomp + kCanonDecompCount || entry->cp != cp || entry->len == 0u) {
            return false;
        }
        if (entry->len == 1u) {
            a = kDecompPool[entry->offset];
            b = 0u;
            return true;
        }
        uint32_t cur = kDecompPool[entry->offset];
        for (unsigned j = 1u; j + 1u < entry->len; ++j) {
            const uint64_t key = (uint64_t(cur) << 21) | kDecompPool[entry->offset + j];
            const auto* pair = std::lower_bound(kComposePairs, kComposePairs + kComposePairsCount,
                key, [](const ComposePair& p, uint64_t k) { return p.key < k; });
            if (pair == kComposePairs + kComposePairsCount || pair->key != key) return false;
            cur = pair->composite;
        }
        a = cur;
        b = kDecompPool[entry->offset + entry->len - 1u];
        return true;
    };
    // HarfBuzz `decompose` (`hb-ot-shape-normalize.cc:97-137`): checks `b` glyph
    // coverage first, short-circuits `[a]`/`[a, b]` when `shortest && has_a`,
    // otherwise recurses on `a` (`shortest = false`) and falls back to `[a]`/`[a, b]`
    // when leaf recursion fails (`has_a` partial decomposition).
    auto decompose_codepoint = [&](auto& self, uint32_t cp, bool shortest,
                                   std::vector<uint32_t>& out, unsigned depth) -> bool {
        if (out.size() >= 32u || depth > 16u) return false;
        uint32_t a = 0u;
        uint32_t b = 0u;
        if (!decompose_one_step(cp, a, b)) return false;
        if (b != 0u && glyph_index(b) == 0) return false;
        const bool has_a = glyph_index(a) != 0;
        if (shortest && has_a) {
            out.push_back(a);
            if (b != 0u) out.push_back(b);
            return true;
        }
        const std::size_t saved = out.size();
        if (self(self, a, false, out, depth + 1u)) {
            if (b != 0u) {
                if (out.size() >= 32u) {
                    out.resize(saved);
                    return false;
                }
                out.push_back(b);
            }
            return true;
        }
        out.resize(saved);
        if (has_a) {
            out.push_back(a);
            if (b != 0u) out.push_back(b);
            return true;
        }
        return false;
    };

    const std::vector<uint32_t> computed_scripts =
        (pre_itemized_scripts.size() == original.size())
            ? std::vector<uint32_t>{}
            : itemize_codepoint_scripts(original);
    const std::span<const uint32_t> original_scripts =
        (pre_itemized_scripts.size() == original.size())
            ? pre_itemized_scripts
            : std::span<const uint32_t>(computed_scripts);

    // HarfBuzz `hb_set_unicode_props` + `hb_form_clusters`
    // (`HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES`, `hb-ot-shape.cc:295-408`):
    // initialize 0-based codepoint cluster indices and merge UAX #29 grapheme
    // continuations (`Mn`/`Mc`/`Me` marks, `ZWJ` + `Extended_Pictographic`,
    // Regional Indicator pairs, Emoji modifiers, `U+FF9E..U+FF9F`, and Emoji
    // tag characters; excluding `U+200C` `ZWNJ`) within each script slice,
    // allowing default-ignorable continuation marks (such as `U+17B4..U+17B5`
    // and `U+180B..U+180F`) to continue the preceding cluster even after
    // script splitting.
    std::vector<uint32_t> orig_clusters(original.size());
    for (std::size_t i = 0; i < original.size(); ++i) {
        orig_clusters[i] = static_cast<uint32_t>(i);
    }
    std::vector<uint8_t> orig_cont(original.size(), 0u);
    for (std::size_t rs = 0; rs < original.size();) {
        const uint32_t script = original_scripts[rs];
        std::size_t re = rs + 1u;
        while (re < original.size() && original_scripts[re] == script) ++re;
        for (std::size_t i = rs; i < re; ++i) {
            const uint32_t u = original[i];
            if (u < 0x80u) continue;
            if (u == 0x200Du) {
                orig_cont[i] = 1u;
                if (i + 1u < re && is_extended_pictographic(original[i + 1u])) {
                    ++i;
                    orig_cont[i] = 1u;
                }
            } else if (i > rs && u >= 0x1F1E6u && u <= 0x1F1FFu) {
                if (original[i - 1u] >= 0x1F1E6u && original[i - 1u] <= 0x1F1FFu &&
                    !orig_cont[i - 1u]) {
                    orig_cont[i] = 1u;
                }
            } else if (is_grapheme_continuation(u) &&
                       (i > rs || is_default_ignorable(u))) {
                orig_cont[i] = 1u;
            }
        }
        rs = re;
    }
    for (std::size_t g = 0; g < original.size();) {
        std::size_t ge = g + 1u;
        while (ge < original.size() && orig_cont[ge]) ++ge;
        if (ge - g > 1u) {
            const uint32_t cmin = orig_clusters[g];
            for (std::size_t m = g + 1u; m < ge; ++m) orig_clusters[m] = cmin;
        }
        g = ge;
    }
    auto merge_orig_clusters = [&](std::size_t slice_lo, std::size_t slice_hi,
                                   std::size_t start, std::size_t end) {
        if (start >= end || end > slice_hi || start < slice_lo) return;
        uint32_t c = orig_clusters[start];
        for (std::size_t i = start + 1u; i < end; ++i) {
            c = std::min(c, orig_clusters[i]);
        }
        const uint32_t old_s = orig_clusters[start];
        const uint32_t old_e = orig_clusters[end - 1u];
        if (c != old_e) {
            while (end < slice_hi && orig_clusters[end] == old_e) ++end;
        }
        if (c != old_s) {
            while (start > slice_lo && orig_clusters[start - 1u] == old_s) --start;
        }
        for (std::size_t i = start; i < end; ++i) orig_clusters[i] = c;
    };

    // `_hb_ot_shaper_thai` (`preprocess_text_thai` + `do_thai_pua_shaping`) and
    // `_hb_ot_shaper_hangul` (`preprocess_text_hangul`): run per script slice
    // BEFORE `_hb_ot_shape_normalize`, retaining each slot's `prop_cp` Unicode
    // properties and optional Hangul jamo feature tag (`1=ljmo, 2=vjmo, 3=tjmo`).
    struct PreSlot {
        uint32_t cp;
        uint32_t prop_cp;
        uint32_t script;
        uint8_t hangul_feat{0};
        uint32_t cluster{0};
        uint16_t variation_glyph{0};
        bool indic_recompose{false};
        uint8_t indic_position{0xFF};
        uint32_t indic_syllable{0};
    };
    auto is_zero_width_hangul_char = [&](uint32_t cp) -> bool {
        const uint16_t gid = glyph_index(cp);
        if (gid == 0) return false;
        const uint16_t adv = (gid < m_advance_widths.size()) ? m_advance_widths[gid] : m_advance_widths[0];
        return adv == 0;
    };
    std::vector<PreSlot> pre;
    pre.reserve(original.size());
    for (std::size_t rs = 0; rs < original.size();) {
        const uint32_t script = original_scripts[rs];
        std::size_t re = rs + 1u;
        while (re < original.size() && original_scripts[re] == script) ++re;
        if (script == kTagHang) {
            const std::size_t hang_slice_start = pre.size();
            std::size_t start = pre.size();
            std::size_t end = start;
            for (std::size_t k = rs; k < re;) {
                const uint32_t u = original[k];
                if (is_hangul_tone(u)) {
                    const uint32_t tc = orig_clusters[k];
                    ++k;
                    if (start < end && end == pre.size()) {
                        pre.push_back({u, u, script, 0u, tc});
                        merge_slot_clusters(pre, hang_slice_start, start, pre.size());
                        const uint32_t merged_c = pre[start].cluster;
                        if (merged_c != tc) {
                            for (std::size_t kk = k; kk < re && orig_clusters[kk] == tc; ++kk) {
                                orig_clusters[kk] = merged_c;
                            }
                        }
                        if (!is_zero_width_hangul_char(u)) {
                            std::rotate(pre.begin() + static_cast<std::ptrdiff_t>(start),
                                        pre.end() - 1, pre.end());
                        }
                    } else if (glyph_index(0x25CCu) != 0) {
                        if (!is_zero_width_hangul_char(u)) {
                            pre.push_back({u, u, script, 0u, tc});
                            pre.push_back({0x25CCu, 0x25CCu, script, 0u, tc});
                        } else {
                            pre.push_back({0x25CCu, 0x25CCu, script, 0u, tc});
                            pre.push_back({u, u, script, 0u, tc});
                        }
                    } else {
                        pre.push_back({u, u, script, 0u, tc});
                    }
                    start = end = pre.size();
                    continue;
                }

                start = pre.size();
                if (is_hangul_l(u) && k + 1u < re) {
                    const uint32_t l = u;
                    const uint32_t v = original[k + 1u];
                    if (is_hangul_v(v)) {
                        uint32_t t = 0u;
                        uint32_t tindex = 0u;
                        if (k + 2u < re) {
                            t = original[k + 2u];
                            if (is_combining_hangul_t(t)) tindex = t - kHangulTBase;
                            else if (!is_hangul_t(t)) t = 0u;
                        }
                        const std::size_t consumed = t ? 3u : 2u;
                        merge_orig_clusters(rs, re, k, k + consumed);
                        const uint32_t sc = orig_clusters[k];
                        if (is_combining_hangul_l(l) && is_combining_hangul_v(v) &&
                            (t == 0u || tindex != 0u)) {
                            const uint32_t s = kHangulSBase +
                                               (l - kHangulLBase) * kHangulNCount +
                                               (v - kHangulVBase) * kHangulTCount + tindex;
                            if (glyph_index(s) != 0) {
                                pre.push_back({s, s, script, 0u, sc});
                                k += consumed;
                                end = start + 1u;
                                continue;
                            }
                        }
                        pre.push_back({l, l, script, 1u, sc});
                        pre.push_back({v, v, script, 2u, sc});
                        if (t) pre.push_back({t, t, script, 3u, sc});
                        k += consumed;
                        end = start + consumed;
                        continue;
                    }
                } else if (is_combined_hangul_s(u)) {
                    const bool has_glyph = glyph_index(u) != 0;
                    const uint32_t lindex = (u - kHangulSBase) / kHangulNCount;
                    const uint32_t nindex = (u - kHangulSBase) % kHangulNCount;
                    const uint32_t vindex = nindex / kHangulTCount;
                    const uint32_t tindex = nindex % kHangulTCount;
                    if (!tindex && k + 1u < re && is_combining_hangul_t(original[k + 1u])) {
                        const uint32_t new_s = u + (original[k + 1u] - kHangulTBase);
                        if (glyph_index(new_s) != 0) {
                            merge_orig_clusters(rs, re, k, k + 2u);
                            pre.push_back({new_s, new_s, script, 0u, orig_clusters[k]});
                            k += 2u;
                            end = start + 1u;
                            continue;
                        }
                    }
                    if (!has_glyph || (!tindex && k + 1u < re && is_hangul_t(original[k + 1u]))) {
                        const uint32_t decomposed[3] = {
                            kHangulLBase + lindex,
                            kHangulVBase + vindex,
                            kHangulTBase + tindex,
                        };
                        if (glyph_index(decomposed[0]) != 0 && glyph_index(decomposed[1]) != 0 &&
                            (!tindex || glyph_index(decomposed[2]) != 0)) {
                            const std::size_t consumed = (!tindex && has_glyph) ? 2u : 1u;
                            merge_orig_clusters(rs, re, k, k + consumed);
                            const uint32_t sc = orig_clusters[k];
                            std::size_t s_len = tindex ? 3u : 2u;
                            pre.push_back({decomposed[0], decomposed[0], script, 1u, sc});
                            pre.push_back({decomposed[1], decomposed[1], script, 2u, sc});
                            if (tindex) {
                                pre.push_back({decomposed[2], decomposed[2], script, 3u, sc});
                                ++k;
                            } else if (has_glyph) {
                                pre.push_back({original[k + 1u], original[k + 1u], script, 3u, sc});
                                k += 2u;
                                ++s_len;
                            } else {
                                ++k;
                            }
                            end = start + s_len;
                            continue;
                        }
                    }
                    pre.push_back({u, u, script, 0u, orig_clusters[k]});
                    ++k;
                    if (has_glyph) end = start + 1u;
                    continue;
                }

                pre.push_back({u, u, script, 0u, orig_clusters[k]});
                ++k;
            }
            rs = re;
            continue;
        }
        if (script != kTagThai && script != kTagLao) {
            for (std::size_t k = rs; k < re; ++k) {
                pre.push_back({original[k], original[k], script, 0u, orig_clusters[k]});
            }
            rs = re;
            continue;
        }

        const std::size_t slice_start = pre.size();
        for (std::size_t k = rs; k < re; ++k) {
            const uint32_t u = original[k];
            if ((u & ~0x0080u) != 0x0E33u) {
                pre.push_back({u, u, script, 0u, orig_clusters[k]});
                continue;
            }
            const uint32_t am_c = orig_clusters[k];
            const uint32_t nikhahit = u - 0x0E33u + 0x0E4Du;
            const uint32_t sara_aa = u - 1u;
            pre.push_back({nikhahit, nikhahit, script, 0u, am_c});
            pre.push_back({sara_aa, sara_aa, script, 0u, am_c});
            const std::size_t nik_idx = pre.size() - 2u;
            std::size_t start = nik_idx;
            while (start > slice_start && is_thai_lao_above_base_mark(pre[start - 1u].prop_cp)) {
                --start;
            }
            const std::size_t merge_from = (start > slice_start) ? (start - 1u) : start;
            merge_slot_clusters(pre, slice_start, merge_from, pre.size());
            const uint32_t merged_c = pre[merge_from].cluster;
            if (merged_c != am_c) {
                for (std::size_t kk = k + 1u; kk < re && orig_clusters[kk] == am_c; ++kk) {
                    orig_clusters[kk] = merged_c;
                }
            }
            if (start < nik_idx) {
                std::rotate(pre.begin() + static_cast<std::ptrdiff_t>(start),
                            pre.begin() + static_cast<std::ptrdiff_t>(nik_idx),
                            pre.begin() + static_cast<std::ptrdiff_t>(nik_idx + 1u));
            }
        }

        if (script == kTagThai && !has_thai_gsub_script()) {
            struct AboveEdge { ThaiAction action; uint8_t next_state; };
            struct BelowEdge { ThaiAction action; uint8_t next_state; };
            static constexpr uint8_t kThaiAboveStart[5] = {0u, 1u, 0u, 0u, 3u};
            static constexpr AboveEdge kThaiAboveState[4][3] = {
                {{ThaiAction::NOP, 3u}, {ThaiAction::NOP, 0u}, {ThaiAction::SD,  3u}},
                {{ThaiAction::SL,  2u}, {ThaiAction::NOP, 1u}, {ThaiAction::SDL, 2u}},
                {{ThaiAction::NOP, 3u}, {ThaiAction::NOP, 2u}, {ThaiAction::SL,  3u}},
                {{ThaiAction::NOP, 3u}, {ThaiAction::NOP, 3u}, {ThaiAction::NOP, 3u}},
            };
            static constexpr uint8_t kThaiBelowStart[5] = {0u, 0u, 1u, 2u, 2u};
            static constexpr BelowEdge kThaiBelowState[3][3] = {
                {{ThaiAction::NOP, 0u}, {ThaiAction::NOP, 2u}, {ThaiAction::NOP, 0u}},
                {{ThaiAction::NOP, 1u}, {ThaiAction::RD,  2u}, {ThaiAction::NOP, 1u}},
                {{ThaiAction::NOP, 2u}, {ThaiAction::SD,  2u}, {ThaiAction::NOP, 2u}},
            };
            auto resolve_thai_pua = [&](uint32_t u, ThaiAction action) -> uint32_t {
                uint16_t win_pua = 0u, mac_pua = 0u;
                if (!thai_pua_candidates(u, action, win_pua, mac_pua)) return u;
                if (glyph_index(win_pua) != 0) return win_pua;
                if (glyph_index(mac_pua) != 0) return mac_pua;
                return u;
            };

            uint8_t above_state = kThaiAboveStart[static_cast<uint8_t>(ThaiConsonantType::NotConsonant)];
            uint8_t below_state = kThaiBelowStart[static_cast<uint8_t>(ThaiConsonantType::NotConsonant)];
            std::size_t base = slice_start;
            for (std::size_t idx = slice_start; idx < pre.size(); ++idx) {
                const ThaiMarkType mt = get_thai_mark_type(pre[idx].cp);
                if (mt == ThaiMarkType::NotMark) {
                    const uint8_t ct = static_cast<uint8_t>(get_thai_consonant_type(pre[idx].cp));
                    above_state = kThaiAboveStart[ct];
                    below_state = kThaiBelowStart[ct];
                    base = idx;
                    continue;
                }
                const uint8_t mti = static_cast<uint8_t>(mt);
                const AboveEdge ae = kThaiAboveState[above_state][mti];
                const BelowEdge be = kThaiBelowState[below_state][mti];
                above_state = ae.next_state;
                below_state = be.next_state;
                const ThaiAction action = (ae.action != ThaiAction::NOP) ? ae.action : be.action;
                if (action == ThaiAction::RD) {
                    pre[base].cp = resolve_thai_pua(pre[base].cp, action);
                } else if (action != ThaiAction::NOP) {
                    pre[idx].cp = resolve_thai_pua(pre[idx].cp, action);
                }
            }
        }
        rs = re;
    }

    // Round 1 (`_hb_ot_shape_normalize`): per itemized script run (excluding
    // deferred `dev2` Indic two-part matra runs), scan clusters `[i, end)`.
    // Simple 1-char clusters keep covered glyphs and use `shortest = true` only
    // when missing; multi-char clusters without variation selectors decompose
    // every member (base and decomposable marks such as `U+0341`/`U+0344`) with
    // `shortest = false`, falling back to covered partial intermediates or the
    // original codepoint when leaf glyphs are absent.
    std::vector<PreSlot> input;
    input.reserve(pre.size());
    auto append_variation_cluster = [&](std::size_t start, std::size_t end) {
        for (std::size_t j = start; j < end; ++j) {
            PreSlot slot = pre[j];
            if (j + 1u < end && !is_variation_selector(slot.cp) &&
                is_variation_selector(pre[j + 1u].cp)) {
                const uint16_t gid = variation_glyph_index(slot.cp, pre[j + 1u].cp);
                if (gid) {
                    slot.variation_glyph = gid;
                    ++j; // A supported selector is consumed; unsupported ones stay ignorable.
                }
            }
            input.push_back(slot);
        }
    };
    for (std::size_t i = 0; i < pre.size();) {
        const uint32_t script = pre[i].script;
        if (script == kTagDev2) {
            // HarfBuzz 12.1 Indic: COMPOSED_DIACRITICS_NO_SHORT_CIRCUIT.
            // Even covered composites decompose, except U+0931 (Indic #779).
            // The normalizer's all_simple fast path is based on ORIGINAL marks,
            // not marks introduced by decomposition: without an original mark
            // after the first scalar, it does not recompose the resulting run.
            std::size_t end = i + 1u;
            bool recompose = false;
            while (end < pre.size() && pre[end].script == script) {
                recompose = recompose || is_indic_normalization_mark(pre[end].prop_cp);
                ++end;
            }
            const std::size_t first = input.size();
            for (std::size_t j = i; j < end;) {
                std::size_t ce = j + 1u;
                bool has_vs = is_variation_selector(pre[j].prop_cp);
                while (ce < end && is_indic_normalization_mark(pre[ce].prop_cp)) {
                    has_vs = has_vs || is_variation_selector(pre[ce].prop_cp);
                    ++ce;
                }
                // A variation cluster uses its cmap14 mapping, with no canonical
                // expansion (including default or unsupported selectors).
                if (has_vs) {
                    append_variation_cluster(j, ce);
                } else {
                    for (std::size_t k = j; k < ce; ++k) {
                        const PreSlot slot = pre[k];
                        std::vector<uint32_t> parts;
                        if (slot.cp == slot.prop_cp && slot.cp != 0x0931u &&
                            decompose_codepoint(decompose_codepoint, slot.cp, false, parts, 0u)) {
                            for (uint32_t p : parts) {
                                input.push_back({p, p, script, 0u, slot.cluster});
                            }
                        } else {
                            input.push_back(slot);
                        }
                    }
                }
                j = ce;
            }
            for (std::size_t k = first; k < input.size(); ++k) input[k].indic_recompose = recompose;
            i = end;
            continue;
        }
        std::size_t end = i + 1u;
        bool has_vs = is_variation_selector(pre[i].prop_cp);
        while (end < pre.size() && pre[end].script == script &&
               is_cluster_mark(pre[end].prop_cp)) {
            if (is_variation_selector(pre[end].prop_cp)) has_vs = true;
            ++end;
        }
        if (has_vs) {
            append_variation_cluster(i, end);
        } else if (end - i == 1u || script == kTagHang) {
            for (std::size_t j = i; j < end; ++j) {
                const PreSlot slot = pre[j];
                std::vector<uint32_t> parts;
                if (slot.cp == slot.prop_cp && glyph_index(slot.cp) == 0 &&
                    decompose_codepoint(decompose_codepoint, slot.cp, true, parts, 0u)) {
                    for (uint32_t p : parts) {
                        input.push_back({p, p, script, 0u, slot.cluster});
                    }
                } else if (slot.cp == slot.prop_cp && glyph_index(slot.cp) == 0 &&
                           (slot.cp == 0xFB2Cu || slot.cp == 0xFB2Du) && glyph_index(0x05BCu) != 0) {
                    const uint32_t shin_form = (slot.cp == 0xFB2Cu) ? 0xFB2Au : 0xFB2Bu;
                    if (glyph_index(shin_form) != 0) {
                        input.push_back({shin_form, shin_form, script, 0u, slot.cluster});
                        input.push_back({0x05BCu, 0x05BCu, script, 0u, slot.cluster});
                    } else {
                        input.push_back(slot);
                    }
                } else {
                    input.push_back(slot);
                }
            }
        } else {
            for (std::size_t j = i; j < end; ++j) {
                const PreSlot slot = pre[j];
                std::vector<uint32_t> parts;
                if (slot.cp == slot.prop_cp &&
                    decompose_codepoint(decompose_codepoint, slot.cp, false, parts, 0u)) {
                    for (uint32_t p : parts) {
                        input.push_back({p, p, script, 0u, slot.cluster});
                    }
                } else if (slot.cp == slot.prop_cp &&
                           (slot.cp == 0xFB2Cu || slot.cp == 0xFB2Du) &&
                           glyph_index(0x05BCu) != 0) {
                    const uint32_t shin_form = (slot.cp == 0xFB2Cu) ? 0xFB2Au : 0xFB2Bu;
                    if (glyph_index(shin_form) != 0) {
                        input.push_back({shin_form, shin_form, script, 0u, slot.cluster});
                        input.push_back({0x05BCu, 0x05BCu, script, 0u, slot.cluster});
                    } else {
                        input.push_back(slot);
                    }
                } else {
                    input.push_back(slot);
                }
            }
        }
        i = end;
    }

    // Round 2: order nonzero-modified-class mark spans across all normalized
    // scripts, plus script-specific `reorder_marks`
    // hooks for Arabic (UTR #53 MCM promotion) and Hebrew (meteg swap).
    // Equal classes stay stable and starters / U+034F CGJ (CCC 0) are barriers.
    std::vector<uint8_t> effective_class(input.size(), 0);
    for (std::size_t i = 0; i < input.size(); ++i) {
        effective_class[i] = modified_combining_class(input[i].prop_cp);
    }
    std::size_t round2_slice_start = 0;
    for (std::size_t i = 0; i < input.size();) {
        const uint32_t script = input[i].script;
        if (i == 0 || input[i - 1u].script != script) round2_slice_start = i;
        if (!effective_class[i]) {
            ++i;
            continue;
        }
        std::size_t end = i + 1u;
        while (end < input.size() && input[end].script == script && effective_class[end]) ++end;
        // Keep Indic normalization bounded as in HB_OT_SHAPE_MAX_COMBINING_MARKS.
        // Other scripts retain their existing normalization policy here.
        if (script == kTagDev2 && end - i > 32u) {
            i = end;
            continue;
        }
        // HarfBuzz `hb_buffer_t::sort` (`hb-buffer.cc:592-614`): stable insertion
        // sort that merges clusters `[q, p + 1)` only when out-of-order marks move.
        for (std::size_t p = i + 1u; p < end; ++p) {
            std::size_t q = p;
            while (q > i && effective_class[p] < effective_class[q - 1u]) {
                --q;
            }
            if (q == p) continue;
            merge_slot_clusters(input, round2_slice_start, q, p + 1u);
            const PreSlot saved_slot = input[p];
            const uint8_t saved_cls = effective_class[p];
            for (std::size_t m = p; m > q; --m) {
                input[m] = input[m - 1u];
                effective_class[m] = effective_class[m - 1u];
            }
            input[q] = saved_slot;
            effective_class[q] = saved_cls;
        }
        if (script == kTagArab) {
            std::size_t start = i;
            std::size_t m = start;
            for (const uint8_t cc : {uint8_t(220), uint8_t(230)}) {
                while (m < end && effective_class[m] < cc) ++m;
                if (m == end) break;
                if (effective_class[m] > cc) continue;
                std::size_t j = m;
                while (j < end && effective_class[j] == cc &&
                       is_arabic_modifier_combining_mark(input[j].prop_cp)) {
                    ++j;
                }
                if (m == j) continue;
                if (start < m) {
                    merge_slot_clusters(input, round2_slice_start, start, j);
                }
                std::rotate(input.begin() + start, input.begin() + m, input.begin() + j);
                std::rotate(effective_class.begin() + start, effective_class.begin() + m,
                            effective_class.begin() + j);
                const uint8_t new_cc = (cc == 220u) ? 25u : 26u;
                const std::size_t next_start = start + (j - m);
                for (std::size_t k = start; k < next_start; ++k) effective_class[k] = new_cc;
                start = next_start;
                m = j;
            }
        } else if (script == kTagHebr) {
            for (std::size_t k = i + 2; k < end; ++k) {
                const uint8_t c0 = effective_class[k - 2];
                const uint8_t c1 = effective_class[k - 1];
                const uint8_t c2 = effective_class[k];
                if ((c0 == 20u || c0 == 21u) &&
                    (c1 == 22u || c1 == 23u) &&
                    (c2 == 25u || c2 == 220u)) {
                    merge_slot_clusters(input, round2_slice_start, k - 1u, k + 1u);
                    std::swap(input[k - 1], input[k]);
                    std::swap(effective_class[k - 1], effective_class[k]);
                    break;
                }
            }
        }
        i = end;
    }

    // Indic pre-base matras are reordered by the Indic shaper, not by the
    // Unicode normalizer.  Keep this pass deliberately bounded to Dev2's two
    // pre-base matras (U+093F and U+094E).  In particular, do not invent
    // decompositions for the visually two-part vowel signs: their left/right
    // forms are font GSUB substitutions, which are a separate shaping track.
    // The scanner below only finds the syllable boundaries needed to avoid
    // moving a matra across a terminal halant or another script's text.
    auto dev2_consonant = [](uint32_t cp) -> bool {
        return (cp >= 0x0915u && cp <= 0x0939u) ||
               (cp >= 0x0958u && cp <= 0x095Fu) ||
               (cp >= 0x0978u && cp <= 0x097Fu);
    };
    auto dev2_vowel = [](uint32_t cp) -> bool {
        return (cp >= 0x0904u && cp <= 0x0914u) ||
               cp == 0x0960u || cp == 0x0961u ||
               (cp >= 0x0972u && cp <= 0x0977u);
    };
    auto dev2_starter = [&](uint32_t cp) -> bool {
        return dev2_consonant(cp) || dev2_vowel(cp) || cp == 0x0931u || cp == 0x25CCu;
    };
    auto dev2_pre_matra = [](uint32_t cp) -> bool {
        return cp == 0x093Fu || cp == 0x094Eu;
    };
    auto dev2_matra = [&](uint32_t cp) -> bool {
        return dev2_pre_matra(cp) ||
               (cp >= 0x093Eu && cp <= 0x094Cu) || cp == 0x094Fu ||
               (cp >= 0x0955u && cp <= 0x0957u) ||
               (cp >= 0x0962u && cp <= 0x0963u);
    };
    auto dev2_joiner = [](uint32_t cp) -> bool {
        return cp == 0x200Cu || cp == 0x200Du;
    };
    auto dev2_nukta = [](uint32_t cp) -> bool { return cp == 0x093Cu; };
    auto dev2_virama = [](uint32_t cp) -> bool { return cp == 0x094Du; };
    auto dev2_modifier = [](uint32_t cp) -> bool {
        return (cp >= 0x0900u && cp <= 0x0903u) ||
               (cp >= 0x0951u && cp <= 0x0954u);
    };

    struct IndicChunk {
        std::size_t start;
        std::size_t end;
        bool terminal_zwnj;
    };
    std::vector<IndicChunk> indic_chunks;
    for (std::size_t slice_start = 0; slice_start < input.size();) {
        if (input[slice_start].script != kTagDev2) {
            ++slice_start;
            continue;
        }
        std::size_t slice_end = slice_start + 1u;
        while (slice_end < input.size() && input[slice_end].script == kTagDev2) ++slice_end;
        std::size_t i = slice_start;
        while (i < slice_end) {
            if (!dev2_starter(input[i].prop_cp)) {
                ++i;
                continue;
            }
            const std::size_t start = i++;
            while (i < slice_end &&
                   (dev2_nukta(input[i].prop_cp) || dev2_joiner(input[i].prop_cp))) ++i;
            bool terminated = false;
            while (i < slice_end) {
                std::size_t j = i;
                while (j < slice_end && dev2_joiner(input[j].prop_cp)) ++j;
                if (j >= slice_end || !dev2_virama(input[j].prop_cp)) break;
                ++j;
                if (j < slice_end && input[j].prop_cp == 0x200Du) ++j;
                while (j < slice_end && dev2_nukta(input[j].prop_cp)) ++j;
                if (j < slice_end && dev2_consonant(input[j].prop_cp)) {
                    i = j + 1u;
                    while (i < slice_end &&
                           (dev2_nukta(input[i].prop_cp) || dev2_joiner(input[i].prop_cp))) ++i;
                    continue;
                }
                i = j;
                if (i < slice_end && dev2_joiner(input[i].prop_cp)) ++i;
                terminated = true;
                break;
            }
            if (!terminated) {
                while (i < slice_end) {
                    std::size_t j = i;
                    while (j < slice_end && dev2_joiner(input[j].prop_cp)) ++j;
                    if (j >= slice_end || !dev2_matra(input[j].prop_cp)) break;
                    ++j;
                    if (j < slice_end && dev2_nukta(input[j].prop_cp)) ++j;
                    if (j < slice_end && dev2_virama(input[j].prop_cp)) ++j;
                    i = j;
                }
                while (i < slice_end && dev2_modifier(input[i].prop_cp)) ++i;
            }
            indic_chunks.push_back({start, i,
                i >= start + 3u && input[i - 1u].prop_cp == 0x200Cu &&
                input[i - 2u].prop_cp == 0x094Du});
            if (i == start) ++i;
        }
        slice_start = slice_end;
    }

    // These are the visual positions from hb-ot-shaper-indic.hh.  Inactive
    // slots retain 0xFF and are never considered by the final reorder.
    constexpr uint8_t ind_pos_start = 0u;
    constexpr uint8_t ind_pos_pre_m = 2u;
    constexpr uint8_t ind_pos_pre_c = 3u;
    constexpr uint8_t ind_pos_base = 4u;
    constexpr uint8_t ind_pos_below = 8u;
    constexpr uint8_t ind_pos_after_sub = 9u;
    constexpr uint8_t ind_pos_smvd = 13u;
    constexpr uint8_t ind_pos_end = 14u;

    // Initial Indic reordering: stable-sort the visual positions, then reverse
    // the left-matra sequence while restoring nukta/other attached marks.  Do
    // this only for syllables that actually contain a pre-base matra after the
    // base; unrelated Dev2 clusters keep their existing behavior.
    // HarfBuzz uses the old Indic script fallback when the face has no actual
    // `dev2` script.  DFLT/deva GSUB plans are old-spec fonts too, even when
    // they have lookups.  Its initial reorder merges a virama-terminated
    // syllable through ZWNJ; the cluster helper also extends through a
    // following matra that shared ZWNJ's grapheme cluster.  That merge is
    // deferred until after early GSUB, because ccmp can remove the halant.
    const GsubScriptPlan* dev2_gsub = find_gsub_script(kTagDev2);
    const bool dev2_old_spec = !dev2_gsub || dev2_gsub->script_tag != kTagDev2;
    std::vector<uint8_t> indic_fallback(indic_chunks.size() + 1u, 0u);
    for (std::size_t ci = indic_chunks.size(); ci-- > 0;) {
        const IndicChunk chunk = indic_chunks[ci];
        const std::size_t start = chunk.start, end = chunk.end;
        const uint32_t syllable_id = static_cast<uint32_t>(ci + 1u);
        for (std::size_t p = start; p < end; ++p) input[p].indic_syllable = syllable_id;
        if (dev2_old_spec && chunk.terminal_zwnj) indic_fallback[syllable_id] = 1u;
        std::size_t base = end;
        for (std::size_t p = end; p-- > start;) {
            const uint32_t cp = input[p].prop_cp;
            if (dev2_consonant(cp) || cp == 0x0931u || dev2_vowel(cp) || cp == 0x25CCu) {
                base = p;
                break;
            }
            if (p > start && cp == 0x200Du && dev2_virama(input[p - 1u].prop_cp)) break;
        }
        if (base == end) continue;

        struct MatraUnit { std::size_t begin; std::size_t end; };
        std::vector<MatraUnit> units;
        for (std::size_t p = base + 1u; p < end; ++p) {
            if (!dev2_pre_matra(input[p].prop_cp)) continue;
            std::size_t q = p + 1u;
            while (q < end && dev2_nukta(input[q].prop_cp)) ++q;
            units.push_back({p, q});
            p = q - 1u;
        }
        if (units.empty()) continue;

        auto initial_position = [&](uint32_t cp) -> uint8_t {
            if (dev2_pre_matra(cp)) return ind_pos_pre_m;
            if (dev2_consonant(cp) || dev2_vowel(cp) || cp == 0x0931u || cp == 0x25CCu)
                return ind_pos_base;
            if (dev2_virama(cp)) return ind_pos_below;
            if (dev2_matra(cp)) return ind_pos_after_sub;
            if (dev2_modifier(cp)) return ind_pos_smvd;
            return ind_pos_end;
        };
        for (std::size_t p = start; p < end; ++p) {
            input[p].indic_position = initial_position(input[p].prop_cp);
        }
        for (std::size_t p = start; p < base; ++p)
            input[p].indic_position = std::min<uint8_t>(ind_pos_pre_c, input[p].indic_position);
        input[base].indic_position = ind_pos_base;

        // Attach joiners, nukta and halant to the preceding visual position.
        // The special halant rule keeps a halant from travelling with a
        // left matra when it belongs to the preceding consonant instead.
        uint8_t last_position = ind_pos_start;
        for (std::size_t p = start; p < end; ++p) {
            const uint32_t cp = input[p].prop_cp;
            if (dev2_joiner(cp) || dev2_nukta(cp) || dev2_virama(cp)) {
                input[p].indic_position = last_position;
                if (dev2_virama(cp) && last_position == ind_pos_pre_m) {
                    for (std::size_t j = p; j > start; --j) {
                        if (input[j - 1u].indic_position != ind_pos_pre_m) {
                            input[p].indic_position = input[j - 1u].indic_position;
                            break;
                        }
                    }
                }
            } else if (input[p].indic_position != ind_pos_smvd) {
                last_position = input[p].indic_position;
            }
        }

        std::vector<std::size_t> order;
        order.reserve(end - start);
        for (std::size_t p = start; p < end; ++p) order.push_back(p);
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            return input[a].indic_position < input[b].indic_position;
        });
        std::vector<PreSlot> sorted;
        std::vector<uint8_t> sorted_class;
        sorted.reserve(order.size());
        sorted_class.reserve(order.size());
        for (const std::size_t p : order) {
            sorted.push_back(input[p]);
            sorted_class.push_back(effective_class[p]);
        }
        std::size_t first_left = sorted.size(), last_left = sorted.size();
        for (std::size_t p = 0; p < sorted.size(); ++p) {
            if (sorted[p].indic_position == ind_pos_base) break;
            if (sorted[p].indic_position == ind_pos_pre_m) {
                if (first_left == sorted.size()) first_left = p;
                last_left = p;
            }
        }
        auto reverse_sorted = [&](std::size_t a, std::size_t b) {
            std::reverse(sorted.begin() + static_cast<std::ptrdiff_t>(a),
                         sorted.begin() + static_cast<std::ptrdiff_t>(b));
            std::reverse(sorted_class.begin() + static_cast<std::ptrdiff_t>(a),
                         sorted_class.begin() + static_cast<std::ptrdiff_t>(b));
        };
        if (first_left < last_left) {
            reverse_sorted(first_left, last_left + 1u);
            std::size_t a = first_left;
            for (std::size_t p = a; p <= last_left; ++p) {
                if (dev2_matra(sorted[p].prop_cp)) {
                    reverse_sorted(a, p + 1u);
                    a = p + 1u;
                }
            }
        }
        for (std::size_t p = 0; p < sorted.size(); ++p) {
            input[start + p] = sorted[p];
            effective_class[start + p] = sorted_class[p];
        }
    }

    // HarfBuzz `hb-ot-shape-normalize.cc` (#554): a U+034F CGJ that did NOT
    // prevent any mark reordering (`0 < i < n - 1` and either the next char is
    // class 0 or `cc[i - 1] <= cc[i + 1]`) is unhidden so GSUB ligatures can
    // skip across it, whereas a CGJ that prevented reordering stays non-skippable
    // during GSUB. Evaluate before Round 3 recomposition consumes `input[i - 1]`.
    std::vector<uint8_t> cgj_blocks_gsub(input.size(), 0);
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i].cp != 0x034Fu) continue;
        const bool unhide = (i > 0 && i + 1 < input.size()) &&
                            (effective_class[i + 1] == 0u ||
                             effective_class[i - 1] <= effective_class[i + 1]);
        if (!unhide) cgj_blocks_gsub[i] = 1u;
    }

    // Round 3: font-aware starter + mark recomposition across all normalized
    // scripts (`COMPOSED_DIACRITICS`). An intervening unconsumed mark blocks
    // when its effective class is equal or greater; lower classes may be crossed.
    // Hebrew presentation forms are Excluded from Unicode NFC, so
    // `compose_hebrew_fallback` runs only when the face has no `hebr` GPOS `mark`.
    std::vector<uint32_t> codepoints;
    std::vector<uint32_t> codepoint_prop_cps;
    std::vector<uint32_t> scripts;
    std::vector<uint8_t> codepoint_cgj_blocks;
    std::vector<uint8_t> codepoint_hangul_feats;
    std::vector<uint32_t> codepoint_clusters;
    std::vector<uint16_t> codepoint_variation_glyphs;
    std::vector<uint8_t> codepoint_indic_positions;
    std::vector<uint32_t> codepoint_indic_syllables;
    codepoint_variation_glyphs.reserve(input.size());
    codepoint_indic_positions.reserve(input.size());
    codepoint_indic_syllables.reserve(input.size());
    codepoints.reserve(input.size());
    codepoint_prop_cps.reserve(input.size());
    scripts.reserve(input.size());
    codepoint_cgj_blocks.reserve(input.size());
    codepoint_hangul_feats.reserve(input.size());
    codepoint_clusters.reserve(input.size());
    const std::size_t no_starter = input.size();
    std::size_t starter = no_starter;
    uint8_t last_class = 0;
    uint32_t starter_script = 0;
    for (std::size_t i = 0; i < input.size(); ++i) {
        const uint8_t cls = effective_class[i];
        const uint32_t script = input[i].script;
        bool composed = false;
        const bool indic = script == kTagDev2;
        const bool composable_mark = indic
            ? (input[i].indic_recompose && is_indic_normalization_mark(input[i].prop_cp))
            : cls != 0u;
        if (starter != no_starter && composable_mark && script == starter_script &&
            (last_class < cls || (indic && starter + 1u == codepoints.size())) &&
            (!indic || !is_indic_normalization_mark(codepoint_prop_cps[starter])) &&
            codepoints[starter] == codepoint_prop_cps[starter] &&
            input[i].cp == input[i].prop_cp) {
            using namespace unicode::tables;
            uint32_t candidate = 0u;
            const uint64_t key = (uint64_t(codepoints[starter]) << 21) | input[i].cp;
            const auto* pair = std::lower_bound(kComposePairs, kComposePairs + kComposePairsCount,
                key, [](const ComposePair& p, uint64_t k) { return p.key < k; });
            if (pair != kComposePairs + kComposePairsCount && pair->key == key) {
                candidate = pair->composite;
            } else if (starter_script == kTagHebr && !has_hebrew_gpos_mark) {
                candidate = compose_hebrew_fallback(codepoints[starter], input[i].cp);
            }
            if (candidate != 0u && glyph_index(candidate) != 0) {
                codepoints[starter] = candidate;
                codepoint_prop_cps[starter] = candidate;
                // Recomposition replaces the mapped glyph too (including a
                // UVS-selected mark); the new composite uses its ordinary cmap.
                codepoint_variation_glyphs[starter] = 0;
                if (codepoint_clusters[starter] != input[i].cluster) {
                    const uint32_t old_ic = input[i].cluster;
                    uint32_t cmin = old_ic;
                    for (std::size_t m = starter; m < codepoint_clusters.size(); ++m) {
                        cmin = std::min(cmin, codepoint_clusters[m]);
                    }
                    const uint32_t old_sc = codepoint_clusters[starter];
                    std::size_t back = starter;
                    if (cmin != old_sc) {
                        while (back > 0u && scripts[back - 1u] == script &&
                               codepoint_clusters[back - 1u] == old_sc) {
                            --back;
                        }
                    }
                    for (std::size_t m = back; m < codepoint_clusters.size(); ++m) {
                        codepoint_clusters[m] = cmin;
                    }
                    if (cmin != old_ic) {
                        for (std::size_t m = i + 1u;
                             m < input.size() && input[m].script == script && input[m].cluster == old_ic;
                             ++m) {
                            input[m].cluster = cmin;
                        }
                    }
                }
                composed = true;
            }
        }
        if (!composed) {
            if (!cls || script != starter_script) {
                starter_script = (!cls && script != kTagHang) ? script : 0u;
                starter = starter_script ? codepoints.size() : no_starter;
            }
            codepoints.push_back(input[i].cp);
            codepoint_prop_cps.push_back(input[i].prop_cp);
            scripts.push_back(script);
            codepoint_cgj_blocks.push_back(cgj_blocks_gsub[i]);
            codepoint_hangul_feats.push_back(input[i].hangul_feat);
            codepoint_clusters.push_back(input[i].cluster);
            codepoint_variation_glyphs.push_back(input[i].variation_glyph);
            codepoint_indic_positions.push_back(input[i].indic_position);
            codepoint_indic_syllables.push_back(input[i].indic_syllable);
            last_class = cls;
        }
    }
    uint16_t next_lig_id = 1;

    std::size_t run_start = 0;
    while (run_start < codepoints.size()) {
        const uint32_t script_tag = scripts[run_start];
        std::size_t run_end = run_start + 1u;
        while (run_end < codepoints.size() && scripts[run_end] == script_tag) ++run_end;
        const bool is_rtl = is_rtl_script_tag(script_tag);

        // HarfBuzz's Khmer shaper disables `liga` (`hb-ot-shaper-khmer.cc`);
        // other scripts keep `liga` enabled unless CSS `font-variant-ligatures`
        // or `font-feature-settings` disables it.
        const bool allow_common = (ligature_flags & kLigCommon) != 0u;
        const bool allow_contextual = (ligature_flags & kLigContextual) != 0u;
        const bool allow_discretionary = (ligature_flags & kLigDiscretionary) != 0u;
        const bool allow_historical = (ligature_flags & kLigHistorical) != 0u;
        uint32_t base_feat_mask = kGsubFeatGlobal;
        if (allow_contextual) base_feat_mask |= kGsubFeatCalt;
        if (allow_common) {
            if (script_tag != kTagKhmr) base_feat_mask |= kGsubFeatLiga;
            base_feat_mask |= kGsubFeatClig;
        }
        if (allow_discretionary) base_feat_mask |= kGsubFeatDlig;
        if (allow_historical) base_feat_mask |= kGsubFeatHlig;
        // CSS Fonts 4 §6.2: the caps features are per-run, like the ligature
        // ones, and a page that asked for neither costs nothing.
        if ((caps_flags & kCapsSmallCaps) != 0u) base_feat_mask |= kGsubFeatSmcp;
        if ((caps_flags & kCapsCapsToSmallCaps) != 0u) base_feat_mask |= kGsubFeatC2sc;
        if ((caps_flags & kCapsPetiteCaps) != 0u) base_feat_mask |= kGsubFeatPcap;
        if ((caps_flags & kCapsCapsToPetiteCaps) != 0u) base_feat_mask |= kGsubFeatC2pc;
        if ((caps_flags & kCapsUnicase) != 0u) base_feat_mask |= kGsubFeatUnic;
        if ((caps_flags & kCapsTitlingCaps) != 0u) base_feat_mask |= kGsubFeatTitl;
        std::vector<uint32_t> feat_masks;
        if (script_tag == kTagArab || script_tag == kTagNko || script_tag == kTagSyrc) {
            feat_masks = compute_arabic_feature_masks(codepoints, run_start, run_end);
            const uint32_t arab_extra =
                (allow_common ? (kGsubFeatLiga | kGsubFeatClig) : 0u) |
                (allow_discretionary ? kGsubFeatDlig : 0u) |
                (allow_historical ? kGsubFeatHlig : 0u) |
                (base_feat_mask & (kGsubFeatSmcp | kGsubFeatC2sc | kGsubFeatPcap |
                                   kGsubFeatC2pc | kGsubFeatUnic | kGsubFeatTitl));
            for (uint32_t& m : feat_masks) {
                m |= arab_extra;
                if (!allow_contextual) m &= ~static_cast<uint32_t>(kGsubFeatCalt);
            }
        } else if (script_tag == kTagHang) {
            feat_masks.assign(run_end - run_start, base_feat_mask);
            for (std::size_t i = run_start; i < run_end; ++i) {
                uint32_t& m = feat_masks[i - run_start];
                const uint8_t hf = codepoint_hangul_feats[i];
                if (hf == 1u) m |= kGsubFeatLjmo;
                else if (hf == 2u) m |= kGsubFeatVjmo;
                else if (hf == 3u) m |= kGsubFeatTjmo;
                const uint32_t u = codepoints[i];
                if (is_hangul_l(u) || is_hangul_v(u) || is_hangul_t(u)) {
                    m &= ~static_cast<uint32_t>(kGsubFeatCalt);
                }
            }
        } else {
            feat_masks.assign(run_end - run_start, base_feat_mask);
        }

        std::vector<ShapingGlyph> run;
        run.reserve(run_end - run_start);
        for (std::size_t i = run_start; i < run_end; ++i) {
            const uint32_t cp = codepoints[i];
            const uint32_t prop_cp = codepoint_prop_cps[i];
            ShapingGlyph sg;
            sg.glyph = codepoint_variation_glyphs[i] ? codepoint_variation_glyphs[i] : glyph_index(cp);
            sg.cluster = codepoint_clusters[i];
            sg.indic_prop_cp = (script_tag == kTagDev2) ? prop_cp : 0u;
            sg.indic_position = codepoint_indic_positions[i];
            sg.indic_syllable = codepoint_indic_syllables[i];
            sg.feature_mask = feat_masks[i - run_start];
            if (is_default_ignorable(prop_cp)) {
                sg.feature_mask |= kDefaultIgnorableBit;
                if (prop_cp == 0x200Cu) sg.feature_mask |= kNoIgnoreMarksBit;
                const bool arabic_joining_zwj =
                    (prop_cp == 0x200Du) &&
                    (script_tag == kTagArab || script_tag == kTagNko || script_tag == kTagSyrc);
                if (prop_cp != 0x200Cu && !arabic_joining_zwj &&
                    !(prop_cp >= 0x180Bu && prop_cp <= 0x180Du) &&
                    prop_cp != 0x180Fu &&
                    !(prop_cp >= 0xE0020u && prop_cp <= 0xE007Fu) &&
                    !codepoint_cgj_blocks[i]) {
                    sg.feature_mask |= kSkipIgnorableBit;
                }
            } else if (!m_has_gdef_glyph_class &&
                       (script_tag == kTagThai || script_tag == kTagLao) &&
                       is_synthesized_nonspacing_mark(prop_cp)) {
                sg.feature_mask |= kSynthesizedMarkBit;
            }
            run.push_back(sg);
        }

        const GsubScriptPlan* gsub_plan = find_gsub_script(script_tag);
        std::vector<std::pair<uint16_t, uint32_t>> early_gsub_lookups;
        std::vector<std::pair<uint16_t, uint32_t>> late_gsub_lookups;
        if (gsub_plan) {
            const auto* all_lookups = gsub_plan->lookups_for(language_tags);
            const auto* post_reorder = script_tag == kTagDev2
                ? gsub_plan->post_reorder_lookups_for(language_tags) : nullptr;
            if (post_reorder && !post_reorder->empty()) {
                // HarfBuzz applies `rlig` after final Indic reordering, while
                // `ccmp` and the basic Indic features are earlier.  Keep a
                // lookup shared with an earlier feature in the early pass.
                for (const auto& entry : *all_lookups) {
                    if (std::find(post_reorder->begin(), post_reorder->end(), entry.first) !=
                        post_reorder->end()) late_gsub_lookups.push_back(entry);
                    else early_gsub_lookups.push_back(entry);
                }
                apply_gsub_plan(&early_gsub_lookups, run, next_lig_id);
            } else {
                apply_gsub_plan(all_lookups, run, next_lig_id);
            }
        }

        // Complete the bounded Indic pre-base-matra reorder after the early
        // GSUB passes.  The
        // initial pass put the matras at the syllable edge and tagged their
        // visual positions; ligatures retain the first component's metadata.
        // This final pass is what lets a ccmp/half-form substitution change
        // the base without leaving the matra on the wrong side of it.
        if (script_tag == kTagDev2) {
            for (std::size_t group_start = 0; group_start < run.size();) {
                const uint32_t syllable = run[group_start].indic_syllable;
                if (!syllable) {
                    ++group_start;
                    continue;
                }
                std::size_t group_end = group_start + 1u;
                while (group_end < run.size() && run[group_end].indic_syllable == syllable)
                    ++group_end;
                // The old Indic fallback merges through ZWNJ only if the
                // halant survived the early GSUB passes.  In particular, a
                // ccmp ligature can consume it; a deferred rlig cannot.
                if (syllable < indic_fallback.size() && indic_fallback[syllable] &&
                    group_end - group_start >= 2u &&
                    run[group_end - 2u].indic_prop_cp == 0x094Du &&
                    run[group_end - 1u].indic_prop_cp == 0x200Cu) {
                    merge_slot_clusters(run, 0u, group_start, group_end);
                }
                bool has_pre_matra = false;
                for (std::size_t p = group_start; p < group_end; ++p) {
                    if (run[p].indic_position == ind_pos_pre_m &&
                        dev2_pre_matra(run[p].indic_prop_cp)) {
                        has_pre_matra = true;
                        break;
                    }
                }
                if (!has_pre_matra) {
                    group_start = group_end;
                    continue;
                }

                std::size_t base = group_start;
                for (; base < group_end; ++base) {
                    if (run[base].indic_position != 0xFFu &&
                        run[base].indic_position >= ind_pos_base) break;
                }
                if (base == group_end && base > group_start &&
                    run[base - 1u].indic_prop_cp == 0x200Du) --base;
                if (base < group_end) {
                    while (group_start < base &&
                           (dev2_nukta(run[base].indic_prop_cp) ||
                            dev2_virama(run[base].indic_prop_cp))) --base;
                }

                if (group_start + 1u < group_end && group_start < base) {
                    std::size_t new_pos = (base == group_end) ? base - 2u : base - 1u;
                    while (true) {
                        while (new_pos > group_start &&
                               !dev2_matra(run[new_pos].indic_prop_cp) &&
                               !dev2_virama(run[new_pos].indic_prop_cp)) --new_pos;
                        if (dev2_virama(run[new_pos].indic_prop_cp) &&
                            run[new_pos].indic_position != ind_pos_pre_m) {
                            // A ZWJ after this halant requests an explicit half
                            // form; keep looking for the preceding halant.
                            if (new_pos + 1u < group_end &&
                                run[new_pos + 1u].indic_prop_cp == 0x200Du &&
                                new_pos > group_start) {
                                --new_pos;
                                continue;
                            }
                        } else {
                            new_pos = group_start;
                        }
                        break;
                    }

                    if (group_start < new_pos &&
                        run[new_pos].indic_position != ind_pos_pre_m) {
                        for (std::size_t p = new_pos; p > group_start; --p) {
                            if (run[p - 1u].indic_position != ind_pos_pre_m) continue;
                            const std::size_t old_pos = p - 1u;
                            if (old_pos < base && base <= new_pos) --base;
                            std::rotate(run.begin() + static_cast<std::ptrdiff_t>(old_pos),
                                        run.begin() + static_cast<std::ptrdiff_t>(old_pos + 1u),
                                        run.begin() + static_cast<std::ptrdiff_t>(new_pos + 1u));
                            // HarfBuzz merges after this particular move, not
                            // before it: the resulting range includes the base.
                            merge_slot_clusters(run, group_start, new_pos,
                                std::min(group_end, base + 1u));
                            --new_pos;
                        }
                    } else {
                        for (std::size_t p = group_start; p < base; ++p) {
                            if (run[p].indic_position == ind_pos_pre_m) {
                                merge_slot_clusters(run, group_start, p,
                                    std::min(group_end, base + 1u));
                                break;
                            }
                        }
                    }
                }
                group_start = group_end;
            }
        }

        // `rlig` is a common OpenType feature, but HarfBuzz places it after
        // the final Indic matra move.  Apply only the deferred dev2 lookups
        // here; all non-Indic runs retain the original single-pass behavior.
        if (!late_gsub_lookups.empty()) {
            apply_gsub_plan(&late_gsub_lookups, run, next_lig_id);
        }

        const std::size_t n = run.size();
        for (std::size_t i = 0; i < n; ++i) {
            const uint16_t g = run[i].glyph;
            const uint16_t adv = (g < m_advance_widths.size()) ? m_advance_widths[g] : m_advance_widths[0];
            run[i].x_advance = static_cast<int32_t>(adv);
        }

        // Surviving default-ignorables (`U+200C`/`U+200D`, `U+034F` CGJ, bidi
        // marks, variation selectors, etc.) keep their slot as a zero-advance
        // space glyph (`hb_ot_hide_default_ignorables`) and become skippable
        // across GPOS lookups so `mark_base` indices, `MarkToBase` base search,
        // and glyph counts match HarfBuzz.
        for (ShapingGlyph& sg : run) {
            if ((sg.feature_mask & kDefaultIgnorableBit) == 0u) continue;
            sg.glyph = glyph_index(0x0020u);
            sg.feature_mask |= kSkipIgnorableBit;
            sg.x_advance = 0;
            sg.y_advance = 0;
            sg.x_offset = 0;
            sg.y_offset = 0;
            sg.mark_base = -1;
            sg.lig_id = 0;
            sg.lig_comp = 0;
            sg.cursive_chain = -1;
            sg.cursive_dx = 0;
            sg.cursive_dy = 0;
        }

        const GposScriptPlan* gpos_plan = find_gpos_script(script_tag);
        bool script_has_kern = false;
        if (gpos_plan) {
            // Execute the active LookupList sequence, not batches grouped by type.
            // A later mark-to-base lookup can replace an earlier mark-to-mark
            // attachment; reversing them changes the resulting glyph origins.
            // Phase 1350: the entries are the run's language system's when the
            // script has one for it, else `defaultLangSys`'s.
            for (const auto& entry : *gpos_plan->lookups_for(language_tags)) {
                const uint16_t li = entry.lookup;
                const GposLookup::Feature feat = entry.feature;
                if (li >= m_gpos_lookups.size()) continue;
                const GposLookup& lk = m_gpos_lookups[li];
                if (feat == GposLookup::Feature::Kern) script_has_kern = true;
                if (lk.type == 2 && !kerning && feat == GposLookup::Feature::Kern) continue;
                std::size_t pos = 0;
                while (pos < n) {
                    std::size_t next_pos = pos + 1u;
                    apply_gpos_lookup_at(li, run, pos, is_rtl, kerning,
                                         true, entry.feature_mask, 0, next_pos);
                    pos = (next_pos > pos) ? next_pos : (pos + 1u);
                }
            }

        }

        // Legacy `kern` fallback when this script has no `GPOS` `kern` lookup.
        if (kerning && !script_has_kern && m_kern_pairs > 0) {
            for (std::size_t i = 0; i + 1u < n; ++i) {
                if ((run[i].feature_mask & kDefaultIgnorableBit) != 0u) continue;
                std::size_t j = i + 1u;
                while (j < n && (run[j].feature_mask & kDefaultIgnorableBit) != 0u) ++j;
                if (j < n) {
                    run[i].x_advance += kerning_units_for_glyphs(run[i].glyph, run[j].glyph);
                }
            }
        }

        for (ShapingGlyph& sg : run) {
            if ((sg.feature_mask & kDefaultIgnorableBit) == 0u) continue;
            sg.x_advance = 0;
            sg.y_advance = 0;
            sg.x_offset = 0;
        }

        // HarfBuzz's Arabic, Hebrew, and Thai/Lao shapers (`ZERO_WIDTH_MARKS_BY_GDEF_LATE`)
        // zero mark advances after positioning lookups and before attachment offset
        // propagation. When `GDEF` lacks `GlyphClassDef`, Thai/Lao runs synthesize
        // `MARK` (`kSynthesizedMarkBit`) from non-default-ignorable `Mn` codepoints;
        // when no `GPOS` table exists, forward-direction Thai/Lao mark zeroing also
        // compensates `x_offset -= x_advance` / `y_offset -= y_advance`.
        if (script_tag == kTagArab || script_tag == kTagHebr ||
            script_tag == kTagThai || script_tag == kTagLao) {
            const bool thai_lao = (script_tag == kTagThai || script_tag == kTagLao);
            const bool adjust_offsets = thai_lao && !has_gpos_table();
            for (ShapingGlyph& sg : run) {
                const bool is_mark = m_has_gdef_glyph_class
                    ? (m_gdef_glyph_class.class_of(sg.glyph) == 3)
                    : (thai_lao && (sg.feature_mask & kSynthesizedMarkBit) != 0u);
                if (is_mark) {
                    if (adjust_offsets) {
                        sg.x_offset -= sg.x_advance;
                        sg.y_offset -= sg.y_advance;
                    }
                    sg.x_advance = 0;
                    sg.y_advance = 0;
                }
            }
        }

        // Stage 4a: Resolve CursiveAttachment chains via memoized DFS (works for
        // both LTR `parent < i` and RTL `parent > i`).
        std::vector<uint8_t> cursive_state(n, 0); // 0=unvisited, 1=visiting, 2=done
        auto resolve_cursive = [&](auto& self, std::size_t idx) -> void {
            if (cursive_state[idx] == 2 || cursive_state[idx] == 1) return;
            cursive_state[idx] = 1;
            const int32_t parent = run[idx].cursive_chain;
            if (parent >= 0 && static_cast<std::size_t>(parent) < n) {
                const std::size_t p = static_cast<std::size_t>(parent);
                self(self, p);
                run[idx].y_offset += run[p].y_offset + run[idx].cursive_dy;
            }
            cursive_state[idx] = 2;
        };
        for (std::size_t i = 0; i < n; ++i) {
            if (run[i].cursive_chain >= 0) resolve_cursive(resolve_cursive, i);
        }

        // Stage 4b: Propagate Mark attachment offsets (`mark_base < i`), matching
        // HarfBuzz `OT::Layout::propagate_attachment_offsets`:
        // - Logical / LTR output (`!reverse_rtl`): mark `i` paints after base `j`,
        //   so subtract advances across `[j, i)`.
        // - Visual RTL output (`reverse_rtl`): full buffer reversal places mark `i`
        //   before base `j`, so add advances across `(j, i]`.
        const bool reverse_rtl = visual_rtl && is_rtl;
        for (std::size_t i = 0; i < n; ++i) {
            const int32_t j = run[i].mark_base;
            if (j >= 0 && static_cast<std::size_t>(j) < i) {
                int32_t sum_adv_x = 0;
                int32_t sum_adv_y = 0;
                if (reverse_rtl) {
                    for (std::size_t k = static_cast<std::size_t>(j) + 1u; k <= i; ++k) {
                        sum_adv_x += run[k].x_advance;
                        sum_adv_y += run[k].y_advance;
                    }
                    run[i].x_offset += run[static_cast<std::size_t>(j)].x_offset + run[i].cursive_dx + sum_adv_x;
                    run[i].y_offset += run[static_cast<std::size_t>(j)].y_offset + run[i].cursive_dy + sum_adv_y;
                } else {
                    for (std::size_t k = static_cast<std::size_t>(j); k < i; ++k) {
                        sum_adv_x += run[k].x_advance;
                        sum_adv_y += run[k].y_advance;
                    }
                    run[i].x_offset += run[static_cast<std::size_t>(j)].x_offset + run[i].cursive_dx - sum_adv_x;
                    run[i].y_offset += run[static_cast<std::size_t>(j)].y_offset + run[i].cursive_dy - sum_adv_y;
                }
            }
        }

        // HB12.1 hb_ot_hide_default_ignorables / delete_glyphs_inplace:
        // a real space preserves zero-advance slots; without one, remove only
        // surviving default-ignorables, not real missing visible glyphs. Keep
        // slots through all attachment resolution above, then compact so RTL
        // and logical output share the same rule and no index is invalidated.
        if (glyph_index(0x0020u) == 0) {
            std::size_t out = 0;
            for (std::size_t i = 0; i < n; ++i) {
                if ((run[i].feature_mask & kDefaultIgnorableBit) != 0u) {
                    const uint32_t cluster = run[i].cluster;
                    if (i + 1u < n && cluster == run[i + 1u].cluster) continue;
                    if (out) {
                        const uint32_t previous = run[out - 1u].cluster;
                        if (cluster < previous) {
                            for (std::size_t k = out; k && run[k - 1u].cluster == previous; --k)
                                run[k - 1u].cluster = cluster;
                        }
                    } else if (i + 1u < n) {
                        merge_slot_clusters(run, i, i, i + 2u);
                    }
                    continue;
                }
                if (out != i) run[out] = run[i];
                ++out;
            }
            run.resize(out);
        }

        if (reverse_rtl && run.size() > 1u) {
            // Match HarfBuzz's final RTL buffer reversal (`[mark_k, ..., mark_1, base]`
            // within each cluster, clusters ordered right-to-left). Both anchored marks
            // (via Stage 4b's `(j, i]` advance sum) and unanchored zero-advance marks
            // precede their base at its visual cell origin.
            for (std::size_t k = run.size(); k-- > 0;) {
                PositionedGlyph pg;
                pg.glyph = run[k].glyph;
                pg.x_advance = run[k].x_advance;
                pg.y_advance = run[k].y_advance;
                pg.x_offset = run[k].x_offset;
                pg.y_offset = run[k].y_offset;
                pg.cluster = run[k].cluster;
                pg.is_mark = (run[k].mark_base >= 0 || is_mark_glyph(run[k].glyph) ||
                              (run[k].feature_mask & kSynthesizedMarkBit) != 0u);
                result.push_back(pg);
            }
        } else {
            for (const ShapingGlyph& st : run) {
                PositionedGlyph pg;
                pg.glyph = st.glyph;
                pg.x_advance = st.x_advance;
                pg.y_advance = st.y_advance;
                pg.x_offset = st.x_offset;
                pg.y_offset = st.y_offset;
                pg.cluster = st.cluster;
                pg.is_mark = (st.mark_base >= 0 || is_mark_glyph(st.glyph) ||
                              (st.feature_mask & kSynthesizedMarkBit) != 0u);
                result.push_back(pg);
            }
        }
        run_start = run_end;
    }
    return result;
}

int16_t TrueTypeFont::kerning_units(uint32_t left, uint32_t right) const {
    return kerning_units_for_glyphs(glyph_index(left), glyph_index(right));
}

int16_t TrueTypeFont::kerning_units_for_glyphs(uint16_t left_glyph, uint16_t right_glyph) const {
    // A `.notdef` box does not kern against anything: the font has no opinion
    // about a glyph it does not have.
    if (left_glyph == 0 || right_glyph == 0) return 0;

    if (m_has_gpos_kern) {
        const GposScriptPlan* plan = find_gpos_script(kTagLatn);
        if (plan) {
            bool plan_has_kern = false;
            int32_t total = 0;
            for (const auto& entry : plan->lookups) {
                const uint16_t li = entry.lookup;
                const GposLookup::Feature feat = entry.feature;
                if (feat != GposLookup::Feature::Kern || li >= m_gpos_lookups.size()) continue;
                plan_has_kern = true;
                const GposLookup& lk = m_gpos_lookups[li];
                if (lk.type != 2) continue;
                for (const GposSubRef& ref : lk.subtables) {
                    GposValue v1, v2;
                    bool adv2 = false;
                    if (match_pair_subtable(ref, left_glyph, right_glyph, v1, v2, adv2)) {
                        total += static_cast<int32_t>(v1.x_advance) + v2.x_advance;
                        break;
                    }
                }
            }
            if (plan_has_kern) {
                return static_cast<int16_t>(std::clamp<int32_t>(total, -32768, 32767));
            }
        }
    }

    if (m_kern_pairs == 0) return 0;

    const uint32_t wanted = (static_cast<uint32_t>(left_glyph) << 16) | right_glyph;
    // The pairs are sorted by that key, so this is a binary search over the
    // file rather than a table of thousands of entries built at load time.
    int low = 0;
    int high = static_cast<int>(m_kern_pairs) - 1;
    while (low <= high) {
        const int mid = low + (high - low) / 2;
        const std::size_t record = m_kern_pairs_offset + static_cast<std::size_t>(mid) * 6u;
        if (record + 6u > m_data.size()) return 0;
        const uint32_t key = (static_cast<uint32_t>(read_u16_be(m_data, record)) << 16) |
                             read_u16_be(m_data, record + 2);
        if (key == wanted) return read_i16_be(m_data, record + 4);
        if (key < wanted) low = mid + 1;
        else high = mid - 1;
    }
    return 0;
}

float TrueTypeFont::glyph_advance_by_index(uint16_t glyph, float font_size_px) const {
    if (m_advance_widths.empty() || m_units_per_em == 0) return font_size_px * 0.5f;
    const uint16_t adv = glyph < m_advance_widths.size() ? m_advance_widths[glyph] : m_advance_widths[0];
    return static_cast<float>(adv) * font_size_px / static_cast<float>(m_units_per_em);
}

float TrueTypeFont::glyph_advance(uint32_t codepoint, float font_size_px) const {
    if (!m_loaded || m_units_per_em == 0) return font_size_px * 0.55f;
    const uint16_t gid = (codepoint < 128) ? m_ascii_glyphs[codepoint] : glyph_index(codepoint);
    const uint16_t adv = (gid < m_advance_widths.size()) ? m_advance_widths[gid] : m_advance_widths[0];
    return static_cast<float>(adv) * (font_size_px / static_cast<float>(m_units_per_em));
}

bool TrueTypeFont::glyph_data_range(uint16_t glyph_id, uint32_t& start_out, uint32_t& end_out) const {
    if (!m_loaded || glyph_id >= m_num_glyphs) return false;
    if (m_glyf_length == 0) return false; // a CFF face: no glyf table at all
    if (m_loc_format == 0) {
        const std::size_t pos = m_loca_offset + static_cast<std::size_t>(glyph_id) * 2u;
        if (pos + 4 > m_loca_offset + m_loca_length || pos + 4 > m_data.size()) return false;
        start_out = static_cast<uint32_t>(read_u16_be(m_data, pos)) * 2u;
        end_out = static_cast<uint32_t>(read_u16_be(m_data, pos + 2)) * 2u;
    } else {
        const std::size_t pos = m_loca_offset + static_cast<std::size_t>(glyph_id) * 4u;
        if (pos + 8 > m_loca_offset + m_loca_length || pos + 8 > m_data.size()) return false;
        start_out = read_u32_be(m_data, pos);
        end_out = read_u32_be(m_data, pos + 4);
    }
    if (end_out < start_out || end_out > m_glyf_length) return false;
    start_out += m_glyf_offset;
    end_out += m_glyf_offset;
    return end_out <= m_data.size();
}

void TrueTypeFont::append_glyph_edges(
    uint16_t glyph_id,
    float scale,
    float baseline_y,
    float a, float b, float c, float d,
    float tx_units, float ty_units,
    int depth,
    std::vector<Edge>& edges_out
) const {
    if (depth > 8) return;
    if (m_cff_loaded) {
        append_cff_glyph_edges(glyph_id, scale, baseline_y, a, b, c, d, tx_units, ty_units, depth, edges_out);
        return;
    }
    uint32_t g_start = 0, g_end = 0;
    if (!glyph_data_range(glyph_id, g_start, g_end) || g_start == g_end) return;
    if (g_start + 10 > g_end) return;

    const int16_t num_contours = read_i16_be(m_data, g_start);
    if (num_contours == 0) return;

    if (num_contours > 0) {
        const std::size_t contours_pos = g_start + 10u;
        const std::size_t ins_len_pos = contours_pos + static_cast<std::size_t>(num_contours) * 2u;
        if (ins_len_pos + 2 > g_end) return;
        const uint16_t num_pts = static_cast<uint16_t>(read_u16_be(m_data, ins_len_pos - 2) + 1u);
        if (num_pts == 0 || num_pts > 4096) return;

        const uint16_t ins_len = read_u16_be(m_data, ins_len_pos);
        std::size_t cur = ins_len_pos + 2u + ins_len;
        if (cur > g_end) return;

        std::vector<uint8_t> flags(num_pts);
        for (uint16_t i = 0; i < num_pts; ) {
            if (cur >= g_end) return;
            const uint8_t f = m_data[cur++];
            flags[i++] = f;
            if (f & 0x08u) {
                if (cur >= g_end) return;
                uint8_t repeat = m_data[cur++];
                while (repeat-- > 0 && i < num_pts) {
                    flags[i++] = f;
                }
            }
        }

        std::vector<int32_t> xs(num_pts, 0);
        std::vector<int32_t> ys(num_pts, 0);
        int32_t acc_x = 0;
        for (uint16_t i = 0; i < num_pts; ++i) {
            const uint8_t f = flags[i];
            if (f & 0x02u) {
                if (cur >= g_end) return;
                const int32_t dx = m_data[cur++];
                acc_x += (f & 0x10u) ? dx : -dx;
            } else if (!(f & 0x10u)) {
                if (cur + 2 > g_end) return;
                acc_x += read_i16_be(m_data, cur);
                cur += 2;
            }
            xs[i] = acc_x;
        }

        int32_t acc_y = 0;
        for (uint16_t i = 0; i < num_pts; ++i) {
            const uint8_t f = flags[i];
            if (f & 0x04u) {
                if (cur >= g_end) return;
                const int32_t dy = m_data[cur++];
                acc_y += (f & 0x20u) ? dy : -dy;
            } else if (!(f & 0x20u)) {
                if (cur + 2 > g_end) return;
                acc_y += read_i16_be(m_data, cur);
                cur += 2;
            }
            ys[i] = acc_y;
        }

        auto map_pt = [&](int32_t rx, int32_t ry) -> Vec2 {
            const float ux = a * static_cast<float>(rx) + c * static_cast<float>(ry) + tx_units;
            const float uy = b * static_cast<float>(rx) + d * static_cast<float>(ry) + ty_units;
            return Vec2{ux * scale, baseline_y - uy * scale};
        };

        uint16_t c_start = 0;
        std::vector<std::pair<float, float>> poly;
        for (int16_t ci = 0; ci < num_contours; ++ci) {
            const uint16_t c_end = read_u16_be(m_data, contours_pos + static_cast<std::size_t>(ci) * 2u);
            if (c_end >= num_pts || c_end < c_start) return;
            const uint16_t count = static_cast<uint16_t>(c_end - c_start + 1u);
            if (count < 2) {
                c_start = static_cast<uint16_t>(c_end + 1u);
                continue;
            }

            // Expand implied on-curve midpoints between consecutive off-curve points.
            struct CurvePt { Vec2 p; bool on; };
            std::vector<CurvePt> cpts;
            cpts.reserve(count * 2u);
            for (uint16_t k = 0; k < count; ++k) {
                const uint16_t idx = static_cast<uint16_t>(c_start + k);
                const Vec2 p = map_pt(xs[idx], ys[idx]);
                const bool on = (flags[idx] & 0x01u) != 0;
                if (!cpts.empty() && !cpts.back().on && !on) {
                    const Vec2 mid{0.5f * (cpts.back().p.x + p.x), 0.5f * (cpts.back().p.y + p.y)};
                    cpts.push_back(CurvePt{mid, true});
                }
                cpts.push_back(CurvePt{p, on});
            }
            if (!cpts.front().on && !cpts.back().on) {
                const Vec2 mid{0.5f * (cpts.back().p.x + cpts.front().p.x),
                               0.5f * (cpts.back().p.y + cpts.front().p.y)};
                cpts.insert(cpts.begin(), CurvePt{mid, true});
            } else if (!cpts.front().on && cpts.back().on) {
                CurvePt last = cpts.back();
                cpts.pop_back();
                cpts.insert(cpts.begin(), last);
            }

            poly.clear();
            if (!cpts.empty()) {
                poly.emplace_back(cpts[0].p.x, cpts[0].p.y);
                std::size_t k = 1;
                while (k < cpts.size()) {
                    if (cpts[k].on) {
                        poly.emplace_back(cpts[k].p.x, cpts[k].p.y);
                        ++k;
                    } else {
                        const Vec2 ctrl = cpts[k].p;
                        const Vec2 next_on = (k + 1 < cpts.size()) ? cpts[k + 1].p : cpts[0].p;
                        const auto [x0, y0] = poly.back();
                        flatten_quad_bezier(x0, y0, ctrl.x, ctrl.y, next_on.x, next_on.y, 0, poly);
                        k += 2;
                    }
                }
                if (poly.front() != poly.back()) {
                    poly.push_back(poly.front());
                }
                for (std::size_t e = 0; e + 1 < poly.size(); ++e) {
                    const auto [x0, y0] = poly[e];
                    const auto [x1, y1] = poly[e + 1];
                    if (std::fabs(y1 - y0) > 1e-5f) {
                        edges_out.push_back(Edge{x0, y0, x1, y1});
                    }
                }
            }

            c_start = static_cast<uint16_t>(c_end + 1u);
        }
        return;
    }

    // Compound glyph (`num_contours < 0`): compose transformed component glyphs.
    std::size_t cur = g_start + 10u;
    uint16_t comp_flags = 0x0020u;
    while ((comp_flags & 0x0020u) && cur + 4 <= g_end) {
        comp_flags = read_u16_be(m_data, cur);
        const uint16_t sub_gid = read_u16_be(m_data, cur + 2);
        cur += 4;

        float dx = 0.0f, dy = 0.0f;
        if (comp_flags & 0x0001u) {
            if (cur + 4 > g_end) return;
            if (comp_flags & 0x0002u) {
                dx = static_cast<float>(read_i16_be(m_data, cur));
                dy = static_cast<float>(read_i16_be(m_data, cur + 2));
            }
            cur += 4;
        } else {
            if (cur + 2 > g_end) return;
            if (comp_flags & 0x0002u) {
                dx = static_cast<float>(static_cast<int8_t>(m_data[cur]));
                dy = static_cast<float>(static_cast<int8_t>(m_data[cur + 1]));
            }
            cur += 2;
        }

        float la = 1.0f, lb = 0.0f, lc = 0.0f, ld = 1.0f;
        if (comp_flags & 0x0008u) {
            if (cur + 2 > g_end) return;
            la = ld = static_cast<float>(read_i16_be(m_data, cur)) / 16384.0f;
            cur += 2;
        } else if (comp_flags & 0x0040u) {
            if (cur + 4 > g_end) return;
            la = static_cast<float>(read_i16_be(m_data, cur)) / 16384.0f;
            ld = static_cast<float>(read_i16_be(m_data, cur + 2)) / 16384.0f;
            cur += 4;
        } else if (comp_flags & 0x0080u) {
            if (cur + 8 > g_end) return;
            la = static_cast<float>(read_i16_be(m_data, cur)) / 16384.0f;
            lb = static_cast<float>(read_i16_be(m_data, cur + 2)) / 16384.0f;
            lc = static_cast<float>(read_i16_be(m_data, cur + 4)) / 16384.0f;
            ld = static_cast<float>(read_i16_be(m_data, cur + 6)) / 16384.0f;
            cur += 8;
        }

        const float na = a * la + c * lb;
        const float nb = b * la + d * lb;
        const float nc = a * lc + c * ld;
        const float nd = b * lc + d * ld;
        const float ntx = a * dx + c * dy + tx_units;
        const float nty = b * dx + d * dy + ty_units;
        append_glyph_edges(sub_gid, scale, baseline_y, na, nb, nc, nd, ntx, nty, depth + 1, edges_out);
    }
}

// ---------------------------------------------------------------------------
// CFF / Type 2 outlines (Phase 995)
//
// An OTTO face carries a `CFF ` table where a TrueType face carries `glyf`
// and `loca`. The table is a header, five INDEXes and two DICTs: this parser
// reads the ones the outline path needs (CharStrings, the global and local
// subroutine INDEXes, the FontMatrix) and bounds-checks every offset it
// stores, so the interpreter below can trust that every program range it is
// handed lies inside m_data. Advances, ascender and cmap come from the same
// hhea/hmtx/cmap tables a TrueType face uses, so selection and layout are
// already shared.
// ---------------------------------------------------------------------------

namespace {

/// Reads one DICT operand. Returns false on a byte that is not an operand,
/// leaving `pc` at that byte: the caller reads it as the operator.
bool cff_dict_operand(const std::vector<uint8_t>& d, std::size_t& pc, std::size_t end, double& out) {
    if (pc >= end) return false;
    const uint8_t b = d[pc];
    if (b == 28) {
        if (pc + 3 > end) return false;
        out = static_cast<int16_t>(static_cast<uint16_t>(d[pc + 1] << 8) | d[pc + 2]);
        pc += 3;
        return true;
    }
    if (b == 29) {
        if (pc + 5 > end) return false;
        const uint32_t v = (static_cast<uint32_t>(d[pc + 1]) << 24) |
                           (static_cast<uint32_t>(d[pc + 2]) << 16) |
                           (static_cast<uint32_t>(d[pc + 3]) << 8) | d[pc + 4];
        out = static_cast<double>(static_cast<int32_t>(v));
        pc += 5;
        return true;
    }
    if (b == 30) {
        // Real number, binary-coded decimal: nibbles until a 0xF nibble.
        std::string text;
        ++pc;
        for (;;) {
            if (pc >= end) return false;
            const uint8_t byte = d[pc++];
            for (const uint8_t nibble : {static_cast<uint8_t>(byte >> 4), static_cast<uint8_t>(byte & 0x0F)}) {
                if (nibble == 0xF) {
                    if (text.empty()) return false;
                    char* stop = nullptr;
                    out = std::strtod(text.c_str(), &stop);
                    return stop == text.c_str() + text.size();
                }
                if (nibble <= 9) {
                    text.push_back(static_cast<char>('0' + nibble));
                } else if (nibble == 0xA) {
                    text.push_back('.');
                } else if (nibble == 0xB) {
                    text.push_back('E');
                } else if (nibble == 0xC) {
                    text.push_back('E');
                    text.push_back('-');
                } else if (nibble == 0xE) {
                    text.push_back('-');
                } else {
                    return false; // 0xD is reserved
                }
            }
        }
    }
    if (b >= 32 && b <= 246) {
        out = static_cast<double>(b) - 139.0;
        pc += 1;
        return true;
    }
    if (b >= 247 && b <= 250) {
        if (pc + 2 > end) return false;
        out = static_cast<double>((b - 247) * 256 + d[pc + 1] + 108);
        pc += 2;
        return true;
    }
    if (b >= 251 && b <= 254) {
        if (pc + 2 > end) return false;
        out = -static_cast<double>((b - 251) * 256 + d[pc + 1] + 108);
        pc += 2;
        return true;
    }
    return false;
}

constexpr int kCffSubrBias107 = 107;
constexpr int kCffSubrBias1131 = 1131;
constexpr int kCffSubrBias32768 = 32768;

inline int cff_subr_bias(uint32_t count) {
    if (count < 1240) return kCffSubrBias107;
    if (count < 33900) return kCffSubrBias1131;
    return kCffSubrBias32768;
}

} // namespace

uint32_t FontRenderer::danda_context_plan(uint32_t prev_strong, uint32_t next_strong) {
    if (prev_strong == kTagDev2 || next_strong == kTagDev2) return kTagDev2;
    if (prev_strong != 0u && prev_strong == next_strong) return prev_strong;
    return kTagLatn;
}

bool TrueTypeFont::read_cff_index(uint32_t pos, uint32_t limit, CffIndex& out) const {
    out.count = 0;
    out.offsets.clear();
    if (pos + 2 > limit) return false;
    const uint32_t count = read_u16_be(m_data, pos);
    if (count == 0xFFFFu) return false; // CFF 2's 32-bit count form
    out.count = count;
    if (count == 0) {
        out.offsets.assign({pos + 2, pos + 2});
        return true;
    }
    if (pos + 3 > limit) return false;
    const uint32_t off_size = m_data[pos + 2];
    if (off_size < 1 || off_size > 4) return false;
    const std::size_t offsets_pos = pos + 3u;
    if (offsets_pos + (static_cast<std::size_t>(count) + 1u) * off_size > limit) return false;
    const std::size_t data = offsets_pos + (static_cast<std::size_t>(count) + 1u) * off_size;
    uint32_t previous = 0;
    for (uint32_t i = 0; i <= count; ++i) {
        uint32_t raw = 0;
        for (uint32_t k = 0; k < off_size; ++k) {
            raw = (raw << 8) | m_data[offsets_pos + i * off_size + k];
        }
        if (raw < 1 || previous > raw) return false; // 1-based, non-decreasing
        previous = raw;
        // offsets are 1-based into the data that follows them
        if (data - 1 + raw > limit) return false;
        out.offsets.push_back(static_cast<uint32_t>(data - 1 + raw));
    }
    return true;
}

bool TrueTypeFont::read_cff_index2(uint32_t pos, uint32_t limit, CffIndex& out) const {
    out.count = 0;
    out.offsets.clear();
    if (pos + 4 > limit) return false;
    const uint32_t count = read_u32_be(m_data, pos);
    out.count = count;
    if (count == 0) {
        // An empty INDEX: no offSize, no offsets, nothing follows.
        out.offsets.assign({pos + 4, pos + 4});
        return true;
    }
    if (pos + 5 > limit) return false;
    const uint32_t off_size = m_data[pos + 4];
    if (off_size < 1 || off_size > 4) return false;
    const std::size_t offsets_pos = pos + 5u;
    // count+1 offsets of off_size bytes each, guarded against the 32-bit
    // count wrapping the size arithmetic.
    if (count > (limit - offsets_pos) / off_size) return false;
    const std::size_t offsets_bytes = (static_cast<std::size_t>(count) + 1u) * off_size;
    if (offsets_pos + offsets_bytes > limit) return false;
    const std::size_t data = offsets_pos + offsets_bytes;
    uint32_t previous = 0;
    for (uint32_t i = 0; i <= count; ++i) {
        uint32_t raw = 0;
        for (uint32_t k = 0; k < off_size; ++k) {
            raw = (raw << 8) | m_data[offsets_pos + static_cast<std::size_t>(i) * off_size + k];
        }
        if (raw < 1 || previous > raw) return false; // 1-based, non-decreasing
        previous = raw;
        // offsets are 1-based into the data that follows them
        if (data - 1 + raw > limit) return false;
        out.offsets.push_back(static_cast<uint32_t>(data - 1 + raw));
    }
    return true;
}

void TrueTypeFont::parse_cff_charset(uint32_t table_offset, uint32_t table_length,
                                     uint32_t charset_offset) {
    m_cff_charset_sids.clear();
    m_cff_charset_valid = false;
    // A CID charset contains CIDs, not SIDs, and CFF2 has no CFF 1 charset.
    // Neither is a name-keyed seac lookup; leave their existing behavior alone.
    if (m_cff_cid || m_cff2 || m_num_glyphs == 0 ||
        table_offset > m_data.size() ||
        table_length > m_data.size() - table_offset || charset_offset >= table_length) {
        return;
    }
    const std::size_t end = static_cast<std::size_t>(table_offset) + table_length;
    std::size_t at = static_cast<std::size_t>(table_offset) + charset_offset;
    auto use_predefined = [&](const uint16_t* values, std::size_t count) {
        if (m_num_glyphs > count) return;
        m_cff_charset_sids.assign(values, values + m_num_glyphs);
        m_cff_charset_valid = true;
    };
    // Top DICT charset values 0, 1 and 2 are predefined charsets, not file
    // offsets. The remaining values point to format 0, 1 or 2 data.
    if (charset_offset == 0) {
        use_predefined(cff_seac_tables::iso_adobe_charset,
                       sizeof(cff_seac_tables::iso_adobe_charset) /
                           sizeof(cff_seac_tables::iso_adobe_charset[0]));
        return;
    }
    if (charset_offset == 1) {
        use_predefined(cff_seac_tables::expert_charset,
                       sizeof(cff_seac_tables::expert_charset) /
                           sizeof(cff_seac_tables::expert_charset[0]));
        return;
    }
    if (charset_offset == 2) {
        use_predefined(cff_seac_tables::expert_subset_charset,
                       sizeof(cff_seac_tables::expert_subset_charset) /
                           sizeof(cff_seac_tables::expert_subset_charset[0]));
        return;
    }
    if (at >= end) return;
    const uint8_t format = m_data[at++];
    std::vector<uint16_t> sids(m_num_glyphs, 0); // glyph zero is .notdef/SID 0
    if (format == 0) {
        // One SID for every glyph after .notdef.
        const std::size_t entries = static_cast<std::size_t>(m_num_glyphs) - 1;
        if (entries > (end - at) / 2) return;
        for (std::size_t g = 1; g < m_num_glyphs; ++g) {
            sids[g] = read_u16_be(m_data, at);
            at += 2;
        }
    } else if (format == 1 || format == 2) {
        // A range starts at first SID and covers nLeft additional glyphs;
        // subsequent SIDs increment by one. Format 1 has an 8-bit nLeft,
        // format 2 a 16-bit one.
        std::size_t glyph = 1;
        while (glyph < m_num_glyphs) {
            if (end - at < 2) return;
            const uint32_t first = read_u16_be(m_data, at);
            at += 2;
            uint32_t left = 0;
            if (format == 1) {
                if (at >= end) return;
                left = m_data[at++];
            } else {
                if (end - at < 2) return;
                left = read_u16_be(m_data, at);
                at += 2;
            }
            const std::size_t remaining = static_cast<std::size_t>(m_num_glyphs) - glyph;
            // left + 1 glyphs must fit, and first + left must remain a SID.
            if (left >= remaining || left > 65535u - first) return;
            for (uint32_t j = 0; j <= left; ++j) {
                sids[glyph + j] = static_cast<uint16_t>(first + j);
            }
            glyph += static_cast<std::size_t>(left) + 1;
        }
    } else {
        return;
    }
    m_cff_charset_sids = std::move(sids);
    m_cff_charset_valid = true;
}

bool TrueTypeFont::cff_standard_glyph(uint8_t code, uint16_t& glyph_id) const {
    if (m_cff_cid || m_cff2 || !m_cff_charset_valid) return false;
    const uint16_t sid = cff_seac_tables::standard_encoding_sids[code];
    for (std::size_t g = 0; g < m_cff_charset_sids.size(); ++g) {
        if (m_cff_charset_sids[g] == sid && g < m_cff_charstrings.count) {
            glyph_id = static_cast<uint16_t>(g);
            return true;
        }
    }
    return false;
}

bool TrueTypeFont::cff2_parse_variation_store(uint32_t pos, uint32_t limit) {
    m_cff_region_counts.clear();
    if (pos + 2 > limit) return false;
    // The store opens with the byte count of everything after it; 0 is an
    // empty store, which leaves no regions for any blend to name (a
    // charstring that blends or switches vsindex then refuses the face).
    const uint32_t length = read_u16_be(m_data, pos);
    if (length == 0) return true;
    if (static_cast<std::size_t>(pos) + 2u + length > limit) return false;
    const std::size_t base = static_cast<std::size_t>(pos) + 2u;
    const std::size_t end = base + length;
    if (base + 8 > end) return false;
    const uint16_t format = read_u16_be(m_data, base);
    if (format != 1) return false;
    const uint32_t region_list_rel = read_u32_be(m_data, base + 2);
    const uint16_t item_count = read_u16_be(m_data, base + 6);
    // The region list comes after the header and every item offset.
    if (region_list_rel < 8u + 4u * static_cast<uint32_t>(item_count) ||
        region_list_rel > length) {
        return false;
    }
    const std::size_t region_list = base + region_list_rel;
    if (region_list + 4 > end) return false;
    const uint16_t axis_count = read_u16_be(m_data, region_list);
    const uint16_t region_count = read_u16_be(m_data, region_list + 2);
    // Each region is one F2Dot14 triple per axis. The axis count a real
    // sanitizer ties to the fvar table; this outline path has no fvar
    // reader, so only the arithmetic the blend arity needs is checked.
    if (region_count != 0 &&
        region_list + 4u + static_cast<std::size_t>(region_count) * axis_count * 6u > end) {
        return false;
    }
    std::size_t region_at = region_list + 4u;
    for (uint16_t r = 0; r < region_count; ++r) {
        for (uint16_t a = 0; a < axis_count; ++a) {
            const int16_t start = static_cast<int16_t>(read_u16_be(m_data, region_at));
            const int16_t peak = static_cast<int16_t>(read_u16_be(m_data, region_at + 2));
            const int16_t stop = static_cast<int16_t>(read_u16_be(m_data, region_at + 4));
            region_at += 6;
            if (start > peak || peak > stop) return false;
            if (start < -16384 || stop > 16384) return false;
            if ((peak < 0 && stop > 0) || (peak > 0 && start < 0)) return false;
        }
    }
    // One ItemVariationData per item, each contributing its region index
    // count -- the table the charstring vsindex indexes.
    for (uint16_t i = 0; i < item_count; ++i) {
        const uint32_t item_rel = read_u32_be(m_data, base + 8u + 4u * static_cast<uint32_t>(i));
        if (item_rel >= length) return false;
        const std::size_t item = base + item_rel;
        if (item + 6 > end) return false;
        const uint16_t deltas = read_u16_be(m_data, item);
        const uint16_t word_raw = read_u16_be(m_data, item + 2);
        const uint16_t item_regions = read_u16_be(m_data, item + 4);
        const std::size_t value_size = (word_raw & 0x8000u) ? 2u : 1u;
        const uint16_t word_count = word_raw & 0x7FFFu;
        if (word_count > item_regions) return false;
        if (item + 6u + 2u * static_cast<std::size_t>(item_regions) > end) return false;
        for (uint16_t r = 0; r < item_regions; ++r) {
            if (read_u16_be(m_data, item + 6u + 2u * r) >= region_count) return false;
        }
        const std::size_t delta_set_size =
            value_size * (static_cast<std::size_t>(word_count) + item_regions);
        if (delta_set_size != 0 &&
            static_cast<std::size_t>(deltas) > (end - (item + 6u + 2u * item_regions)) / delta_set_size) {
            return false;
        }
        m_cff_region_counts.push_back(item_regions);
    }
    return true;
}

bool TrueTypeFont::parse_cff2(uint32_t offset, uint32_t length) {
    m_cff_loaded = false;
    m_cff2 = true;
    m_cff_charset_sids.clear();
    m_cff_charset_valid = false;
    m_cff_charstrings = CffIndex{};
    m_cff_gsubrs = CffIndex{};
    m_cff_lsubrs = CffIndex{};
    m_cff_fds.clear();
    m_cff_fdselect.clear();
    m_cff_region_counts.clear();
    m_cff_cid = false;
    const std::size_t end = static_cast<std::size_t>(offset) + length;
    if (length < 5 || end > m_data.size()) return false;
    // Header: major 2, minor 0, hdrSize, then the Top DICT length as a
    // 16-bit field -- the Top DICT is one DICT, not an INDEX.
    if (m_data[offset] != 2 || m_data[offset + 1] != 0) return false;
    const std::size_t header_size = m_data[offset + 2];
    const uint16_t top_dict_len = read_u16_be(m_data, offset + 3);
    if (header_size < 5 || header_size >= length) return false;
    if (top_dict_len == 0 ||
        static_cast<std::size_t>(header_size) + top_dict_len > length) {
        return false;
    }

    // The Top DICT: the only operators a CFF2 face may carry are the ones
    // the outlines need -- FontMatrix, CharStrings, FDArray, FDSelect and
    // vstore (TN 5177; the sanitizer refuses any other). Operands cap at 48
    // like the CFF 1 DICTs.
    double stack[48];
    int sp = 0;
    bool have_charstrings = false, have_fdarray = false, have_fdselect = false;
    uint32_t charstrings_off = 0, fdarray_off = 0, fdselect_off = 0, vstore_off = 0;
    double matrix[6] = {0.001, 0.0, 0.0, 0.001, 0.0, 0.0}; // the default FontMatrix
    std::size_t pc = offset + header_size;
    const std::size_t top_end = pc + top_dict_len;
    while (pc < top_end) {
        double value = 0.0;
        if (cff_dict_operand(m_data, pc, top_end, value)) {
            if (sp >= 48) return false;
            stack[sp++] = value;
            continue;
        }
        if (pc >= top_end) return false;
        const uint8_t b0 = m_data[pc++];
        int op = b0;
        if (b0 == 12) {
            if (pc >= top_end) return false;
            op = 1200 + m_data[pc++];
        }
        switch (op) {
            case 17: // CharStrings
                if (sp < 1) return false;
                charstrings_off = static_cast<uint32_t>(stack[sp - 1]);
                have_charstrings = true;
                sp = 0;
                break;
            case 1236: // FDArray
                if (sp < 1) return false;
                fdarray_off = static_cast<uint32_t>(stack[sp - 1]);
                have_fdarray = true;
                sp = 0;
                break;
            case 1237: // FDSelect
                if (sp < 1) return false;
                fdselect_off = static_cast<uint32_t>(stack[sp - 1]);
                have_fdselect = true;
                sp = 0;
                break;
            case 24: // vstore
                if (sp < 1) return false;
                vstore_off = static_cast<uint32_t>(stack[sp - 1]);
                sp = 0;
                break;
            case 1207: // FontMatrix
                if (sp < 6) return false;
                for (int i = 0; i < 6; ++i) matrix[i] = stack[sp - 6 + i];
                sp = 0;
                break;
            default:
                // A CFF2 Top DICT carries nothing else: FontBBox, charset,
                // Encoding, Private and the CID keys all refuse the face,
                // as the sanitizer's operator whitelist does.
                return false;
        }
    }
    if (!have_charstrings || !have_fdarray) return false;
    if (charstrings_off >= length || fdarray_off >= length ||
        (have_fdselect && fdselect_off >= length)) {
        return false;
    }

    // The Global Subr INDEX sits straight after the Top DICT -- there is no
    // Name, String or Charset INDEX in CFF2.
    if (!read_cff_index2(static_cast<uint32_t>(offset) + header_size + top_dict_len,
                         static_cast<uint32_t>(end), m_cff_gsubrs)) {
        return false;
    }
    m_cff_gsubr_bias = cff_subr_bias(m_cff_gsubrs.count);

    // The ItemVariationStore first: it gives the blend operators their
    // arity, and an FD's Private DICT vsindex names one of its items.
    if (vstore_off != 0 &&
        !cff2_parse_variation_store(offset + vstore_off, static_cast<uint32_t>(end))) {
        return false;
    }

    // CharStrings: a CFF2 INDEX, its count equal to maxp's numGlyphs (and
    // at least 2, as the sanitizer requires of any real face).
    const std::size_t charstrings_abs = static_cast<std::size_t>(offset) + charstrings_off;
    if (!read_cff_index2(static_cast<uint32_t>(charstrings_abs),
                         static_cast<uint32_t>(end), m_cff_charstrings)) {
        return false;
    }
    if (m_cff_charstrings.count != m_num_glyphs || m_cff_charstrings.count < 2) return false;
    if (m_cff_charstrings.offsets.back() > end) return false;

    // FDArray: an INDEX of Font DICTs. A CFF2 Font DICT carries nothing but
    // its Private DICT -- there is no per-FD FontMatrix override here, and
    // a Font DICT without a Private entry refuses the face even at size 0.
    CffIndex fdarray;
    if (!read_cff_index2(static_cast<uint32_t>(offset) + fdarray_off,
                         static_cast<uint32_t>(end), fdarray)) {
        return false;
    }
    if (fdarray.count < 1 || fdarray.count > 256) return false;
    for (uint32_t f = 0; f < fdarray.count; ++f) {
        CffFd fd;
        std::size_t dpc = fdarray.start(f);
        const std::size_t dict_end = fdarray.end(f);
        bool have_fd_private = false, dict_blend_seen = false;
        uint32_t fd_priv_off = 0, fd_priv_size = 0;
        int fsp = 0;
        double fstack[48];
        while (dpc < dict_end) {
            double value = 0.0;
            if (cff_dict_operand(m_data, dpc, dict_end, value)) {
                if (fsp >= 48) return false;
                fstack[fsp++] = value;
                continue;
            }
            if (dpc >= dict_end) return false;
            const uint8_t b0 = m_data[dpc++];
            int op = b0;
            if (b0 == 12) {
                if (dpc >= dict_end) return false;
                op = 1200 + m_data[dpc++];
            }
            if (op == 18) { // Private [size, offset]
                if (fsp < 2) return false;
                fd_priv_size = static_cast<uint32_t>(fstack[fsp - 2]);
                fd_priv_off = static_cast<uint32_t>(fstack[fsp - 1]);
                have_fd_private = true;
            } else if (op == 22) { // vsindex: this FD's default item
                if (dict_blend_seen || fsp < 1) return false;
                fd.vsindex = static_cast<int>(fstack[fsp - 1]);
            } else if (op == 23) { // blend: a DICT-level blend operator
                dict_blend_seen = true;
            } else {
                // The sanitizer's Font DICT whitelist: Private only.
                return false;
            }
            fsp = 0;
        }
        if (!have_fd_private) return false;
        if (fd_priv_off > length ||
            static_cast<std::size_t>(fd_priv_off) + fd_priv_size > length) {
            return false;
        }
        // The Private DICT: the CFF 1 operators minus the width/seed ones
        // CFF2 refuses. Only Subrs (and, CFF2-only, vsindex and blend)
        // change what the outlines draw; everything else is ignored.
        const std::size_t pabs = static_cast<std::size_t>(offset) + fd_priv_off;
        const std::size_t pend = pabs + fd_priv_size;
        std::size_t rel = 0;
        bool have_rel = false, priv_blend_seen = false;
        fsp = 0;
        std::size_t ppc = pabs;
        while (ppc < pend) {
            double value = 0.0;
            if (cff_dict_operand(m_data, ppc, pend, value)) {
                if (fsp >= 48) return false;
                fstack[fsp++] = value;
                continue;
            }
            if (ppc >= pend) return false;
            const uint8_t b0 = m_data[ppc++];
            int op = b0;
            if (b0 == 12) {
                if (ppc >= pend) return false;
                op = 1200 + m_data[ppc++];
            }
            switch (op) {
                case 19: // Subrs: relative to this Private DICT
                    if (fsp < 1) return false;
                    rel = static_cast<std::size_t>(fstack[fsp - 1]);
                    have_rel = true;
                    break;
                case 22: // vsindex
                    if (priv_blend_seen || fsp < 1) return false;
                    fd.vsindex = static_cast<int>(fstack[fsp - 1]);
                    break;
                case 23: // blend
                    priv_blend_seen = true;
                    break;
                case 20: case 21: // defaultWidthX, nominalWidthX
                case 1214:        // ForceBold
                case 1219:        // initialRandomSeed
                    return false;
                default:
                    break; // hints, blues and the rest change no outline
            }
            fsp = 0;
        }
        if (have_rel) {
            if (rel > fd_priv_size ||
                !read_cff_index2(static_cast<uint32_t>(pabs + rel),
                                 static_cast<uint32_t>(end), fd.lsubrs)) {
                return false;
            }
            fd.lsubr_bias = cff_subr_bias(fd.lsubrs.count);
        }
        m_cff_fds.push_back(std::move(fd));
    }

    // FDSelect: optional -- without one every glyph belongs to FD 0. Format
    // 0 is numGlyphs FD bytes; format 3 is contiguous 16-bit (first, fd)
    // ranges with a sentinel; format 4 is CFF2's own: 32-bit firsts with
    // 16-bit FDs, for faces past the 16-bit glyph counts. Every FD named
    // must exist in the FDArray.
    if (!have_fdselect) {
        m_cff_fdselect.assign(m_num_glyphs, 0);
    } else {
        const std::size_t sel = static_cast<std::size_t>(offset) + fdselect_off;
        if (m_data[sel] == 0) {
            if (sel + 1 + m_num_glyphs > end) return false;
            m_cff_fdselect.assign(m_data.begin() + sel + 1,
                                  m_data.begin() + sel + 1 + m_num_glyphs);
        } else if (m_data[sel] == 3) {
            if (sel + 3 > end) return false;
            const uint16_t ranges = read_u16_be(m_data, sel + 1);
            if (ranges == 0 || sel + 3 + static_cast<std::size_t>(ranges) * 3 + 2 > end) return false;
            const uint16_t sentinel = read_u16_be(m_data, sel + 3 + static_cast<std::size_t>(ranges) * 3);
            if (sentinel != m_num_glyphs) return false;
            m_cff_fdselect.assign(m_num_glyphs, 0);
            std::size_t at = sel + 3;
            uint16_t covered = 0;
            for (uint16_t r = 0; r < ranges; ++r, at += 3) {
                const uint16_t first = read_u16_be(m_data, at);
                const uint8_t fdi = m_data[at + 2];
                if (first != covered) return false; // contiguous, ascending
                if (fdi >= m_cff_fds.size()) return false;
                covered = (r + 1 < ranges) ? read_u16_be(m_data, at + 3) : sentinel;
                if (covered > m_num_glyphs || covered < first) return false;
                for (uint16_t g = first; g < covered; ++g) m_cff_fdselect[g] = fdi;
            }
            if (covered != m_num_glyphs) return false;
        } else if (m_data[sel] == 4) {
            if (sel + 5 > end) return false;
            const uint32_t ranges = read_u32_be(m_data, sel + 1);
            if (ranges == 0 ||
                sel + 5 + static_cast<std::size_t>(ranges) * 6 + 4 > end) {
                return false;
            }
            const uint32_t sentinel = read_u32_be(m_data, sel + 5 + static_cast<std::size_t>(ranges) * 6);
            if (sentinel != m_num_glyphs) return false;
            m_cff_fdselect.assign(m_num_glyphs, 0);
            std::size_t at = sel + 5;
            uint32_t covered = 0;
            for (uint32_t r = 0; r < ranges; ++r, at += 6) {
                const uint32_t first = read_u32_be(m_data, at);
                const uint16_t fdi = read_u16_be(m_data, at + 4);
                if (first != covered) return false; // contiguous, ascending
                if (fdi >= m_cff_fds.size()) return false;
                covered = (r + 1 < ranges) ? read_u32_be(m_data, at + 6) : sentinel;
                if (covered > m_num_glyphs || covered < first) return false;
                for (uint32_t g = first; g < covered; ++g) {
                    m_cff_fdselect[static_cast<std::size_t>(g)] = static_cast<uint8_t>(fdi);
                }
            }
            if (covered != m_num_glyphs) return false;
        } else {
            return false;
        }
        for (const uint8_t fdi : m_cff_fdselect) {
            if (fdi >= m_cff_fds.size()) return false;
        }
    }

    // The FontMatrix maps charstring units to text space; scaled by the
    // head's units-per-em it maps them to the font units the glyf pipeline
    // already works in. 0.001 with a 1000-upem head is the identity.
    for (int i = 0; i < 6; ++i) m_cff_matrix[i] = static_cast<float>(matrix[i] * m_units_per_em);

    // A charstring that cannot be run to its end refuses the face, for
    // every glyph, at load -- what the browser's webfont sanitizer does. A
    // CFF2 charstring ends by running out of bytes; the interpreter marks
    // that as done for CFF2, and refuses the operators CFF2 does not have.
    if (!cff_charstrings_run_to_end()) return false;

    m_cff_loaded = true;
    return true;
}

bool TrueTypeFont::parse_cff(uint32_t offset, uint32_t length) {
    m_cff_loaded = false;
    m_cff2 = false;
    m_cff_cid = false;
    m_cff_fds.clear();
    m_cff_fdselect.clear();
    m_cff_charset_sids.clear();
    m_cff_charset_valid = false;
    m_cff_charstrings = CffIndex{};
    m_cff_gsubrs = CffIndex{};
    m_cff_lsubrs = CffIndex{};
    const std::size_t end = static_cast<std::size_t>(offset) + length;
    if (length < 4 || end > m_data.size()) return false;
    // A `CFF ` table is CFF 1: the first byte is the major version and only 1
    // is this format. A CFF2 body does not live here -- it lives in a table
    // called `CFF2`, which load_memory routes to parse_cff2 -- and a CFF2
    // body under the `CFF ` tag refuses, as the browser's sanitizer does:
    // the tag names the format, the body does not get re-read as its sister
    // (the re-trial's `fd` send-back: Chromium and main take the next source,
    // a first byte of 2 here had the face parsed as CFF2 all the same). It
    // shares the charstring interpreter, the FDSelect/FDArray machinery and
    // the run-to-end probe with the CID-keyed CFF above, so CFF2 parses in
    // its own function.
    if (m_data[offset] != 1) return false;
    const std::size_t header_size = m_data[offset + 2];
    if (header_size < 4 || offset + header_size > end) return false;
    std::size_t pos = offset + header_size;

    CffIndex name_index;
    if (!read_cff_index(static_cast<uint32_t>(pos), static_cast<uint32_t>(end), name_index)) return false;
    pos = name_index.offsets.back();

    CffIndex top_index;
    if (!read_cff_index(static_cast<uint32_t>(pos), static_cast<uint32_t>(end), top_index)) return false;
    if (top_index.count < 1) return false;
    pos = top_index.offsets.back();

    // The Top DICT: the operators the outline path needs, the CID operators
    // that refuse the face, and everything else ignored. Operands cap at 48
    // like a charstring stack.
    double stack[48];
    int sp = 0;
    bool have_charstrings = false;
    bool have_private = false;
    bool cid_keyed = false;
    uint32_t charstrings_off = 0, private_off = 0, private_size = 0;
    uint32_t charset_off = 0, fdarray_off = 0, fdselect_off = 0;
    double matrix[6] = {0.001, 0.0, 0.0, 0.001, 0.0, 0.0}; // the default FontMatrix
    std::size_t pc = top_index.offsets[0];
    const std::size_t top_end = top_index.offsets[1];
    while (pc < top_end) {
        double value = 0.0;
        if (cff_dict_operand(m_data, pc, top_end, value)) {
            if (sp >= 48) return false;
            stack[sp++] = value;
            continue;
        }
        if (pc >= top_end) return false;
        const uint8_t b0 = m_data[pc++];
        int op = b0;
        if (b0 == 12) {
            if (pc >= top_end) return false;
            op = 1200 + m_data[pc++];
        }
        switch (op) {
            case 15: // charset: needed to resolve seac's StandardEncoding names
                if (sp < 1) return false;
                charset_off = static_cast<uint32_t>(stack[sp - 1]);
                sp = 0;
                break;
            case 16: // Encoding
            case 5:  // FontBBox
            case 0: case 1: case 2: case 3: case 4: // version..Weight strings
            case 6: case 7: case 8: case 9: case 10: case 11:
            case 1200: case 1201: case 1202: case 1203: // escapes of the same kind
            case 1204: case 1205: case 1206: case 1208: case 1209: case 1210:
            case 1211: case 1213: case 1214: case 1215: case 1216: case 1218:
            case 1221: case 1222: case 1224: case 1225: case 1226: case 1228:
            case 1229: case 1231: case 1232: case 1233: case 1234: case 1235:
                sp = 0;
                break;
            case 17: // CharStrings
                if (sp < 1) return false;
                charstrings_off = static_cast<uint32_t>(stack[sp - 1]);
                have_charstrings = true;
                sp = 0;
                break;
            case 18: // Private [size, offset]
                if (sp < 2) return false;
                private_size = static_cast<uint32_t>(stack[sp - 2]);
                private_off = static_cast<uint32_t>(stack[sp - 1]);
                have_private = true;
                sp = 0;
                break;
            case 1207: // FontMatrix
                if (sp < 6) return false;
                for (int i = 0; i < 6; ++i) matrix[i] = stack[sp - 6 + i];
                sp = 0;
                break;
            case 1230: // ROS: a CID-keyed CFF
                cid_keyed = true;
                sp = 0;
                break;
            case 1236: // FDArray: the INDEX of Font DICTs
                if (sp < 1) return false;
                fdarray_off = static_cast<uint32_t>(stack[sp - 1]);
                cid_keyed = true;
                sp = 0;
                break;
            case 1237: // FDSelect: glyph id -> FD index
                if (sp < 1) return false;
                fdselect_off = static_cast<uint32_t>(stack[sp - 1]);
                cid_keyed = true;
                sp = 0;
                break;
            default:
                // An operator this engine does not read is ignored with its
                // operands discarded, as TN 5176 section 4 asks (real Top
                // DICTs carry Notice, FullName, XUID, the CID keys -- none
                // of which changes what the outlines draw).
                sp = 0;
                break;
        }
    }
    // A CID-keyed face keeps its Private DICTs in the FDArray's Font DICTs,
    // not in the Top DICT; a name-keyed face keeps one in the Top DICT.
    if (!have_charstrings) return false;
    if (!cid_keyed && !have_private) return false;

    // String INDEX, then the Global Subr INDEX, in the order the header fixes.
    CffIndex string_index;
    if (!read_cff_index(static_cast<uint32_t>(pos), static_cast<uint32_t>(end), string_index)) return false;
    pos = string_index.offsets.back();
    if (!read_cff_index(static_cast<uint32_t>(pos), static_cast<uint32_t>(end), m_cff_gsubrs)) return false;
    m_cff_gsubr_bias = cff_subr_bias(m_cff_gsubrs.count);
    pos = m_cff_gsubrs.offsets.back();

    // Top DICT offsets are from the start of the CFF table, not the file.
    if (charstrings_off >= length) return false;
    const std::size_t charstrings_abs = static_cast<std::size_t>(offset) + charstrings_off;
    if (!read_cff_index(static_cast<uint32_t>(charstrings_abs), static_cast<uint32_t>(end), m_cff_charstrings)) return false;
    if (m_cff_charstrings.count != m_num_glyphs) return false;
    if (m_cff_charstrings.offsets.back() > end) return false;

    // The Private DICT: this engine takes advances from hmtx, so the only
    // operator it needs is Subrs, whose offset is relative to the DICT's own
    // start. Unknown operators are ignored: real Private DICTs carry hints,
    // blues and widths this outline path does not read.
    if (!cid_keyed) {
    if (private_off > length || static_cast<std::size_t>(private_off) + private_size > length) return false;
    const std::size_t private_abs = static_cast<std::size_t>(offset) + private_off;
    const std::size_t priv_end = private_abs + private_size;
    std::size_t lsubrs_rel = 0;
    bool have_lsubrs = false;
    sp = 0;
    pc = private_abs;
    while (pc < priv_end) {
        double value = 0.0;
        if (cff_dict_operand(m_data, pc, priv_end, value)) {
            if (sp >= 48) return false;
            stack[sp++] = value;
            continue;
        }
        if (pc >= priv_end) return false;
        const uint8_t b0 = m_data[pc++];
        int op = b0;
        if (b0 == 12) {
            if (pc >= priv_end) return false;
            op = 1200 + m_data[pc++];
        }
        if (op == 19) { // Subrs: relative to the Private DICT's own start
            if (sp < 1) return false;
            lsubrs_rel = static_cast<std::size_t>(stack[sp - 1]);
            have_lsubrs = true;
        }
        sp = 0;
    }
    if (have_lsubrs) {
        if (lsubrs_rel > private_size ||
            !read_cff_index(static_cast<uint32_t>(private_abs + lsubrs_rel),
                            static_cast<uint32_t>(end), m_cff_lsubrs)) {
            return false;
        }
        m_cff_lsubr_bias = cff_subr_bias(m_cff_lsubrs.count);
    }
    } else {
        // A CID-keyed face: FDArray (an INDEX of Font DICTs) and FDSelect
        // are required, and every FD they name must exist. Each Font DICT
        // carries its own Private [size, offset] -- table-relative, like the
        // Top DICT's -- with its own Subrs, and may override the FontMatrix.
        // Unknown operators are ignored: real Font DICTs carry FontName.
        if (fdarray_off == 0 || fdselect_off == 0 ||
            fdarray_off >= length || fdselect_off >= length) {
            return false;
        }
        CffIndex fdarray;
        if (!read_cff_index(static_cast<uint32_t>(offset) + fdarray_off,
                            static_cast<uint32_t>(end), fdarray)) {
            return false;
        }
        if (fdarray.count < 1 || fdarray.count > 256) return false;
        for (uint32_t f = 0; f < fdarray.count; ++f) {
            CffFd fd;
            std::size_t dpc = fdarray.start(f);
            const std::size_t dict_end = fdarray.end(f);
            bool have_fd_private = false, have_fd_matrix = false;
            uint32_t fd_priv_off = 0, fd_priv_size = 0;
            double fdm[6] = {0.001, 0.0, 0.0, 0.001, 0.0, 0.0};
            int fsp = 0;
            double fstack[48];
            while (dpc < dict_end) {
                double value = 0.0;
                if (cff_dict_operand(m_data, dpc, dict_end, value)) {
                    if (fsp >= 48) return false;
                    fstack[fsp++] = value;
                    continue;
                }
                if (dpc >= dict_end) return false;
                const uint8_t b0 = m_data[dpc++];
                int op = b0;
                if (b0 == 12) {
                    if (dpc >= dict_end) return false;
                    op = 1200 + m_data[dpc++];
                }
                if (op == 18) { // Private [size, offset]
                    if (fsp < 2) return false;
                    fd_priv_size = static_cast<uint32_t>(fstack[fsp - 2]);
                    fd_priv_off = static_cast<uint32_t>(fstack[fsp - 1]);
                    have_fd_private = true;
                } else if (op == 1207) { // FontMatrix
                    if (fsp < 6) return false;
                    for (int i = 0; i < 6; ++i) fdm[i] = fstack[fsp - 6 + i];
                    have_fd_matrix = true;
                }
                fsp = 0;
            }
            if (have_fd_private) {
                if (fd_priv_off > length ||
                    static_cast<std::size_t>(fd_priv_off) + fd_priv_size > length) {
                    return false;
                }
                const std::size_t pabs = static_cast<std::size_t>(offset) + fd_priv_off;
                const std::size_t pend = pabs + fd_priv_size;
                std::size_t rel = 0;
                bool have_rel = false;
                fsp = 0;
                std::size_t ppc = pabs;
                while (ppc < pend) {
                    double value = 0.0;
                    if (cff_dict_operand(m_data, ppc, pend, value)) {
                        if (fsp >= 48) return false;
                        fstack[fsp++] = value;
                        continue;
                    }
                    if (ppc >= pend) return false;
                    const uint8_t b0 = m_data[ppc++];
                    int op = b0;
                    if (b0 == 12) {
                        if (ppc >= pend) return false;
                        op = 1200 + m_data[ppc++];
                    }
                    if (op == 19) { // Subrs: relative to this Private DICT
                        if (fsp < 1) return false;
                        rel = static_cast<std::size_t>(fstack[fsp - 1]);
                        have_rel = true;
                    }
                    fsp = 0;
                }
                if (have_rel) {
                    if (rel > fd_priv_size ||
                        !read_cff_index(static_cast<uint32_t>(pabs + rel),
                                        static_cast<uint32_t>(end), fd.lsubrs)) {
                        return false;
                    }
                    fd.lsubr_bias = cff_subr_bias(fd.lsubrs.count);
                }
            }
            if (have_fd_matrix) {
                for (int i = 0; i < 6; ++i) fd.matrix[i] = static_cast<float>(fdm[i] * m_units_per_em);
                fd.have_matrix = true;
            }
            m_cff_fds.push_back(fd);
        }
        // FDSelect: format 0 is numGlyphs FD bytes; format 3 is contiguous
        // (first, fd) ranges plus a sentinel that must equal numGlyphs.
        // Anything else refuses, as does an FD the FDArray does not have.
        const std::size_t sel = static_cast<std::size_t>(offset) + fdselect_off;
        if (m_data[sel] == 0) {
            if (sel + 1 + m_num_glyphs > end) return false;
            m_cff_fdselect.assign(m_data.begin() + sel + 1,
                                  m_data.begin() + sel + 1 + m_num_glyphs);
            for (const uint8_t fdi : m_cff_fdselect) {
                if (fdi >= m_cff_fds.size()) return false;
            }
        } else if (m_data[sel] == 3) {
            if (sel + 3 > end) return false;
            const uint16_t ranges = read_u16_be(m_data, sel + 1);
            if (ranges == 0 || sel + 3 + ranges * 3 + 2 > end) return false;
            const uint16_t sentinel = read_u16_be(m_data, sel + 3 + ranges * 3);
            if (sentinel != m_num_glyphs) return false;
            m_cff_fdselect.assign(m_num_glyphs, 0);
            std::size_t at = sel + 3;
            uint16_t covered = 0;
            for (uint16_t r = 0; r < ranges; ++r, at += 3) {
                const uint16_t first = read_u16_be(m_data, at);
                const uint8_t fdi = m_data[at + 2];
                if (first != covered) return false; // contiguous, ascending
                if (fdi >= m_cff_fds.size()) return false;
                covered = (r + 1 < ranges) ? read_u16_be(m_data, at + 3) : sentinel;
                if (covered > m_num_glyphs || covered < first) return false;
                for (uint16_t g = first; g < covered; ++g) m_cff_fdselect[g] = fdi;
            }
            if (covered != m_num_glyphs) return false;
        } else {
            return false;
        }
        m_cff_cid = true;
    }

    // Only a name-keyed CFF 1 charset maps SIDs to glyph names. For CID/CFF2
    // this leaves the lookup empty, as it was before seac support.
    parse_cff_charset(offset, length, charset_off);

    // The FontMatrix maps charstring units to text space; scaled by the
    // head's units-per-em it maps them to the font units the glyf pipeline
    // already works in. 0.001 with a 1000-upem head is the identity.
    for (int i = 0; i < 6; ++i) m_cff_matrix[i] = static_cast<float>(matrix[i] * m_units_per_em);

    // A charstring that cannot be run to its end refuses the face. For a
    // CID-keyed face every glyph's charstring is run to its end here, at
    // load; a name-keyed face keeps the 995 contract (a bomb there loads
    // and the burning glyph draws nothing -- the browser refuses it, and
    // that row is #995's ground, not this slice's).
    if (m_cff_cid && !cff_charstrings_run_to_end()) return false;

    m_cff_loaded = true;
    return true;
}

/// One charstring execution: the operand stack, the 32-slot transient array,
/// the pen, and the contours built so far. Contours hold pixel-space points,
/// mapped through the FontMatrix and the caller's transform as they are
/// appended, so emitting them is the same edge push the glyf path makes.
struct TrueTypeFont::CffState {
    const TrueTypeFont* self{nullptr};
    // The argument stack: 48 deep for CFF 1, 513 for CFF2 (the caps both
    // sanitizers enforce), so the array is the CFF2 bound and push() caps by
    // mode.
    float stack[513]{};
    int sp{0};
    float trans[32]{};
    bool got_width{false};
    int stem_count{0};
    int hintmask_bytes{0};
    float x{0.0f}, y{0.0f};
    bool path_open{false};
    std::vector<std::vector<std::pair<float, float>>> contours;
    std::vector<std::pair<float, float>> current;
    std::size_t ops{0};
    bool done{false};
    bool failed{false};
    uint32_t rng{0x9E3779B9u};
    // CFF2 (Phase 1097): no width parsing, no endchar/return, and blend
    // operators whose deltas name items of the face's ItemVariationStore.
    // vsindex is the item the next blend reads its delta count for; it can
    // be set once, before the first blend, from the charstring or from the
    // FD's Private DICT.
    bool cff2{false};
    const std::vector<uint16_t>* region_counts{nullptr};
    int vsindex{0};
    bool vsindex_seen{false};
    bool blend_seen{false};
    // The glyph being executed and the one-level seac component transform.
    // A component is a fresh charstring execution, but retains the caller's
    // FontMatrix and outer glyph transform. seac_allowed is false in a
    // component, so a component cannot start another seac.
    uint16_t glyph_id{0};
    bool glyph_id_valid{false};
    bool seac_allowed{true};
    float seac_dx{0.0f}, seac_dy{0.0f};
    // the transform of this glyph
    float a{1.0f}, b{0.0f}, c{0.0f}, d{1.0f};
    float tx{0.0f}, ty{0.0f};
    float scale{1.0f};
    float baseline_y{0.0f};
    // whose subroutines and FontMatrix this glyph executes with: the face's
    // own for a name-keyed CFF, the FD's for a CID-keyed one or a CFF2
    const CffIndex* lsubrs{nullptr};
    int lsubr_bias{107};
    const float* matrix{nullptr};
    // load-time validation: the glyph's own bytes ended in a return, the way
    // OTS distinguishes a charstring that ran off its end from one that ended
    // (a subroutine's return ends the subroutine, not the glyph)
    bool returned{false};

    bool push(float v) {
        if (sp >= (cff2 ? 513 : 48)) return false;
        stack[sp++] = v;
        return true;
    }
    float pop() {
        if (sp <= 0) {
            failed = true;
            return 0.0f;
        }
        return stack[--sp];
    }
    /// popallWidth: on the first operator that can carry one, a leading width
    /// rides the stack. `even_odd` is 1 for the single-argument movetos, 0 for
    /// everything else, and the width is present exactly when the count's
    /// parity disagrees with it. A CFF2 charstring carries no width at all.
    void take_width(int even_odd) {
        if (!got_width) {
            got_width = true;
            if (cff2) return;
            if ((even_odd != 0) ^ (sp % 2 != 0)) {
                if (sp < 1) {
                    failed = true;
                    return;
                }
                for (int i = 1; i < sp; ++i) stack[i - 1] = stack[i];
                --sp;
            }
        }
    }
    /// Start one seac component from a copy of the composite's configured
    /// state. The copy retains self, subrs, matrix and the outer transform;
    /// all charstring-local state starts over. One level is deliberate: a
    /// component containing endchar/seac is refused rather than expanded into
    /// an unbounded tree.
    void reset_for_seac_component(uint16_t glyph, float dx, float dy) {
        sp = 0;
        got_width = false;
        stem_count = 0;
        hintmask_bytes = 0;
        x = y = 0.0f;
        path_open = false;
        contours.clear();
        current.clear();
        ops = 0;
        done = false;
        failed = false;
        returned = false;
        rng = 0x9E3779B9u;
        glyph_id = glyph;
        glyph_id_valid = true;
        seac_allowed = false;
        seac_dx = dx;
        seac_dy = dy;
        std::fill(std::begin(trans), std::end(trans), 0.0f);
    }
    TrueTypeFont::Vec2 map(float cx, float cy) const {
        // charstring units -> font units (FontMatrix, pre-scaled by upem).
        // seac's adx/ady are charstring coordinates too: translate before
        // the matrix, just as fontTools' component transform does.
        const float* m = matrix ? matrix : self->m_cff_matrix;
        cx += seac_dx;
        cy += seac_dy;
        const float fx = m[0] * cx + m[2] * cy + m[4];
        const float fy = m[1] * cx + m[3] * cy + m[5];
        // font units -> pixels, the same mapping the glyf path applies
        const float ux = a * fx + c * fy + tx;
        const float uy = b * fx + d * fy + ty;
        return TrueTypeFont::Vec2{ux * scale, baseline_y - uy * scale};
    }
    void move_to(float nx, float ny) {
        close_contour();
        x = nx;
        y = ny;
        if (contours.size() >= 1024) {
            failed = true;
            return;
        }
        current.clear();
        const TrueTypeFont::Vec2 p = map(x, y);
        current.emplace_back(p.x, p.y);
        path_open = true;
    }
    void line_to(float nx, float ny) {
        x = nx;
        y = ny;
        if (current.size() >= 16384) {
            failed = true;
            return;
        }
        const TrueTypeFont::Vec2 p = map(x, y);
        current.emplace_back(p.x, p.y);
    }
    void curve_to(float c1x, float c1y, float c2x, float c2y, float ex, float ey) {
        const TrueTypeFont::Vec2 p0 = map(x, y);
        const TrueTypeFont::Vec2 p1 = map(c1x, c1y);
        const TrueTypeFont::Vec2 p2 = map(c2x, c2y);
        const TrueTypeFont::Vec2 p3 = map(ex, ey);
        if (current.size() + 32 > 16384) {
            failed = true;
            return;
        }
        // A quadratic curve is exactly a cubic: the control points of the
        // cubic form are two thirds of the way from the endpoints to the quad
        // control. Faces whose TrueType twin carries quads -- the common CFF
        // webfont, converted by every web pipeline -- arrive as exactly that
        // cubic form, so recover the quad control and flatten with the quad
        // flattener the glyf path uses: the same polyline, hence the same
        // eight-bit coverage, fringe pixel for fringe pixel. A control point
        // that does not round-trip (a genuine cubic) keeps the cubic
        // flattener.
        const float qx1 = 1.5f * p1.x - 0.5f * p0.x;
        const float qy1 = 1.5f * p1.y - 0.5f * p0.y;
        const float qx2 = 1.5f * p2.x - 0.5f * p3.x;
        const float qy2 = 1.5f * p2.y - 0.5f * p3.y;
        if (std::fabs(qx1 - qx2) <= 1e-3f && std::fabs(qy1 - qy2) <= 1e-3f) {
            flatten_quad_bezier(p0.x, p0.y, 0.5f * (qx1 + qx2), 0.5f * (qy1 + qy2),
                                p3.x, p3.y, 0, current);
        } else {
            flatten_cubic_bezier(p0.x, p0.y, p1.x, p1.y, p2.x, p2.y, p3.x, p3.y, 0, current);
        }
        x = ex;
        y = ey;
    }
    void close_contour() {
        if (path_open && current.size() >= 2) {
            contours.push_back(std::move(current));
        }
        current.clear();
        path_open = false;
    }
    void random_push() {
        rng = rng * 1103515245u + 12345u;
        const float v = static_cast<float>((rng >> 8) & 0xFFFFFFu) / 16777216.0f;
        if (!push(v)) failed = true;
    }
};

bool TrueTypeFont::cff_exec(uint32_t start, uint32_t end, CffState& st, int depth) const {
    if (depth > 48) return false;
    std::size_t pc = start;
    const std::size_t stop = end;
    while (pc < stop) {
        if (++st.ops > 400000 || st.failed) return false;
        if (st.done) return true;
        const uint8_t b0 = m_data[pc++];
        float args[513];
        int na = 0;
        auto flush_args = [&]() {
            for (int i = 0; i < st.sp; ++i) args[i] = st.stack[i];
            na = st.sp;
            st.sp = 0;
        };
        if (b0 == 28) {
            if (pc + 2 > stop) return false;
            const int16_t v = static_cast<int16_t>(static_cast<uint16_t>(m_data[pc] << 8) | m_data[pc + 1]);
            pc += 2;
            if (!st.push(static_cast<float>(v))) return false;
            continue;
        }
        if (b0 == 255) {
            if (pc + 4 > stop) return false;
            const uint32_t raw = (static_cast<uint32_t>(m_data[pc]) << 24) |
                                 (static_cast<uint32_t>(m_data[pc + 1]) << 16) |
                                 (static_cast<uint32_t>(m_data[pc + 2]) << 8) | m_data[pc + 3];
            pc += 4;
            if (!st.push(static_cast<float>(static_cast<int32_t>(raw)) / 65536.0f)) return false;
            continue;
        }
        if (b0 >= 32 && b0 <= 246) {
            if (!st.push(static_cast<float>(b0) - 139.0f)) return false;
            continue;
        }
        if (b0 >= 247 && b0 <= 250) {
            if (pc >= stop) return false;
            if (!st.push(static_cast<float>((b0 - 247) * 256 + m_data[pc++] + 108))) return false;
            continue;
        }
        if (b0 >= 251 && b0 <= 254) {
            if (pc >= stop) return false;
            if (!st.push(-static_cast<float>((b0 - 251) * 256 + m_data[pc++] + 108))) return false;
            continue;
        }

        switch (b0) {
            case 1: case 3: case 18: case 23: { // hstem, vstem, hstemhm, vstemhm
                st.take_width(0);
                st.stem_count += st.sp / 2;
                st.sp = 0;
                break;
            }
            case 19: case 20: { // hintmask, cntrmask
                if (st.hintmask_bytes == 0) {
                    st.take_width(0);
                    st.stem_count += st.sp / 2;
                    st.sp = 0;
                    st.hintmask_bytes = (st.stem_count + 7) / 8;
                }
                if (pc + st.hintmask_bytes > stop) return false;
                pc += st.hintmask_bytes;
                break;
            }
            case 21: { // rmoveto
                st.take_width(0);
                if (st.sp < 2) return false;
                flush_args();
                st.move_to(st.x + args[0], st.y + args[1]);
                break;
            }
            case 22: { // hmoveto
                st.take_width(1);
                if (st.sp < 1) return false;
                flush_args();
                st.move_to(st.x + args[0], st.y);
                break;
            }
            case 4: { // vmoveto
                st.take_width(1);
                if (st.sp < 1) return false;
                flush_args();
                st.move_to(st.x, st.y + args[0]);
                break;
            }
            case 5: { // rlineto: {dx dy}+
                flush_args();
                if (na < 2 || na % 2 != 0) return false;
                for (int i = 0; i + 1 < na; i += 2) st.line_to(st.x + args[i], st.y + args[i + 1]);
                break;
            }
            case 6: case 7: { // hlineto / vlineto: alternating horizontal/vertical
                flush_args();
                if (na < 1) return false;
                bool horizontal = b0 == 6;
                for (int i = 0; i < na; ++i) {
                    if (horizontal) st.line_to(st.x + args[i], st.y);
                    else st.line_to(st.x, st.y + args[i]);
                    horizontal = !horizontal;
                }
                break;
            }
            case 8: { // rrcurveto: {dx1 dy1 dx2 dy2 dx3 dy3}+
                flush_args();
                if (na < 6 || na % 6 != 0) return false;
                for (int i = 0; i + 5 < na; i += 6) {
                    st.curve_to(st.x + args[i], st.y + args[i + 1],
                                st.x + args[i] + args[i + 2], st.y + args[i + 1] + args[i + 3],
                                st.x + args[i] + args[i + 2] + args[i + 4],
                                st.y + args[i + 1] + args[i + 3] + args[i + 5]);
                }
                break;
            }
            case 24: { // rcurveline: {six-arg curve}+ two-arg line
                flush_args();
                if (na < 2 || (na - 2) % 6 != 0) return false;
                for (int i = 0; i + 5 <= na - 2; i += 6) {
                    st.curve_to(st.x + args[i], st.y + args[i + 1],
                                st.x + args[i] + args[i + 2], st.y + args[i + 1] + args[i + 3],
                                st.x + args[i] + args[i + 2] + args[i + 4],
                                st.y + args[i + 1] + args[i + 3] + args[i + 5]);
                }
                st.line_to(st.x + args[na - 2], st.y + args[na - 1]);
                break;
            }
            case 25: { // rlinecurve: {two-arg line}+ six-arg curve
                flush_args();
                if (na < 6 || (na - 6) % 2 != 0) return false;
                for (int i = 0; i + 1 < na - 6; i += 2) st.line_to(st.x + args[i], st.y + args[i + 1]);
                st.curve_to(st.x + args[na - 6], st.y + args[na - 5],
                            st.x + args[na - 6] + args[na - 4], st.y + args[na - 5] + args[na - 3],
                            st.x + args[na - 6] + args[na - 4] + args[na - 2],
                            st.y + args[na - 5] + args[na - 3] + args[na - 1]);
                break;
            }
            case 26: { // vvcurveto: dx1? {dya dxb dyb dyc}+
                flush_args();
                float dx1 = 0.0f;
                int i = 0;
                if (na % 2 != 0) dx1 = args[i++];
                if ((na - i) % 4 != 0) return false;
                for (; i + 3 < na; i += 4) {
                    st.curve_to(st.x + dx1, st.y + args[i],
                                st.x + dx1 + args[i + 1], st.y + args[i] + args[i + 2],
                                st.x + dx1 + args[i + 1],
                                st.y + args[i] + args[i + 2] + args[i + 3]);
                    dx1 = 0.0f;
                }
                break;
            }
            case 27: { // hhcurveto: dy1? {dxa dxb dyb dxc}+
                flush_args();
                float dy1 = 0.0f;
                int i = 0;
                if (na % 2 != 0) dy1 = args[i++];
                if ((na - i) % 4 != 0) return false;
                for (; i + 3 < na; i += 4) {
                    st.curve_to(st.x + args[i], st.y + dy1,
                                st.x + args[i] + args[i + 1], st.y + dy1 + args[i + 2],
                                st.x + args[i] + args[i + 1] + args[i + 3],
                                st.y + dy1 + args[i + 2]);
                    dy1 = 0.0f;
                }
                break;
            }
            case 30: case 31: { // vhcurveto / hvcurveto, alternating
                // Each group is four deltas; one trailing delta may complete
                // the last curve. vcurveto appends (0, dya), (dxb, dyb),
                // (dxc, dyc); hcurveto appends (dxa, 0), (dxb, dyb),
                // (dxc, dyc) — with the optional trailing delta the endpoint
                // offset of the side that just moved, exactly as the Type 2
                // spec's alternation defines it.
                flush_args();
                bool vertical = b0 == 30;
                int i = 0;
                while (i < na) {
                    if (i + 4 > na) return false;
                    const bool has_last = (na - i == 5);
                    if (vertical) {
                        // (0, dya), (dxb, dyb), (dxc, dyc): dyc is the
                        // trailing delta when one remains, else zero.
                        st.curve_to(st.x, st.y + args[i],
                                    st.x + args[i + 1], st.y + args[i] + args[i + 2],
                                    st.x + args[i + 1] + args[i + 3],
                                    st.y + args[i] + args[i + 2] + (has_last ? args[i + 4] : 0.0f));
                    } else {
                        // (dxa, 0), (dxb, dyb), (dxc, dyc): dxc is the
                        // trailing delta when one remains, else zero.
                        st.curve_to(st.x + args[i], st.y,
                                    st.x + args[i] + args[i + 1], st.y + args[i + 2],
                                    st.x + args[i] + args[i + 1] + (has_last ? args[i + 4] : 0.0f),
                                    st.y + args[i + 2] + args[i + 3]);
                    }
                    i += has_last ? 5 : 4;
                    vertical = !vertical;
                }
                break;
            }
            case 10: { // callsubr
                if (st.sp < 1) return false;
                const int idx = static_cast<int>(st.pop()) + st.lsubr_bias;
                if (st.lsubrs == nullptr || idx < 0 ||
                    static_cast<uint32_t>(idx) >= st.lsubrs->count) return false;
                if (!cff_exec(st.lsubrs->start(static_cast<uint32_t>(idx)),
                              st.lsubrs->end(static_cast<uint32_t>(idx)), st, depth + 1)) {
                    return false;
                }
                break;
            }
            case 29: { // callgsubr
                if (st.sp < 1) return false;
                const int idx = static_cast<int>(st.pop()) + m_cff_gsubr_bias;
                if (idx < 0 || static_cast<uint32_t>(idx) >= m_cff_gsubrs.count) return false;
                if (!cff_exec(m_cff_gsubrs.start(static_cast<uint32_t>(idx)),
                              m_cff_gsubrs.end(static_cast<uint32_t>(idx)), st, depth + 1)) {
                    return false;
                }
                break;
            }
            case 15: { // vsindex (CFF2): pick the item the blends read
                if (!st.cff2) return false;
                if (st.sp != 1 || st.blend_seen || st.vsindex_seen) return false;
                const int v = static_cast<int>(st.stack[0]);
                if (!st.region_counts ||
                    v < 0 || static_cast<std::size_t>(v) >= st.region_counts->size()) {
                    return false;
                }
                st.vsindex = v;
                st.vsindex_seen = true;
                st.sp = 0;
                break;
            }
            case 16: { // blend (CFF2): keep the first n defaults, drop the
                // n*k deltas that follow them -- at the default coordinates
                // every delta is zero, so what stays is what draws
                if (!st.cff2) return false;
                if (st.sp < 1) return false;
                if (!st.region_counts ||
                    st.vsindex < 0 ||
                    static_cast<std::size_t>(st.vsindex) >= st.region_counts->size()) {
                    return false;
                }
                const std::size_t k = (*st.region_counts)[static_cast<std::size_t>(st.vsindex)];
                const int64_t n = static_cast<int64_t>(st.stack[st.sp - 1]);
                if (n < 0 || st.sp < n * (static_cast<int64_t>(k) + 1) + 1) return false;
                st.sp = static_cast<int>(st.sp - 1 - n * static_cast<int64_t>(k));
                st.blend_seen = true;
                break;
            }
            case 11: // return
                // CFF2 has no return: a subroutine ends by running out of
                // bytes, and the operator itself refuses the face.
                if (st.cff2) return false;
                if (depth == 0) st.returned = true;
                return true;
            case 14: { // endchar (CFF2 refuses it: no glyph terminator)
                if (st.cff2) return false;
                st.take_width(0); // 0/1 operands: plain endchar; 4/5: seac
                if (st.failed) return false;
                if (st.sp == 4) {
                    // TN 5177 appendix C: adx ady bchar achar. A fifth
                    // leading operand was removed as the optional width by
                    // take_width above. The last two are StandardEncoding
                    // character codes, never glyph IDs.
                    const float adx = st.stack[0], ady = st.stack[1];
                    const float bcode = st.stack[2], acode = st.stack[3];
                    if (!st.seac_allowed || st.self->m_cff_cid ||
                        !std::isfinite(adx) || !std::isfinite(ady) ||
                        !std::isfinite(bcode) || !std::isfinite(acode) ||
                        std::trunc(bcode) != bcode || std::trunc(acode) != acode ||
                        bcode < 0.0f || bcode > 255.0f ||
                        acode < 0.0f || acode > 255.0f) {
                        st.failed = true;
                        return false;
                    }
                    uint16_t base_id = 0, accent_id = 0;
                    if (!st.self->cff_standard_glyph(static_cast<uint8_t>(bcode), base_id) ||
                        !st.self->cff_standard_glyph(static_cast<uint8_t>(acode), accent_id) ||
                        !st.glyph_id_valid || base_id == st.glyph_id ||
                        accent_id == st.glyph_id) {
                        st.failed = true;
                        return false;
                    }

                    // Resolve and execute both components before adding any
                    // contour to the composite. Each gets a fresh bounded
                    // charstring state and cannot itself start a seac.
                    CffState base = st, accent = st;
                    base.reset_for_seac_component(base_id, 0.0f, 0.0f);
                    accent.reset_for_seac_component(accent_id, adx, ady);
                    if (!st.self->cff_exec(st.self->m_cff_charstrings.start(base_id),
                                           st.self->m_cff_charstrings.end(base_id), base, 0) ||
                        !base.done || base.failed ||
                        !st.self->cff_exec(st.self->m_cff_charstrings.start(accent_id),
                                           st.self->m_cff_charstrings.end(accent_id), accent, 0) ||
                        !accent.done || accent.failed) {
                        st.failed = true;
                        return false;
                    }
                    st.close_contour();
                    // Do not let the two component states multiply the
                    // per-glyph contour/point caps. The one-level bound is
                    // not a licence to exceed the existing pipeline's cap.
                    std::size_t contour_count = st.contours.size() +
                                                base.contours.size() + accent.contours.size();
                    std::size_t point_count = 0;
                    for (const auto& contour : st.contours) point_count += contour.size();
                    for (const auto& contour : base.contours) point_count += contour.size();
                    for (const auto& contour : accent.contours) point_count += contour.size();
                    if (contour_count > 1024 || point_count > 16384) {
                        st.failed = true;
                        return false;
                    }
                    for (auto& contour : base.contours) st.contours.push_back(std::move(contour));
                    for (auto& contour : accent.contours) st.contours.push_back(std::move(contour));
                    st.sp = 0;
                    st.done = true;
                    return true;
                }
                if (st.sp != 0) {
                    // Other operand counts are not a plain endchar or seac.
                    // Keep the old draw-nothing behavior for unsupported
                    // seac (including CID-keyed and CFF2 faces).
                    st.failed = true;
                    return false;
                }
                st.close_contour();
                st.done = true;
                return true;
            }
            case 12: { // two-byte escape
                if (pc >= stop) return false;
                const uint8_t esc = m_data[pc++];
                // CFF2 keeps only the flex family: the arithmetic, logic,
                // storage and random operators the sanitizer refuses (and
                // with them the CFF 1 legacy hstem3/vstem3/div) are gone.
                if (st.cff2 && esc != 34 && esc != 35 && esc != 36 && esc != 37) {
                    return false;
                }
                switch (esc) {
                    case 3: case 4: case 5: case 9: case 10: case 11: case 12:
                    case 14: case 15: case 18: case 20: case 21: case 22:
                    case 23: case 24: case 26: case 27: case 28: case 29: case 30: {
                        flush_args();
                        switch (esc) {
                            case 3: if (na < 2) return false; st.push((args[na-1] != 0 && args[na-2] != 0) ? 1.0f : 0.0f); break;
                            case 4: if (na < 2) return false; st.push((args[na-1] != 0 || args[na-2] != 0) ? 1.0f : 0.0f); break;
                            case 5: if (na < 1) return false; st.push(args[na-1] == 0 ? 1.0f : 0.0f); break;
                            case 9: if (na < 1) return false; st.push(std::fabs(args[na-1])); break;
                            case 10: if (na < 2) return false; st.push(args[na-2] + args[na-1]); break;
                            case 11: if (na < 2) return false; st.push(args[na-2] - args[na-1]); break;
                            case 12: if (na < 2 || args[na-1] == 0) return false; st.push(args[na-2] / args[na-1]); break;
                            case 14: if (na < 1) return false; st.push(-args[na-1]); break;
                            case 15: if (na < 2) return false; st.push(args[na-2] == args[na-1] ? 1.0f : 0.0f); break;
                            case 18: break; // drop
                            case 20: if (na < 2) return false; st.trans[static_cast<int>(args[na-1]) & 31] = args[na-2]; break;
                            case 21: if (na < 1) return false; st.push(st.trans[static_cast<int>(args[na-1]) & 31]); break;
                            case 22: if (na < 4) return false; st.push(args[na-4] > args[na-3] ? args[na-2] : args[na-1]); break;
                            case 23: st.random_push(); break;
                            case 24: if (na < 2) return false; st.push(args[na-2] * args[na-1]); break;
                            case 26: if (na < 1 || args[na-1] < 0) return false; st.push(std::sqrt(args[na-1])); break;
                            case 27: if (na < 1) return false; st.push(args[na-1]); break; // dup
                            case 28: if (na < 2) return false; st.push(args[na-1]); st.push(args[na-2]); break; // exch
                            case 29: { if (na < 1) return false;
                                const int i = static_cast<int>(args[na-1]);
                                if (i < 0 || i >= na) return false;
                                st.push(args[na - 1 - i]); break; } // index
                            case 30: { if (na < 2) return false; // roll: n j — shift the top n entries up by j, wrapping
                                const int n = static_cast<int>(args[na-2]);
                                const int j = static_cast<int>(args[na-1]);
                                if (n < 0 || n > na - 2) return false;
                                if (n > 1 && j % n != 0) {
                                    const int shift = ((j % n) + n) % n;
                                    float rolled[64];
                                    for (int i = 0; i < n; ++i) rolled[i] = args[na - 2 - n + ((i - shift + n) % n)];
                                    for (int i = 0; i < na - 2 - n; ++i) st.push(args[i]);
                                    for (int i = 0; i < n; ++i) st.push(rolled[i]);
                                } else {
                                    for (int i = 0; i < na - 2; ++i) st.push(args[i]);
                                }
                                break; }
                            default: return false;
                        }
                        // Rebuild the stack for the operators that consumed
                        // nothing: everything above pushed or left it empty.
                        break;
                    }
                    case 0: break; // ignore
                    case 34: { // hflex
                        flush_args();
                        if (na < 7) return false;
                        const float x0 = st.x, y0 = st.y;
                        const float dy2 = args[2];
                        st.curve_to(x0 + args[0], y0,
                                    x0 + args[0] + args[1], y0 + dy2,
                                    x0 + args[0] + args[1] + args[3], y0);
                        const float x1 = st.x, y1 = st.y;
                        st.curve_to(x1 + args[4], y1,
                                    x1 + args[4] + args[5], y1 - dy2,
                                    x1 + args[4] + args[5] + args[6], y1);
                        break;
                    }
                    case 35: { // flex
                        flush_args();
                        if (na < 13) return false;
                        st.curve_to(st.x + args[0], st.y + args[1], st.x + args[2], st.y + args[3], st.x + args[4], st.y + args[5]);
                        st.curve_to(st.x + args[6], st.y + args[7], st.x + args[8], st.y + args[9], st.x + args[10], st.y + args[11]);
                        break;
                    }
                    case 36: { // hflex1
                        flush_args();
                        if (na < 9) return false;
                        const float x0 = st.x, y0 = st.y;
                        const float dy6 = -(args[1] + args[3] + args[7]);
                        st.curve_to(x0 + args[0], y0 + args[1],
                                    x0 + args[0] + args[2], y0 + args[1] + args[3],
                                    x0 + args[0] + args[2] + args[4], y0);
                        const float x1 = st.x, y1 = st.y;
                        st.curve_to(x1 + args[5], y1,
                                    x1 + args[5] + args[6], y1 + args[7],
                                    x1 + args[5] + args[6] + args[8], y1 + dy6);
                        break;
                    }
                    case 37: { // flex1
                        flush_args();
                        if (na < 11) return false;
                        float sx = 0.0f, sy = 0.0f;
                        for (int i = 0; i < 5; ++i) sx += args[2 * i];
                        for (int i = 0; i < 5; ++i) sy += args[2 * i + 1];
                        const bool horizontal = std::fabs(sx) > std::fabs(sy);
                        const float dx6 = horizontal ? args[10] : -sx;
                        const float dy6 = horizontal ? -sy : args[10];
                        const float x0 = st.x, y0 = st.y;
                        st.curve_to(x0 + args[0], y0 + args[1],
                                    x0 + args[0] + args[2], y0 + args[1] + args[3],
                                    x0 + args[0] + args[2] + args[4], y0 + args[1] + args[3] + args[5]);
                        const float x1 = st.x, y1 = st.y;
                        st.curve_to(x1 + args[6], y1 + args[7],
                                    x1 + args[6] + args[8], y1 + args[7] + args[9],
                                    x1 + args[6] + args[8] + dx6, y1 + args[7] + args[9] + dy6);
                        break;
                    }
                    default:
                        return false;
                }
                break;
            }
            default:
                return false;
        }
    }
    // A CFF2 charstring ends by running out of bytes: there is no endchar,
    // so the run-to-end probe grades the natural end the way the CFF 1 one
    // grades endchar and return -- and the path a glyph ends on closes
    // here, as endchar closes the one a CFF 1 glyph ends on.
    if (st.cff2 && depth == 0) {
        st.close_contour();
        st.done = true;
    }
    return true;
}

// A charstring that cannot be run to its end refuses the face. The
// browser's webfont sanitizer runs every glyph's charstring to its end
// before the face is usable at all and refuses the font whole when one
// cannot -- a subroutine that calls itself without end (OTS caps the
// nesting; here the depth guard), a call to a subroutine the INDEX does
// not have, a glyph that runs off its end without endchar or return --
// and since a page can ask for any glyph of the face, the face is
// validated here, at load, for every glyph, with its own FD's
// subroutines and matrix. seac composition (endchar with operands) runs
// to its end and draws nothing by design in this engine; it is not a
// refusal. This grades the CID-keyed slice: a name-keyed face keeps the
// 995 contract, whose bomb fixture loads and draws nothing.
bool TrueTypeFont::cff_charstrings_run_to_end() const {
    for (uint16_t g = 0; g < m_num_glyphs; ++g) {
        CffState probe;
        probe.self = this;
        probe.glyph_id = g;
        probe.glyph_id_valid = true;
        probe.cff2 = m_cff2;
        probe.region_counts = &m_cff_region_counts;
        if (m_cff_cid || m_cff2) {
            if (g >= m_cff_fdselect.size()) return false;
            const uint8_t fdi = m_cff_fdselect[g];
            if (fdi >= m_cff_fds.size()) return false;
            probe.lsubrs = &m_cff_fds[fdi].lsubrs;
            probe.lsubr_bias = m_cff_fds[fdi].lsubr_bias;
            probe.matrix = m_cff_fds[fdi].have_matrix ? m_cff_fds[fdi].matrix : m_cff_matrix;
            // CFF2: the FD's Private DICT vsindex is the item its blends
            // start from (a charstring vsindex may still switch once, before
            // the first blend, as the sanitizer allows)
            if (m_cff2) {
                probe.vsindex = m_cff_fds[fdi].vsindex;
            }
        } else {
            probe.lsubrs = &m_cff_lsubrs;
            probe.lsubr_bias = m_cff_lsubr_bias;
            probe.matrix = m_cff_matrix;
        }
        if (!cff_exec(m_cff_charstrings.start(g), m_cff_charstrings.end(g), probe, 0) &&
            !probe.failed) {
            return false;
        }
        if (!probe.done && !probe.returned && !probe.failed) return false;
    }
    return true;
}

void TrueTypeFont::append_cff_glyph_edges(
    uint16_t glyph_id,
    float scale,
    float baseline_y,
    float a, float b, float c, float d,
    float tx_units, float ty_units,
    int depth,
    std::vector<Edge>& edges_out
) const {
    if (depth > 8) return;
    if (!m_cff_loaded || glyph_id >= m_cff_charstrings.count) return;

    CffState st;
    st.self = this;
    st.glyph_id = glyph_id;
    st.glyph_id_valid = true;
    st.cff2 = m_cff2;
    st.region_counts = &m_cff_region_counts;
    st.a = a; st.b = b; st.c = c; st.d = d;
    st.tx = tx_units; st.ty = ty_units;
    st.scale = scale;
    st.baseline_y = baseline_y;
    st.lsubrs = &m_cff_lsubrs;
    st.lsubr_bias = m_cff_lsubr_bias;
    st.matrix = m_cff_matrix;
    if (m_cff_cid || m_cff2) {
        if (glyph_id >= m_cff_fdselect.size()) return;
        const uint8_t fdi = m_cff_fdselect[glyph_id];
        if (fdi >= m_cff_fds.size()) return;
        const CffFd& fd = m_cff_fds[fdi];
        st.lsubrs = &fd.lsubrs;
        st.lsubr_bias = fd.lsubr_bias;
        st.matrix = fd.have_matrix ? fd.matrix : m_cff_matrix;
        if (m_cff2) st.vsindex = fd.vsindex;
    }
    if (!cff_exec(m_cff_charstrings.start(glyph_id), m_cff_charstrings.end(glyph_id), st, 0)) return;

    for (auto& contour : st.contours) {
        if (contour.size() < 2) continue;
        if (contour.front() != contour.back()) {
            contour.push_back(contour.front());
        }
        for (std::size_t e = 0; e + 1 < contour.size(); ++e) {
            if (std::fabs(contour[e + 1].second - contour[e].second) > 1e-5f) {
                edges_out.push_back(Edge{contour[e].first, contour[e].second,
                                         contour[e + 1].first, contour[e + 1].second});
            }
        }
    }
}

float TrueTypeFont::glyph_ink_top(uint32_t codepoint, float font_size_px) const {
    if (!m_loaded || m_units_per_em == 0) return 0.0f;
    const uint16_t gid = (codepoint < 128) ? m_ascii_glyphs[codepoint] : glyph_index(codepoint);
    if (gid == 0) return 0.0f;
    const float scale = font_size_px / static_cast<float>(m_units_per_em);
    std::vector<Edge> edges;
    append_glyph_edges(gid, scale, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0, edges);
    if (edges.empty()) return 0.0f;
    // The edges run y-down from the baseline (`rasterize_glyph_index` reads
    // the same sign), so the ink's top above the baseline is the negated
    // lowest edge end. Curve extrema between endpoints are ignored, as the
    // rasteriser ignores them: for the flat-topped glyphs this measures
    // (`x`, `H`) the endpoint is the top.
    float min_y = edges.front().y0;
    for (const auto& e : edges) min_y = std::min({min_y, e.y0, e.y1});
    const float top = -min_y;
    if (top <= 0.0f) return 0.0f;
    // FreeType carries bearings in 26.6 fixed point; quantise the same way,
    // with its rounding (1063 units at 40px is 20.76171875px of outline and
    // 20.765625px of bearing, which is what a browser answers for `1ex`).
    return std::round(top * 64.0f) / 64.0f;
}

// ---------------------------------------------------------------------------
// FreeType-compatible glyph rasterization (Phase 1773)
//
// The glyf rasterizer below mirrors FreeType 2.13's smooth renderer
// (src/smooth/ftgrays.c, FT_INT64+DDA paths) and the loader's fixed-point
// scaling/transform arithmetic (FT_MulFix/FT_DivFix in ftcalc.c), so that
// coverage bytes match FreeType's unhinted grayscale masks exactly at
// integer pixel sizes and integer pen positions. Chromium 131's masks for
// DejaVu Sans match the same FreeType setup byte-for-byte (finding 517),
// which is what the H3 dialog gate compares against. CFF outlines keep the
// pre-existing edge rasterizer above.

namespace {

constexpr int64_t kFtOnePixel = 256;  // internal units per pixel (PIXEL_BITS=8, input upscaled x4 from 26.6)

// FT_MulFix(a, b) = ((a*b) + 0x8000 - (ab < 0)) >> 16, arithmetic shift.
inline int64_t ft_mulfix(int64_t a, int64_t b) {
    const int64_t ab = a * b;
    return (ab + 0x8000 - (ab < 0 ? 1 : 0)) >> 16;
}

// FT_DivFix(a, b) for a, b > 0: ((a << 16) + (b >> 1)) / b.
inline int64_t ft_divfix(int64_t a, int64_t b) {
    return ((a << 16) + (b >> 1)) / b;
}

// Exact integer hypot in 16.16 (floor). FreeType's FT_Vector_Length uses a
// trig pseudo-polarize approximation; for identity/uniform matrices the two
// agree exactly, which covers the scaled-component offsets real fonts use.
inline int64_t ft_hypot16(int64_t x, int64_t y) {
    const unsigned __int128 ux = static_cast<unsigned __int128>(x < 0 ? -x : x);
    const unsigned __int128 uy = static_cast<unsigned __int128>(y < 0 ? -y : y);
    const unsigned __int128 s = ux * ux + uy * uy;
    unsigned __int128 lo = 0;
    unsigned __int128 hi = static_cast<unsigned __int128>(1) << 64;
    while (lo + 1 < hi) {
        const unsigned __int128 mid = (lo + hi) >> 1;
        if (mid * mid <= s) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return static_cast<int64_t>(lo);
}

// FT_FILL_RULE for the non-zero fill rule: coverage = area >> 9, negated
// when negative, clamped to 255.
inline uint8_t ft_fill_rule(int64_t area) {
    int64_t coverage = area >> 9;
    if (coverage < 0) {
        coverage = ~coverage;
    }
    if (coverage > 255) {
        coverage = 255;
    }
    return static_cast<uint8_t>(coverage);
}

struct FtCell {
    int64_t cover{0};
    int64_t area{0};
};

class FtGrayRaster {
  public:
    FtGrayRaster(int min_ex, int min_ey, int max_ex, int max_ey)
        : min_ex_(min_ex), min_ey_(min_ey), max_ex_(max_ex), max_ey_(max_ey) {}

    void move_to(int64_t x26, int64_t y26) {
        x_ = x26 * 4;
        y_ = y26 * 4;
        set_cell(trunc(x_), trunc(y_));
    }

    void line_to26(int64_t x26, int64_t y26) { line_to(x26 * 4, y26 * 4); }

    void conic_to26(int64_t cx26, int64_t cy26, int64_t x26, int64_t y26) {
        const int64_t p0x = x_, p0y = y_;
        const int64_t p1x = cx26 * 4, p1y = cy26 * 4;
        const int64_t p2x = x26 * 4, p2y = y26 * 4;
        const int64_t bx = p1x - p0x, by = p1y - p0y;
        const int64_t ax = p2x - p1x - bx, ay = p2y - p1y - by;
        int64_t dx = ax < 0 ? -ax : ax;
        const int64_t dy_abs = ay < 0 ? -ay : ay;
        if (dy_abs > dx) {
            dx = dy_abs;
        }
        if (dx <= kFtOnePixel / 4) {
            line_to(p2x, p2y);
            return;
        }
        int shift = 0;
        while (dx > kFtOnePixel / 4) {
            dx >>= 2;
            ++shift;
        }
        const int64_t rx = ax << (33 - 2 * shift);
        const int64_t ry = ay << (33 - 2 * shift);
        int64_t qx = (bx << (33 - shift)) + (ax << (32 - 2 * shift));
        int64_t qy = (by << (33 - shift)) + (ay << (32 - 2 * shift));
        int64_t px = p0x << 32;
        int64_t py = p0y << 32;
        for (uint32_t count = 1u << shift; count > 0; --count) {
            px += qx;
            py += qy;
            qx += rx;
            qy += ry;
            line_to(px >> 32, py >> 32);
        }
    }

    // Sweep cells into `coverage` (width*height, row-major, top row first).
    void sweep(std::vector<uint8_t>& coverage, int width, int height) const {
        coverage.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
        auto put = [&](int ex, int ey, uint8_t v) {
            const int col = ex - min_ex_;
            const int row = (max_ey_ - 1) - ey;
            if (col >= 0 && col < width && row >= 0 && row < height && v != 0) {
                coverage[static_cast<size_t>(row * width + col)] = v;
            }
        };
        for (int ey = min_ey_; ey < max_ey_; ++ey) {
            const auto row_it = rows_.find(ey);
            if (row_it == rows_.end()) {
                continue;
            }
            int x = min_ex_;
            int64_t cover = 0;
            for (const auto& [ex, cell] : row_it->second) {
                if (cover != 0 && ex > x) {
                    const uint8_t b = ft_fill_rule(cover);
                    for (int xx = x; xx < ex; ++xx) {
                        put(xx, ey, b);
                    }
                }
                cover += cell.cover * (kFtOnePixel * 2);
                const int64_t area = cover - cell.area;
                if (area != 0 && ex >= min_ex_) {
                    put(ex, ey, ft_fill_rule(area));
                }
                x = ex + 1;
            }
            if (cover != 0) {
                const uint8_t b = ft_fill_rule(cover);
                for (int xx = x; xx < max_ex_; ++xx) {
                    put(xx, ey, b);
                }
            }
        }
    }

  private:
    static int trunc(int64_t v) { return static_cast<int>(v >> 8); }
    static int fract(int64_t v) { return static_cast<int>(v & (kFtOnePixel - 1)); }

    // FT_UDIV reciprocal multiply: ((uint64)a * (uint64)b_r) >> 32.
    static int64_t udiv(int64_t a, int64_t br) {
        return static_cast<int64_t>((static_cast<uint64_t>(a) * static_cast<uint64_t>(br)) >> 32);
    }

    void set_cell(int ex, int ey) {
        if (ey < min_ey_ || ey >= max_ey_ || ex >= max_ex_) {
            cell_ = nullptr;
            return;
        }
        if (ex < min_ex_ - 1) {
            ex = min_ex_ - 1;
        }
        cell_ = &rows_[ey][ex];
    }

    void integrate(int64_t a, int64_t b) {
        if (cell_ != nullptr) {
            cell_->cover += a;
            cell_->area += a * b;
        }
    }

    void line_to(int64_t to_x, int64_t to_y) {
        int ey1 = trunc(y_);
        const int ey2 = trunc(to_y);
        if ((ey1 >= max_ey_ && ey2 >= max_ey_) || (ey1 < min_ey_ && ey2 < min_ey_)) {
            x_ = to_x;
            y_ = to_y;
            return;
        }
        int ex1 = trunc(x_);
        const int ex2 = trunc(to_x);
        int fx1 = fract(x_);
        int fy1 = fract(y_);
        const int64_t dx = to_x - x_;
        const int64_t dy = to_y - y_;
        if (ex1 == ex2 && ey1 == ey2) {
            // inside one cell: fall through to the final integrate
        } else if (dy == 0) {
            set_cell(ex2, ey2);
            x_ = to_x;
            y_ = to_y;
            return;
        } else if (dx == 0) {
            const int two_fx = fx1 * 2;
            if (dy > 0) {
                for (;;) {
                    integrate(kFtOnePixel - fy1, two_fx);
                    fy1 = 0;
                    ++ey1;
                    set_cell(ex1, ey1);
                    if (ey1 == ey2) {
                        break;
                    }
                }
            } else {
                for (;;) {
                    integrate(0 - fy1, two_fx);
                    fy1 = static_cast<int>(kFtOnePixel);
                    --ey1;
                    set_cell(ex1, ey1);
                    if (ey1 == ey2) {
                        break;
                    }
                }
            }
        } else {
            int64_t prod = dx * fy1 - dy * fx1;
            const int64_t dx_r = (ex1 != ex2) ? static_cast<int64_t>(0xFFFFFFFFull) / dx : 0;
            const int64_t dy_r = (ey1 != ey2) ? static_cast<int64_t>(0xFFFFFFFFull) / dy : 0;
            for (;;) {
                if (prod - dx * kFtOnePixel > 0 && prod <= 0) {  // left
                    const int fx2 = 0;
                    const int fy2 = static_cast<int>(udiv(-prod, -dx_r));
                    prod -= dy * kFtOnePixel;
                    integrate(fy2 - fy1, fx1 + fx2);
                    fx1 = static_cast<int>(kFtOnePixel);
                    fy1 = fy2;
                    --ex1;
                } else if (prod - dx * kFtOnePixel + dy * kFtOnePixel > 0 &&
                           prod - dx * kFtOnePixel <= 0) {  // up
                    prod -= dx * kFtOnePixel;
                    const int fx2 = static_cast<int>(udiv(-prod, dy_r));
                    integrate(static_cast<int>(kFtOnePixel) - fy1, fx1 + fx2);
                    fx1 = fx2;
                    fy1 = 0;
                    ++ey1;
                } else if (prod + dy * kFtOnePixel >= 0 &&
                           prod - dx * kFtOnePixel + dy * kFtOnePixel <= 0) {  // right
                    prod += dy * kFtOnePixel;
                    const int fx2 = static_cast<int>(kFtOnePixel);
                    const int fy2 = static_cast<int>(udiv(prod, dx_r));
                    integrate(fy2 - fy1, fx1 + fx2);
                    fx1 = 0;
                    fy1 = fy2;
                    ++ex1;
                } else {  // down
                    const int fx2 = static_cast<int>(udiv(prod, -dy_r));
                    prod += dx * kFtOnePixel;
                    integrate(0 - fy1, fx1 + fx2);
                    fx1 = fx2;
                    fy1 = static_cast<int>(kFtOnePixel);
                    --ey1;
                }
                set_cell(ex1, ey1);
                if (ex1 == ex2 && ey1 == ey2) {
                    break;
                }
            }
        }
        const int fx2 = fract(to_x);
        const int fy2 = fract(to_y);
        integrate(fy2 - fy1, fx1 + fx2);
        x_ = to_x;
        y_ = to_y;
    }

    int min_ex_, min_ey_, max_ex_, max_ey_;
    std::map<int, std::map<int, FtCell>> rows_;
    FtCell* cell_{nullptr};
    int64_t x_{0};
    int64_t y_{0};
};

}  // namespace

// ---------------------------------------------------------------------------
// glyf loading into 26.6 device space for the rasterizer above (Phase 1773)
//
// Mirrors FreeType's loader arithmetic: points scaled by FT_MulFix with the
// DivFix size scale, component matrices applied with FT_Vector_Transform,
// component offsets scaled like TT_Process_Composite_Component (hypot only
// under SCALED_COMPONENT_OFFSET, otherwise the plain size scale), point
// matching against already-loaded points, and no phantom translation here
// (the caller applies it for a top-level simple glyph, as FT_Load_Glyph
// does). Implied on-curve midpoints are NOT inserted: FT_Outline_Decompose
// computes them while walking, which the rasterizer path below reproduces.

bool TrueTypeFont::append_glyph_contours26(
    uint16_t glyph_id,
    int64_t scale16,
    int depth,
    std::vector<GlyphContour26>& contours_out,
    std::vector<GlyphPt26>& flat_out
) const {
    if (depth > 8) {
        return false;
    }
    uint32_t g_start = 0, g_end = 0;
    if (!glyph_data_range(glyph_id, g_start, g_end) || g_start == g_end) {
        return true;  // empty glyph
    }
    if (g_start + 10 > g_end) {
        return false;
    }
    const int16_t num_contours = read_i16_be(m_data, g_start);
    if (num_contours == 0) {
        return true;
    }

    if (num_contours > 0) {
        const std::size_t contours_pos = g_start + 10u;
        const std::size_t ins_len_pos = contours_pos + static_cast<std::size_t>(num_contours) * 2u;
        if (ins_len_pos + 2 > g_end) {
            return false;
        }
        const uint16_t num_pts = static_cast<uint16_t>(read_u16_be(m_data, ins_len_pos - 2) + 1u);
        if (num_pts == 0 || num_pts > 4096) {
            return false;
        }
        const uint16_t ins_len = read_u16_be(m_data, ins_len_pos);
        std::size_t cur = ins_len_pos + 2u + ins_len;
        if (cur > g_end) {
            return false;
        }

        std::vector<uint8_t> flags(num_pts);
        for (uint16_t i = 0; i < num_pts;) {
            if (cur >= g_end) {
                return false;
            }
            const uint8_t f = m_data[cur++];
            flags[i++] = f;
            if (f & 0x08u) {
                if (cur >= g_end) {
                    return false;
                }
                uint8_t repeat = m_data[cur++];
                while (repeat-- > 0 && i < num_pts) {
                    flags[i++] = f;
                }
            }
        }

        std::vector<int32_t> xs(num_pts, 0);
        std::vector<int32_t> ys(num_pts, 0);
        int32_t acc_x = 0;
        for (uint16_t i = 0; i < num_pts; ++i) {
            const uint8_t f = flags[i];
            if (f & 0x02u) {
                if (cur >= g_end) {
                    return false;
                }
                const int32_t dx = m_data[cur++];
                acc_x += (f & 0x10u) ? dx : -dx;
            } else if (!(f & 0x10u)) {
                if (cur + 2 > g_end) {
                    return false;
                }
                acc_x += read_i16_be(m_data, cur);
                cur += 2;
            }
            xs[i] = acc_x;
        }
        int32_t acc_y = 0;
        for (uint16_t i = 0; i < num_pts; ++i) {
            const uint8_t f = flags[i];
            if (f & 0x04u) {
                if (cur >= g_end) {
                    return false;
                }
                const int32_t dy = m_data[cur++];
                acc_y += (f & 0x20u) ? dy : -dy;
            } else if (!(f & 0x20u)) {
                if (cur + 2 > g_end) {
                    return false;
                }
                acc_y += read_i16_be(m_data, cur);
                cur += 2;
            }
            ys[i] = acc_y;
        }

        uint16_t c_start = 0;
        for (int16_t ci = 0; ci < num_contours; ++ci) {
            const uint16_t c_end = read_u16_be(m_data, contours_pos + static_cast<std::size_t>(ci) * 2u);
            if (c_end >= num_pts || c_end < c_start) {
                return false;
            }
            GlyphContour26 contour;
            contour.reserve(static_cast<std::size_t>(c_end - c_start + 1u));
            for (uint16_t k = c_start; k <= c_end; ++k) {
                GlyphPt26 p;
                p.x = ft_mulfix(xs[k], scale16);
                p.y = ft_mulfix(ys[k], scale16);
                p.on_curve = (flags[k] & 0x01u) != 0;
                contour.push_back(p);
                flat_out.push_back(p);
            }
            contours_out.push_back(std::move(contour));
            c_start = static_cast<uint16_t>(c_end + 1u);
        }
        return true;
    }

    // Composite glyph: load each component, transform, then place it.
    const std::size_t start_point = flat_out.size();
    std::size_t cur = g_start + 10u;
    uint16_t comp_flags = 0x0020u;
    while ((comp_flags & 0x0020u) && cur + 4 <= g_end) {
        comp_flags = read_u16_be(m_data, cur);
        const uint16_t sub_gid = read_u16_be(m_data, cur + 2);
        cur += 4;

        const bool xy_values = (comp_flags & 0x0002u) != 0;
        const bool words = (comp_flags & 0x0001u) != 0;
        int64_t arg1 = 0, arg2 = 0;
        if (words) {
            if (cur + 4 > g_end) {
                return false;
            }
            if (xy_values) {
                arg1 = read_i16_be(m_data, cur);
                arg2 = read_i16_be(m_data, cur + 2);
            } else {
                arg1 = read_u16_be(m_data, cur);
                arg2 = read_u16_be(m_data, cur + 2);
            }
            cur += 4;
        } else {
            if (cur + 2 > g_end) {
                return false;
            }
            if (xy_values) {
                arg1 = static_cast<int8_t>(m_data[cur]);
                arg2 = static_cast<int8_t>(m_data[cur + 1]);
            } else {
                arg1 = m_data[cur];
                arg2 = m_data[cur + 1];
            }
            cur += 2;
        }

        int64_t xx = 65536, xy = 0, yx = 0, yy = 65536;
        const bool have_scale = (comp_flags & (0x0008u | 0x0040u | 0x0080u)) != 0;
        if (comp_flags & 0x0008u) {
            if (cur + 2 > g_end) {
                return false;
            }
            xx = yy = static_cast<int64_t>(read_i16_be(m_data, cur)) * 4;
            cur += 2;
        } else if (comp_flags & 0x0040u) {
            if (cur + 4 > g_end) {
                return false;
            }
            xx = static_cast<int64_t>(read_i16_be(m_data, cur)) * 4;
            yy = static_cast<int64_t>(read_i16_be(m_data, cur + 2)) * 4;
            cur += 4;
        } else if (comp_flags & 0x0080u) {
            if (cur + 8 > g_end) {
                return false;
            }
            xx = static_cast<int64_t>(read_i16_be(m_data, cur)) * 4;
            yx = static_cast<int64_t>(read_i16_be(m_data, cur + 2)) * 4;
            xy = static_cast<int64_t>(read_i16_be(m_data, cur + 4)) * 4;
            yy = static_cast<int64_t>(read_i16_be(m_data, cur + 6)) * 4;
            cur += 8;
        }

        std::vector<GlyphContour26> sub_contours;
        std::vector<GlyphPt26> sub_flat;
        if (!append_glyph_contours26(sub_gid, scale16, depth + 1, sub_contours, sub_flat)) {
            return false;
        }
        if (sub_flat.empty()) {
            continue;
        }

        auto transform_pt = [&](GlyphPt26& p) {
            const int64_t ox = p.x, oy = p.y;
            p.x = ft_mulfix(ox, xx) + ft_mulfix(oy, xy);
            p.y = ft_mulfix(ox, yx) + ft_mulfix(oy, yy);
        };
        if (have_scale) {
            for (auto& contour : sub_contours) {
                for (auto& p : contour) {
                    transform_pt(p);
                }
            }
            for (auto& p : sub_flat) {
                transform_pt(p);
            }
        }

        int64_t off_x = 0, off_y = 0;
        if (xy_values) {
            off_x = arg1;
            off_y = arg2;
            if (off_x != 0 || off_y != 0) {
                if (have_scale && (comp_flags & 0x0800u)) {
                    off_x = ft_mulfix(off_x, ft_hypot16(xx, xy));
                    off_y = ft_mulfix(off_y, ft_hypot16(yy, yx));
                }
                off_x = ft_mulfix(off_x, scale16);
                off_y = ft_mulfix(off_y, scale16);
            }
        } else {
            const std::size_t k = start_point + static_cast<std::size_t>(arg1);
            if (arg1 < 0 || arg2 < 0 || k >= flat_out.size() ||
                static_cast<std::size_t>(arg2) >= sub_flat.size()) {
                return false;
            }
            off_x = flat_out[k].x - sub_flat[static_cast<std::size_t>(arg2)].x;
            off_y = flat_out[k].y - sub_flat[static_cast<std::size_t>(arg2)].y;
        }
        if (off_x != 0 || off_y != 0) {
            for (auto& contour : sub_contours) {
                for (auto& p : contour) {
                    p.x += off_x;
                    p.y += off_y;
                }
            }
            for (auto& p : sub_flat) {
                p.x += off_x;
                p.y += off_y;
            }
        }

        for (auto& contour : sub_contours) {
            contours_out.push_back(std::move(contour));
        }
        for (auto& p : sub_flat) {
            flat_out.push_back(p);
        }
    }
    return true;
}

GlyphBitmap TrueTypeFont::rasterize_glyph(uint32_t codepoint, int pixel_size) const {
    const int px = std::clamp(pixel_size, 6, 160);
    if (!m_loaded) {
        return rasterize_fallback_8x8(codepoint, px, false);
    }
    return rasterize_glyph_index((codepoint < 128) ? m_ascii_glyphs[codepoint] : glyph_index(codepoint),
                                 px);
}

GlyphBitmap TrueTypeFont::rasterize_glyph26(uint32_t codepoint, int64_t pixel_size26, int phase_x26) const {
    const int px = std::clamp(static_cast<int>(std::lround(static_cast<double>(pixel_size26) / 64.0)), 6, 160);
    if (!m_loaded) {
        return rasterize_fallback_8x8(codepoint, px, false);
    }
    return rasterize_glyph_index26((codepoint < 128) ? m_ascii_glyphs[codepoint] : glyph_index(codepoint),
                                   pixel_size26, phase_x26);
}

GlyphBitmap TrueTypeFont::rasterize_glyph_index(uint16_t gid, int pixel_size) const {
    return rasterize_glyph_index26(gid, static_cast<int64_t>(std::clamp(pixel_size, 6, 160)) * 64, 0);
}

GlyphBitmap TrueTypeFont::rasterize_glyph_index26(uint16_t gid, int64_t pixel_size26, int phase_x26) const {
    const int64_t px26 = std::clamp<int64_t>(pixel_size26, 6 * 64, 160 * 64);
    const int px = static_cast<int>(std::lround(static_cast<double>(px26) / 64.0));
    if (!m_loaded) {
        return rasterize_fallback_8x8(gid, px, false);
    }

    GlyphBitmap bmp;
    const float scale = static_cast<float>(px26) / 64.0f / static_cast<float>(m_units_per_em);
    const uint16_t adv = (gid < m_advance_widths.size()) ? m_advance_widths[gid] : m_advance_widths[0];
    bmp.advance = static_cast<float>(adv) * scale;
    if (!m_cff_loaded) {
        // FreeType-exact glyf rasterization (Phase 1773): DivFix scaling,
        // MulFix component transforms, ftgrays scan conversion. The pen
        // phase (Phase 1774) is a translation of the scaled outline, as
        // FreeType's FT_Set_Transform applies it. CFF faces keep the edge
        // rasterizer below at the rounded size, phase ignored.
        const int64_t scale16 = ft_divfix(px26, m_units_per_em);
        std::vector<GlyphContour26> contours;
        std::vector<GlyphPt26> flat_points;
        if (append_glyph_contours26(gid, scale16, 0, contours, flat_points) && !flat_points.empty()) {
            // Phantom-point translation for a top-level simple glyph
            // (FT_Load_Glyph): shift x by -(xmin - lsb) scaled. The pen
            // phase (Phase 1774) joins it: both are plain translations of
            // the scaled outline.
            int64_t shift = phase_x26;
            uint32_t gs = 0, ge = 0;
            if (glyph_data_range(gid, gs, ge) && ge >= gs + 2 && read_i16_be(m_data, gs) >= 0) {
                const int64_t xmin = read_i16_be(m_data, gs + 2);
                const int64_t lsb = (gid < m_left_side_bearings.size()) ? m_left_side_bearings[gid] : 0;
                shift += -ft_mulfix(xmin - lsb, scale16);
            }
            if (shift != 0) {
                for (auto& contour : contours) {
                    for (auto& p : contour) {
                        p.x += shift;
                    }
                }
                for (auto& p : flat_points) {
                    p.x += shift;
                }
            }

            int64_t cbox_xmin = flat_points[0].x, cbox_xmax = flat_points[0].x;
            int64_t cbox_ymin = flat_points[0].y, cbox_ymax = flat_points[0].y;
            for (const auto& p : flat_points) {
                cbox_xmin = std::min(cbox_xmin, p.x);
                cbox_xmax = std::max(cbox_xmax, p.x);
                cbox_ymin = std::min(cbox_ymin, p.y);
                cbox_ymax = std::max(cbox_ymax, p.y);
            }
            const int bitmap_left = static_cast<int>(cbox_xmin >> 6);
            const int bitmap_top = static_cast<int>((cbox_ymax + 63) >> 6);
            const int width = std::clamp(static_cast<int>((cbox_xmax + 63) >> 6) - bitmap_left, 0, 256);
            const int rows = std::clamp(bitmap_top - static_cast<int>(cbox_ymin >> 6), 0, 256);
            if (width > 0 && rows > 0) {
                FtGrayRaster raster(bitmap_left, static_cast<int>(cbox_ymin >> 6),
                                    bitmap_left + width, bitmap_top);
                for (const auto& contour : contours) {
                    const auto& pts = contour;
                    const std::size_t n = pts.size();
                    if (n == 0) {
                        continue;
                    }
                    std::size_t start = n;
                    for (std::size_t ii = 0; ii < n; ++ii) {
                        if (pts[ii].on_curve) {
                            start = ii;
                            break;
                        }
                    }
                    std::vector<GlyphPt26> seq;
                    seq.reserve(n + 1);
                    int64_t cur_x = 0, cur_y = 0;
                    std::size_t i = 0;
                    if (start == n) {
                        cur_x = (pts.back().x + pts[0].x) >> 1;
                        cur_y = (pts.back().y + pts[0].y) >> 1;
                        seq = pts;
                        seq.push_back(GlyphPt26{cur_x, cur_y, true});
                    } else {
                        for (std::size_t k = start; k < n; ++k) {
                            seq.push_back(pts[k]);
                        }
                        for (std::size_t k = 0; k < start; ++k) {
                            seq.push_back(pts[k]);
                        }
                        cur_x = seq[0].x;
                        cur_y = seq[0].y;
                        seq.push_back(seq[0]);
                        i = 1;
                    }
                    raster.move_to(cur_x, cur_y);
                    while (i < seq.size()) {
                        const GlyphPt26& p = seq[i];
                        if (p.on_curve) {
                            raster.line_to26(p.x, p.y);
                            cur_x = p.x;
                            cur_y = p.y;
                            ++i;
                        } else {
                            const GlyphPt26& nx = seq[i + 1];
                            int64_t ex = 0, ey = 0;
                            if (nx.on_curve) {
                                ex = nx.x;
                                ey = nx.y;
                                i += 2;
                            } else {
                                ex = (p.x + nx.x) >> 1;
                                ey = (p.y + nx.y) >> 1;
                                i += 1;
                            }
                            raster.conic_to26(p.x, p.y, ex, ey);
                            cur_x = ex;
                            cur_y = ey;
                        }
                    }
                }
                bmp.width = width;
                bmp.height = rows;
                bmp.bearing_x = bitmap_left;
                bmp.bearing_y = bitmap_top;
                raster.sweep(bmp.coverage, width, rows);
            }
        }
        return bmp;
    }

    std::vector<Edge> edges;
    append_glyph_edges(gid, scale, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0, edges);
    if (edges.empty()) return bmp;

    float min_x = 1e9f, min_y = 1e9f, max_x = -1e9f, max_y = -1e9f;
    for (const auto& e : edges) {
        min_x = std::min({min_x, e.x0, e.x1});
        min_y = std::min({min_y, e.y0, e.y1});
        max_x = std::max({max_x, e.x0, e.x1});
        max_y = std::max({max_y, e.y0, e.y1});
    }

    const int ix0 = static_cast<int>(std::floor(min_x));
    const int iy0 = static_cast<int>(std::floor(min_y));
    const int ix1 = static_cast<int>(std::ceil(max_x));
    const int iy1 = static_cast<int>(std::ceil(max_y));
    const int w = std::clamp(ix1 - ix0, 0, 256);
    const int h = std::clamp(iy1 - iy0, 0, 256);
    if (w <= 0 || h <= 0) return bmp;

    bmp.width = w;
    bmp.height = h;
    bmp.bearing_x = ix0;
    bmp.bearing_y = -iy0;
    bmp.coverage.assign(static_cast<std::size_t>(w * h), 0);

    // 4-vertical-subscanline x exact analytic horizontal span anti-aliasing.
    std::vector<float> accum(static_cast<std::size_t>(w), 0.0f);
    std::vector<std::pair<float, int>> crossings;
    crossings.reserve(16);

    constexpr int kSubY = 4;
    for (int row = 0; row < h; ++row) {
        std::fill(accum.begin(), accum.end(), 0.0f);
        for (int sy = 0; sy < kSubY; ++sy) {
            const float sample_y = static_cast<float>(iy0 + row) + (static_cast<float>(sy) + 0.5f) / static_cast<float>(kSubY);
            crossings.clear();
            for (const auto& e : edges) {
                if ((e.y0 <= sample_y && e.y1 > sample_y) || (e.y1 <= sample_y && e.y0 > sample_y)) {
                    const float t = (sample_y - e.y0) / (e.y1 - e.y0);
                    const float x = e.x0 + t * (e.x1 - e.x0);
                    const int dir = (e.y1 > e.y0) ? 1 : -1;
                    crossings.emplace_back(x, dir);
                }
            }
            if (crossings.size() < 2) continue;
            std::sort(crossings.begin(), crossings.end(), [](const auto& a, const auto& b) {
                return a.first < b.first;
            });

            int winding = 0;
            float span_start = 0.0f;
            for (const auto& [cx, dir] : crossings) {
                const int prev = winding;
                winding += dir;
                if (prev == 0 && winding != 0) {
                    span_start = cx;
                } else if (prev != 0 && winding == 0) {
                    const float x_left = span_start - static_cast<float>(ix0);
                    const float x_right = cx - static_cast<float>(ix0);
                    const int c0 = std::max(0, static_cast<int>(std::floor(x_left)));
                    const int c1 = std::min(w, static_cast<int>(std::ceil(x_right)));
                    for (int col = c0; col < c1; ++col) {
                        const float seg_l = std::max(x_left, static_cast<float>(col));
                        const float seg_r = std::min(x_right, static_cast<float>(col + 1));
                        if (seg_r > seg_l) {
                            accum[static_cast<std::size_t>(col)] += (seg_r - seg_l);
                        }
                    }
                }
            }
        }
        for (int col = 0; col < w; ++col) {
            const float cov = std::clamp(accum[static_cast<std::size_t>(col)] / static_cast<float>(kSubY), 0.0f, 1.0f);
            bmp.coverage[static_cast<std::size_t>(row * w + col)] =
                static_cast<uint8_t>(std::lround(cov * 255.0f));
        }
    }

    return bmp;
}

FontRenderer& FontRenderer::instance() {
    static FontRenderer s_instance;
    return s_instance;
}

std::vector<std::string> ordered_face_paths(std::vector<std::string> paths, std::size_t limit) {
    std::sort(paths.begin(), paths.end());
    // The roots nest on purpose -- `/usr/share/fonts` is walked so that a host
    // keeping its faces directly there is found, and `/usr/share/fonts/truetype`
    // is walked so that one keeping them a directory deeper is -- so the same
    // file arrives twice, as the same string both times.
    paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
    if (paths.size() > limit) paths.resize(limit);
    return paths;
}

namespace {

// Where a host keeps TrueType faces. Walked once, at construction, and only
// for the *paths*: a face is parsed when a codepoint needs it, not before, so
// a host with hundreds of fonts costs a directory walk and nothing else.
const char* const kFontDirectories[] = {
    "/usr/share/fonts/truetype",
    "/usr/share/fonts/TTF",
    "/usr/share/fonts",
    "/System/Library/Fonts",
    "/Library/Fonts",
};

/// Every `.ttf` under the system font directories, in a stable order.
///
/// The host's `readdir` order is not a stable order, and it is not the same on
/// two machines holding the same fonts: it decides which faces a host with more
/// faces than `limit` keeps as well as the order they are tried in. So the walk
/// keeps everything it finds and `ordered_face_paths` sorts before it cuts —
/// `sans-serif` is the first family the registration meets whose name contains
/// `sans` (finding 1208), and on a host where that answer came from the walk
/// one runner laid a line out at 19px and the next at 20px.
///
/// Nothing here loads or parses anything — the names are read later, and only
/// for the files that are kept.
std::vector<std::string> discover_font_files(std::size_t limit) {
    std::vector<std::string> out;
    std::error_code ec;
    for (const char* dir : kFontDirectories) {
        if (!std::filesystem::is_directory(dir, ec)) continue;
        for (std::filesystem::recursive_directory_iterator it(dir, ec), end;
             !ec && it != end;
             it.increment(ec)) {
            if (ec) break;
            const std::string ext = it->path().extension().string();
            if (ext != ".ttf" && ext != ".TTF") continue;
            out.push_back(it->path().string());
        }
    }
    return ordered_face_paths(std::move(out), limit);
}

/// The discovered files minus the two the primary faces came from — a face is
/// no use as a fallback for itself.
std::vector<std::string> discover_system_fonts(const std::string& exclude_a,
                                               const std::string& exclude_b) {
    std::vector<std::string> out;
    for (std::string& path : discover_font_files(64)) {
        if (path == exclude_a || path == exclude_b) continue;
        out.push_back(std::move(path));
        if (out.size() >= FontRenderer::kMaxFallbackFaces) break;
    }
    return out;
}

/// "DejaVu Sans Mono" -> "dejavu sans mono". What CSS matching compares: the
/// spec says family names are matched case-insensitively, and a name written
/// with two spaces matches one written with one.
std::string family_key(std::string_view name) {
    std::string out;
    bool pending_space = false;
    for (const char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (std::isspace(u)) {
            pending_space = !out.empty();
            continue;
        }
        if (pending_space) {
            out.push_back(' ');
            pending_space = false;
        }
        out.push_back(static_cast<char>(std::tolower(u)));
    }
    return out;
}

/// What a font file's subfamily says about its weight and its slant.
///
/// This is the *fallback*. A font file answers the weight question properly in
/// `OS/2.usWeightClass`, which is read; a file with no `OS/2` table answers
/// with a word in its `name` table, and this reads the words CSS itself uses,
/// in the order CSS lists them. Anything else is 400 — a font whose subfamily
/// says nothing usable is a regular face, which is what it almost always is.
/// A foundry that writes "Halbfett" or "Gras" gets 400 from here and the
/// right answer from `OS/2`.
void weight_and_slant(const std::string& subfamily, int& weight_out, bool& italic_out) {
    std::string s;
    for (const char c : subfamily) s.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    italic_out = s.find("italic") != std::string::npos || s.find("oblique") != std::string::npos;
    if (s.find("black") != std::string::npos || s.find("heavy") != std::string::npos) weight_out = 900;
    else if (s.find("extrabold") != std::string::npos || s.find("ultrabold") != std::string::npos) weight_out = 800;
    else if (s.find("bold") != std::string::npos) weight_out = 700;
    else if (s.find("semibold") != std::string::npos || s.find("demibold") != std::string::npos) weight_out = 600;
    else if (s.find("medium") != std::string::npos) weight_out = 500;
    else if (s.find("extralight") != std::string::npos || s.find("ultralight") != std::string::npos) weight_out = 200;
    else if (s.find("light") != std::string::npos) weight_out = 300;
    else weight_out = 400;
}

}  // namespace

FontRenderer::FontRenderer() {
    static const char* kRegularPaths[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/Library/Fonts/Arial.ttf",
    };
    static const char* kBoldPaths[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
        "/Library/Fonts/Arial Bold.ttf",
    };

    for (const char* path : kRegularPaths) {
        if (m_regular.load_file(path)) {
            m_regular_path = path;
            break;
        }
    }
    for (const char* path : kBoldPaths) {
        if (m_bold.load_file(path)) {
            m_bold_path = path;
            break;
        }
    }

    m_fallback_paths = discover_system_fonts(m_regular_path, m_bold_path);

    // Every face on the host is in the registry, the primary ones included: a
    // page that asks for `font-family: DejaVu Sans` by name is entitled to the
    // same file the default gets, and one that asks for another family is not
    // served it by accident.
    for (const std::string& path : discover_font_files(64)) {
        register_font_file(path);
    }
    // The primary faces, whether or not discovery walked past them. A host can
    // keep its fonts where the search does not look -- the paths above are
    // guessed at precisely because there is no fontconfig to ask -- and a
    // primary that is not in the registry leaves `default_family_id()` with no
    // answer, which is the question "is the default monospace" needs asked.
    register_font_file(m_regular_path);
    register_font_file(m_bold_path);
}

// --- the family registry ---------------------------------------------------

FontRenderer::FaceEntry FontRenderer::describe(const std::string& path) {
    TrueTypeFont::Names names;
    if (!TrueTypeFont::read_names(path, names)) return {};
    if (names.family.empty()) return {};
    FaceEntry e;
    e.path = path;
    e.family = names.family;
    e.key = family_key(names.family);
    e.subfamily = names.subfamily;
    int named_weight = 400;
    bool named_slant = false;
    weight_and_slant(names.subfamily, named_weight, named_slant);
    // The font's own table wins where it has one. `usWeightClass` is the same
    // 1..1000 scale CSS asks in, and `usWidthClass` is the same 1..9 scale the
    // Canvas `fontStretch` keyword maps to. A subfamily name is a word and has
    // to be guessed at for weight; absent width metadata defaults to normal.
    const int weight = names.weight > 0 ? names.weight : named_weight;
    e.weight_min = weight;
    e.weight_max = weight;
    e.width_min_class = e.width_max_class = names.width_class > 0 ? names.width_class : 5;
    e.italic = names.italic || named_slant;
    return e;
}

int FontRenderer::generic_family_id(std::string_view generic) const {
    const std::string key = family_key(generic);
    if (key == "serif") return m_generic_serif;
    if (key == "sans-serif") return m_generic_sans;
    if (key == "monospace" || key == "ui-monospace") return m_generic_mono;
    if (key == "system-ui" || key == "-apple-system") return m_generic_sans;
    return kNoFamily;
}

int FontRenderer::register_font_file(const std::string& path) {
    if (path.empty()) return kNoFamily;
    for (const FaceEntry& have : m_face_entries) {
        if (have.path == path) {                // registered already, by discovery or by hand
            const auto it = m_family_by_key.find(have.key);
            return it == m_family_by_key.end() ? kNoFamily : it->second;
        }
    }
    FaceEntry entry = describe(path);
    if (entry.key.empty()) return kNoFamily;    // a font that cannot name itself cannot be asked for

    const std::size_t index = m_face_entries.size();
    m_face_entries.push_back(std::move(entry));

    auto known = m_family_by_key.find(m_face_entries[index].key);
    if (known == m_family_by_key.end()) {
        const int id = static_cast<int>(m_families.size());
        Family f;
        f.name = m_face_entries[index].family;
        f.key = m_face_entries[index].key;
        f.faces.push_back(index);
        m_families.push_back(std::move(f));
        m_family_names.push_back(m_families.back().name);
        m_family_by_key.emplace(m_families.back().key, id);
    } else {
        m_families[known->second].faces.push_back(index);
    }

    // Which family each generic name means is a judgement about this host, so
    // it is made once, here, from the names the host's fonts declare. It is
    // not fontconfig: there is no fontconfig, and no dependency is being
    // added to get one.
    // The three are mutually exclusive and mono is asked first: "DejaVu Sans
    // Mono" has "sans" in its name and is not a sans-serif face.
    const std::string& key = m_face_entries[index].key;
    const int id_of_key = [this, &key] {
        const auto it = m_family_by_key.find(key);
        return it == m_family_by_key.end() ? kNoFamily : it->second;
    }();
    if (id_of_key != kNoFamily) {
    if (key.find("mono") != std::string::npos) {
        if (m_generic_mono == kNoFamily) m_generic_mono = id_of_key;
    } else if (key.find("sans") != std::string::npos) {
        if (m_generic_sans == kNoFamily) m_generic_sans = id_of_key;
    } else if (key.find("serif") != std::string::npos) {
        if (m_generic_serif == kNoFamily) m_generic_serif = id_of_key;
    }
    }

    // A family that has appeared, or a generic that now maps somewhere else,
    // changes what a list resolves to.
    m_resolved.clear();
    m_measure_cache.clear();
    const auto it = m_family_by_key.find(m_face_entries[index].key);
    const int id = it == m_family_by_key.end() ? kNoFamily : it->second;
    // What `kDefaultFamily` names, for a caller that has to say it: "the
    // default" is whichever face this host had, and on a host whose only face
    // is monospace the default *is* monospace.
    if (path == m_regular_path) m_default_family = id;
    return id;
}

int FontRenderer::register_webfont(std::string family, std::vector<WebfontFetcher> sources,
                                   int weight_min, int weight_max, bool italic,
                                   std::vector<std::pair<uint32_t, uint32_t>> unicode_ranges,
                                   int width_min_class, int width_max_class) {
    const std::string key = family_key(family);
    if (key.empty() || sources.empty()) return kNoFamily;

    if (weight_min > weight_max) std::swap(weight_min, weight_max);
    width_min_class = std::clamp(width_min_class, 1, 9);
    width_max_class = std::clamp(width_max_class, 1, 9);
    if (width_min_class > width_max_class) std::swap(width_min_class, width_max_class);

    FaceEntry entry;
    // No path: the bytes are not on disk, they are wherever the URL points.
    // The family is the one the page declared, so the name inside the file is
    // never asked for -- a page may serve "Body Text" from a file that calls
    // itself something else entirely, and the page's name is the one CSS means.
    entry.family = std::move(family);
    entry.key = key;
    entry.weight_min = weight_min;
    entry.weight_max = weight_max;
    entry.width_min_class = width_min_class;
    entry.width_max_class = width_max_class;
    entry.italic = italic;
    entry.webfont = true;
    entry.sources = std::move(sources);
    entry.unicode_ranges = std::move(unicode_ranges);

    const std::size_t index = m_face_entries.size();
    m_face_entries.push_back(std::move(entry));

    auto known = m_family_by_key.find(key);
    if (known == m_family_by_key.end()) {
        const int id = static_cast<int>(m_families.size());
        Family f;
        f.name = m_face_entries[index].family;
        f.key = key;
        f.faces.push_back(index);
        m_family_names.push_back(f.name);   // read before `f` is moved from
        m_families.push_back(std::move(f));
        m_family_by_key.emplace(key, id);
    } else {
        // Put the webfont ahead of whatever this host already had under the
        // name: a `@font-face` family is the answer for that name, and a
        // system family of the same name is only what it falls back to.
        // `pick_face` would otherwise be free to choose either.
        m_families[known->second].faces.insert(m_families[known->second].faces.begin(), index);
    }

    // A new family, or a family that gained a face, changes what every list
    // mentioning it resolves to.
    m_resolved.clear();
    m_cache.clear();
    m_measure_cache.clear();
    return m_family_by_key[key];
}

std::vector<FontRenderer::FaceFacts> FontRenderer::family_face_facts(
    std::string_view css_family_list) const {
    std::vector<FaceFacts> facts;
    int id = family_id_for(css_family_list);
    if (const auto chain = m_family_chains.find(id); chain != m_family_chains.end()) id = chain->second.front();
    if (id < 0 || static_cast<std::size_t>(id) >= m_families.size()) return facts;
    for (const std::size_t index : m_families[static_cast<std::size_t>(id)].faces) {
        const FaceEntry& e = m_face_entries[index];
        facts.push_back(FaceFacts{e.weight_min, e.weight_max, e.italic, e.webfont,
                                  e.width_min_class, e.width_max_class});
    }
    return facts;
}

std::string FontRenderer::face_path(std::string_view css_family_list) const {
    int id = family_id_for(css_family_list);
    if (const auto chain = m_family_chains.find(id); chain != m_family_chains.end()) id = chain->second.front();
    if (id < 0 || static_cast<std::size_t>(id) >= m_families.size()) return {};
    const Family& family = m_families[static_cast<std::size_t>(id)];
    // Upright, regular: `local()` names a family, and the question `@font-face`
    // asks of it is "is this font on the host", not "is this the slant the
    // rule declared". A rule that declares italic and is answered from
    // `local()` gets the upright file, which is then sheared like any other
    // upright that has to stand in for an italic.
    const std::size_t index = pick_face(family, 400, false, /*italic=*/false, /*width_class=*/5);
    if (index == static_cast<std::size_t>(-1)) return {};
    // A webfont has no path: its bytes were never on this disk. `local()` is
    // asking for a font the host already has, so a webfont is the one thing it
    // cannot be answered with.
    const FaceEntry& e = m_face_entries[index];
    return e.webfont ? std::string() : e.path;
}

void FontRenderer::clear_webfonts() {
    // Whether there is anything to do, asked *before* anything is moved.
    // "Nothing to do" is the common case -- most documents declare no webfonts
    // -- and a check made after the moves below would be too late: the entries
    // are moved into `kept`, and a `kept` that is then discarded on an early
    // return leaves every face on the host with an empty path. The registry
    // still looked whole, and could no longer load a single system font.
    std::size_t survivors = 0;
    for (const FaceEntry& e : m_face_entries) {
        if (!e.webfont) ++survivors;
    }
    if (survivors == m_face_entries.size()) return;

    // Which face indices survive, and where they end up.
    std::vector<std::size_t> remap(m_face_entries.size(), static_cast<std::size_t>(-1));
    std::vector<FaceEntry> kept;
    kept.reserve(survivors);
    for (std::size_t i = 0; i < m_face_entries.size(); ++i) {
        if (m_face_entries[i].webfont) continue;
        remap[i] = kept.size();
        kept.push_back(std::move(m_face_entries[i]));
    }

    for (Family& f : m_families) {
        std::vector<std::size_t> faces;
        faces.reserve(f.faces.size());
        for (const std::size_t index : f.faces) {
            if (remap[index] != static_cast<std::size_t>(-1)) faces.push_back(remap[index]);
        }
        f.faces = std::move(faces);
    }

    // Faces already parsed are held by index into `m_family_faces`, and a
    // webfont's bytes live only in the face that parsed them -- so a loaded
    // webfont has to be dropped, and with it the index that finds it. The
    // glyph cache is deliberately left alone: a `GlyphBitmap` is a value, not
    // a view into the face that made it.
    m_family_faces.clear();
    m_family_face_index.clear();
    m_face_entries = std::move(kept);
    m_resolved.clear();
    m_measure_cache.clear();
}

std::size_t FontRenderer::pick_face(const Family& family, int weight, bool bold, bool italic,
                                    int width_class) const {
    if (family.faces.empty()) return static_cast<std::size_t>(-1);

    const int wanted_width = std::clamp(width_class, 1, 9);
    // CSS Fonts 4 searches width classes directionally, not by absolute
    // distance. At or below normal it tries narrower classes first; above
    // normal it tries wider classes first. Class 5 is normal on both sides.
    //
    // A face may answer a *range* of widths (`font-stretch: 50% 200%` in its
    // rule, or a variable font's own axis), so what is ranked is the interval
    // the face covers: a width inside it is the exact answer, and one outside
    // it is as far away as the nearer end.
    const auto width_rank = [wanted_width](int low, int high) {
        if (high < low) std::swap(low, high);
        if (wanted_width >= low && wanted_width <= high) return std::pair{0, 0};
        if (wanted_width <= 5) {
            if (high < wanted_width) return std::pair{0, wanted_width - high};
            return std::pair{1, low - wanted_width};
        }
        if (low > wanted_width) return std::pair{0, low - wanted_width};
        return std::pair{1, wanted_width - high};
    };
    const auto face_width_rank = [&width_rank](const FaceEntry& entry) {
        return width_rank(std::clamp(entry.width_min_class, 1, 9),
                          std::clamp(entry.width_max_class, 1, 9));
    };
    std::pair<int, int> best_width_rank{std::numeric_limits<int>::max(), std::numeric_limits<int>::max()};
    for (const std::size_t index : family.faces) {
        best_width_rank = std::min(best_width_rank, face_width_rank(m_face_entries[index]));
    }

    // Stretch is matched before style and weight. Within the preferred width
    // class, an upright face answers a normal request when available; a slanted
    // face answers an italic request, and an upright-only class can be
    // synthetically slanted by the caller.
    bool class_has_slant = false;
    for (const std::size_t index : family.faces) {
        const FaceEntry& entry = m_face_entries[index];
        if (face_width_rank(entry) == best_width_rank && entry.italic) {
            class_has_slant = true;
            break;
        }
    }
    bool class_has_upright = false;
    for (const std::size_t index : family.faces) {
        const FaceEntry& entry = m_face_entries[index];
        if (face_width_rank(entry) == best_width_rank && !entry.italic) {
            class_has_upright = true;
            break;
        }
    }

    const int wanted = bold ? std::max(weight, 600) : weight;
    // CSS Fonts 4 §5.2.1 does not ask for the *nearest* weight, it asks for a
    // search in a declared order, and the difference is not academic: asking a
    // family of 500 and 900 for 600 is a tie by distance and an exact answer by
    // the spec, which looks at 600 and above first. Getting this wrong is a
    // page whose semibold headings come out medium.
    const auto rank_in_search_order = [wanted](int candidate) {
        if (wanted >= 400 && wanted <= 500) {
            if (candidate >= wanted && candidate <= 500) return std::pair{0, candidate - wanted};
            if (candidate < wanted) return std::pair{1, wanted - candidate};
            return std::pair{2, candidate - 500};
        }
        if (wanted < 400) {
            if (candidate <= wanted) return std::pair{0, wanted - candidate};
            return std::pair{1, candidate - wanted};
        }
        if (candidate >= wanted) return std::pair{0, candidate - wanted};
        return std::pair{1, wanted - candidate};
    };

    std::size_t best = static_cast<std::size_t>(-1);
    std::pair<int, int> best_rank{std::numeric_limits<int>::max(), std::numeric_limits<int>::max()};
    bool best_is_webfont = false;
    for (const std::size_t index : family.faces) {
        const FaceEntry& e = m_face_entries[index];
        if (face_width_rank(e) != best_width_rank) continue;
        // Keep the existing style fallback, but only among faces at the
        // preferred stretch: don't trade the requested width for another slant.
        if (!italic && e.italic && class_has_upright) continue;
        if (italic && !e.italic && class_has_slant) continue;
        // A face that declares a range containing the weight asked for is an
        // exact answer. Otherwise the nearest end of its range stands for it.
        const int candidate = wanted < e.weight_min   ? e.weight_min
                              : wanted > e.weight_max ? e.weight_max
                                                      : wanted;
        const std::pair<int, int> rank = rank_in_search_order(candidate);
        // A webfont outranks a host face in the same selected width/weight.
        const bool better = rank < best_rank || (rank == best_rank && e.webfont && !best_is_webfont);
        if (better) {
            best_rank = rank;
            best = index;
            best_is_webfont = e.webfont;
        }
    }
    // Nothing answered the slant (a family with only italic faces requested
    // upright). Stay in the preferred width class rather than dropping to a
    // different typeface or width.
    if (best == static_cast<std::size_t>(-1)) {
        for (const std::size_t index : family.faces) {
            if (face_width_rank(m_face_entries[index]) == best_width_rank) {
                best = index;
                break;
            }
        }
    }
    return best;
}

const TrueTypeFont* FontRenderer::family_face(int family_id, int weight, bool bold, bool italic,
                                              int width_class, bool* synthetic_oblique,
                                              uint32_t codepoint, bool require_glyph,
                                              uint32_t variation_selector,
                                              std::span<const uint32_t> combining_marks, uint32_t canonical_composite,
                                              bool* canonical_match) const {
    if (canonical_match) *canonical_match = false;
    if (synthetic_oblique) *synthetic_oblique = false;
    if (const auto chain = m_family_chains.find(family_id); chain != m_family_chains.end()) {
        for (int id : chain->second) {
            if (const auto* face = family_face(id, weight, bold, italic, width_class, synthetic_oblique,
                                               codepoint, require_glyph, variation_selector,
                                               combining_marks, canonical_composite, canonical_match)) return face;
        }
        return nullptr;
    }
    if (family_id < 0 || static_cast<std::size_t>(family_id) >= m_families.size()) return nullptr;
    const Family& family = m_families[static_cast<std::size_t>(family_id)];
    const std::size_t chosen = pick_face(family, weight, bold, italic, width_class);
    if (chosen == static_cast<std::size_t>(-1)) return nullptr;
    const FaceEntry& style = m_face_entries[chosen];
    // Match style/weight BEFORE coverage. Only the matching composite face's
    // members may fill holes; a different weight must not win for its cmap.
    for (const auto index : family.faces) {
        const FaceEntry& entry = m_face_entries[index];
        if (entry.webfont != style.webfont || entry.italic != style.italic ||
            entry.weight_min != style.weight_min || entry.weight_max != style.weight_max ||
            entry.width_min_class != style.width_min_class ||
            entry.width_max_class != style.width_max_class) continue;
        const auto covers = [&entry](uint32_t cp) {
            return std::any_of(entry.unicode_ranges.begin(), entry.unicode_ranges.end(),
                               [cp](const auto& r) { return cp >= r.first && cp <= r.second; });
        };
        const bool literal_cluster = !combining_marks.empty() && covers(codepoint) &&
            std::all_of(combining_marks.begin(), combining_marks.end(), covers);
        const bool composed_cluster = !combining_marks.empty() && canonical_composite && covers(canonical_composite);
        // Range eligibility is known before fetching. Canonical equivalence
        // can make a composite-only subset eligible even without the base.
        if (!combining_marks.empty() ? (!literal_cluster && !composed_cluster) : !covers(codepoint)) continue;
        const auto* face = load_family_entry(family_id, index);
        if (!face) continue;
        if (!combining_marks.empty()) {
            const bool literal = literal_cluster && face->has_glyph(codepoint) &&
                std::all_of(combining_marks.begin(), combining_marks.end(),
                            [face](uint32_t cp) { return face->has_glyph(cp); });
            const bool composed = composed_cluster && face->has_glyph(canonical_composite);
            if (!literal && !composed) continue;
            if (canonical_match) *canonical_match = !literal;
        } else {
            // A non-default UVS can supply a base absent from the ordinary cmap.
            // Default UVS lookup already checks that its nominal glyph exists.
            if (variation_selector ? !face->variation_glyph_index(codepoint, variation_selector)
                                   : (require_glyph && !face->has_glyph(codepoint))) continue;
        }
        if (synthetic_oblique) *synthetic_oblique = italic && !entry.italic;
        return face;
    }
    return nullptr;
}

const TrueTypeFont* FontRenderer::load_family_entry(int family_id, std::size_t index) const {
    const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(family_id)) << 32) |
                         static_cast<uint64_t>(static_cast<uint32_t>(index));
    const auto seen = m_family_face_index.find(key);
    if (seen != m_family_face_index.end()) {
        return m_family_faces[seen->second].get();
    }
    const FaceEntry& chosen = m_face_entries[index];
    if (chosen.load_failed) return nullptr;
    TrueTypeFont face;
    if (chosen.webfont) {
        // Try the rule's sources in order and keep the first that parses. A
        // source that returns nothing, or bytes that are not a font this can
        // read, is not the end -- it is what moves on to the next one, which
        // is the entire point of `src: url(a.woff), url(a.ttf)`.
        bool loaded = false;
        for (const WebfontFetcher& fetch : chosen.sources) {
            if (!fetch) continue;
            std::vector<std::uint8_t> bytes = fetch();
            if (bytes.empty()) continue;
            if (face.load_memory(std::move(bytes))) {
                loaded = true;
                break;
            }
        }
        if (!loaded) {
            // Failure belongs to this registration, not to one codepoint or
            // to the bounded positive cache. A fresh rule can load anew, but
            // later metrics/paint lookups must not repeat a failed download.
            chosen.load_failed = true;
            return nullptr;
        }
    } else if (!face.load_file(chosen.path)) {
        return nullptr;
    }
    if (m_family_faces.size() >= kMaxLoadedFamilyFaces) {
        // Drop the lot only when a successful new face needs a slot. Failed
        // loads must not evict usable faces. Emitted shaped glyphs keep their
        // shared owners; cached bitmaps are values, not views into the font.
        m_family_faces.clear();
        m_family_face_index.clear();
    }
    m_cache.clear();
    m_family_faces.push_back(std::make_shared<TrueTypeFont>(std::move(face)));
    const std::size_t slot = m_family_faces.size() - 1;
    m_family_face_index.emplace(key, slot);
    return m_family_faces[slot].get();
}

int FontRenderer::family_id_for(std::string_view css_family_list) const {
    const int id = text_family_id_for(css_family_list);
    const auto chain = m_family_chains.find(id);
    return chain == m_family_chains.end() ? id : chain->second.front();
}

int FontRenderer::text_family_id_for(std::string_view css_family_list) const {
    if (css_family_list.empty()) return kDefaultFamily;

    const auto cached = m_resolved.find(std::string(css_family_list));
    if (cached != m_resolved.end()) return cached->second;

    // A list is split on commas that are not inside quotes, so that
    // `font-family: "Font, Inc", sans-serif` is two entries and not three.
    std::string entry;
    bool quoted = false;
    int result = kDefaultFamily;
    // Whether an entry has been matched, which is not the same as whether
    // `result` has moved off `kDefaultFamily`: the family a generic names can
    // perfectly well *be* the default one, and a list must stop there rather
    // than go on to the next entry and take something else.
    bool matched = false;
    std::vector<int> families;

    const auto consider = [&](std::string candidate) {
        const std::string key = family_key(candidate);
        if (key.empty()) return;

        int found = kNoFamily;
        if (key == "serif") {
            found = m_generic_serif;
        } else if (key == "sans-serif") {
            found = m_generic_sans;
        } else if (key == "monospace" || key == "ui-monospace") {
            found = m_generic_mono;
        } else if (key == "system-ui" || key == "-apple-system") {
            found = m_generic_sans;
        } else {
            const auto it = m_family_by_key.find(key);
            if (it != m_family_by_key.end()) found = it->second;
        }
        // A family that has no face behind it is not a family a page can have,
        // however well its name matched. `clear_webfonts` leaves such an entry
        // behind -- it drops the faces and keeps the name, because renumbering
        // families would invalidate every id already handed out -- so the
        // question is asked here, where the answer is cheap.
        if (found != kNoFamily && static_cast<std::size_t>(found) < m_families.size() &&
            m_families[static_cast<std::size_t>(found)].faces.empty()) {
            found = kNoFamily;
        }
        // `cursive` and `fantasy` fall through to here: this host has nothing
        // by those names, and the default is a better answer than a guess,
        // because a page is better served by a real face than by one picked
        // for the sound of its name.
        if (found == kNoFamily) return;
        if (!matched) result = found;
        matched = true;
        if (std::find(families.begin(), families.end(), found) == families.end()) families.push_back(found);
    };

    for (const char c : css_family_list) {
        if (c == '"' || c == '\'') { quoted = !quoted; continue; }
        if (c == ',' && !quoted) {
            consider(entry);
            entry.clear();
            continue;
        }
        entry.push_back(c);
    }
    consider(entry);

    if (families.size() > 1) {
        result = -3 - static_cast<int>(m_family_chains.size());
        m_family_chains.emplace(result, std::move(families));
    }
    m_resolved.emplace(std::string(css_family_list), result);
    return result;
}

bool FontRenderer::font_family_resolves(std::string_view css_family_list) const {
    if (css_family_list.empty()) return false;
    // The same walk `text_family_id_for` makes, asking only its `matched`
    // question: does any entry name a family this host has a face for? The
    // split on unquoted commas and the keying are copied so the two answers
    // cannot drift apart on what a list contains.
    std::string entry;
    bool quoted = false;
    auto consider = [&](const std::string& candidate) -> bool {
        const std::string key = family_key(candidate);
        if (key.empty()) return false;
        int found = kNoFamily;
        if (key == "serif") {
            found = m_generic_serif;
        } else if (key == "sans-serif") {
            found = m_generic_sans;
        } else if (key == "monospace" || key == "ui-monospace") {
            found = m_generic_mono;
        } else if (key == "system-ui" || key == "-apple-system") {
            found = m_generic_sans;
        } else if (key == "cursive" || key == "fantasy" || key == "ui-serif" ||
                   key == "ui-sans-serif" || key == "ui-rounded" || key == "math" ||
                   key == "emoji" || key == "fangsong") {
            // Generics this host maps to no face of their own: a browser
            // still resolves them (to a fallback face measured from the
            // default), so they count as resolved here even though
            // `text_family_id_for` leaves them unmatched.
            return true;
        } else {
            const auto it = m_family_by_key.find(key);
            if (it != m_family_by_key.end()) found = it->second;
        }
        if (found == kNoFamily) return false;
        if (static_cast<std::size_t>(found) < m_families.size() &&
            m_families[static_cast<std::size_t>(found)].faces.empty())
            return false;
        return true;
    };
    for (const char c : css_family_list) {
        if (c == '"' || c == '\'') { quoted = !quoted; continue; }
        if (c == ',' && !quoted) {
            if (consider(entry)) return true;
            entry.clear();
            continue;
        }
        entry.push_back(c);
    }
    return consider(entry);
}

void FontRenderer::set_fallbacks(std::vector<std::string> paths) {
    m_fallback_paths = std::move(paths);
    m_fallbacks.clear();
    m_next_fallback = 0;
    // Cached glyphs and advances may have come from a face no longer in the set.
    m_cache.clear();
    m_measure_cache.clear();
}

const TrueTypeFont* FontRenderer::face_for(uint32_t codepoint, int font_weight, int family_id,
                                           bool italic, bool* synthetic_oblique,
                                           int width_class) const {
    if (synthetic_oblique) *synthetic_oblique = false;
    const int weight = std::clamp(font_weight, 1, 1000);
    const bool bold = weight >= 600;

    // The element named a family, and the family has the glyph. This is the
    // whole of `font-family`: before it, the primary answered for every element
    // on the page and a `<pre>` was drawn in the same face as a heading.
    bool named_upright = false;
    if (const TrueTypeFont* named = family_face(family_id, weight, bold, italic, width_class,
                                                 &named_upright, codepoint, true)) {
        if (named->has_glyph(codepoint)) {
            if (synthetic_oblique) *synthetic_oblique = named_upright;
            return named;
        }
    }

    // Installed fallbacks have no named slant selection; synthesize it as
    // before. One-codepoint callers retain nominal coverage and .notdef.
    if (synthetic_oblique) *synthetic_oblique = italic;
    return installed_face(codepoint, bold);
}

const TrueTypeFont* FontRenderer::installed_face(uint32_t codepoint, bool bold,
                                                 uint32_t variation_selector,
                                                 std::span<const uint32_t> combining_marks,
                                                 uint32_t canonical_composite,
                                                 bool* canonical_match) const {
    if (canonical_match) *canonical_match = false;
    const TrueTypeFont* primary = (bold && m_bold.is_loaded())
                                      ? &m_bold
                                      : (m_regular.is_loaded() ? &m_regular : nullptr);
    const auto supports = [codepoint, variation_selector, combining_marks,
                           canonical_composite, canonical_match](const TrueTypeFont& face) {
        if (!combining_marks.empty()) {
            const bool literal = face.has_glyph(codepoint) &&
                std::all_of(combining_marks.begin(), combining_marks.end(),
                            [&face](uint32_t cp) { return face.has_glyph(cp); });
            const bool composed = canonical_composite && face.has_glyph(canonical_composite);
            if ((literal || composed) && canonical_match) *canonical_match = !literal;
            return literal || composed;
        }
        return variation_selector ? face.variation_glyph_index(codepoint, variation_selector) != 0
                                  : face.has_glyph(codepoint);
    };
    if (primary && supports(*primary)) return primary;
    for (const auto& face : m_fallbacks) {
        if (supports(*face)) return face.get();
    }

    // Discovery order and the valid-face cap are shared with nominal fallback.
    // Stop on full sequence coverage, not merely a cmap entry for its base.
    std::error_code ec;
    while (m_next_fallback < m_fallback_paths.size() &&
           m_fallbacks.size() < kMaxFallbackFaces) {
        const std::string& path = m_fallback_paths[m_next_fallback++];
        if (!std::filesystem::is_regular_file(path, ec)) continue;
        auto face = std::make_shared<TrueTypeFont>();
        if (!face->load_file(path)) continue;
        m_fallbacks.push_back(std::move(face));
        if (supports(*m_fallbacks.back())) return m_fallbacks.back().get();
    }
    // A failed pair search must proceed to ordinary named/base matching,
    // rather than prematurely drawing the primary's nominal glyph.
    return (variation_selector || !combining_marks.empty()) ? nullptr : primary;
}

std::pair<float, float> FontRenderer::em_ascent_descent(float font_size, int font_weight,
                                                        std::string_view css_family,
                                                        bool italic, int width_class) const {
    if (!(font_size > 0.0f)) return {0.0f, 0.0f};
    const TrueTypeFont* font = line_face(font_weight, css_family, italic, width_class);
    if (!font) return {font_size * 0.8f, font_size * 0.2f};
    const float scale = font_size / static_cast<float>(font->units_per_em());
    const float asc = static_cast<float>(font->ascent()) * scale;
    const float desc = -static_cast<float>(font->descent()) * scale;
    return {asc, desc};
}

const TrueTypeFont* FontRenderer::line_face(int font_weight, std::string_view css_family,
                                            bool italic, int width_class) const {
    const bool want_bold = font_weight >= 600;
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    const TrueTypeFont* font = family_face(family_id, font_weight, want_bold, italic, width_class);
    if (!font) {
        font = (want_bold && m_bold.is_loaded())
                   ? &m_bold
                   : (m_regular.is_loaded() ? &m_regular : nullptr);
    }
    return font;
}

float FontRenderer::normal_line_height(float font_size, int font_weight,
                                       std::string_view css_family, bool italic,
                                       int width_class) const {
    if (!(font_size > 0.0f)) return 0.0f;
    const TrueTypeFont* font = line_face(font_weight, css_family, italic, width_class);
    if (!font) return font_size * 1.25f;
    const float scale = font_size / static_cast<float>(font->units_per_em());
    // Each component is rounded to a whole pixel before the three are added,
    // as Chromium's SimpleFontData does with lroundf — so the sum is not the
    // rounding of the sum: 16px of DejaVu is 15 + 4 + 0 = 19 where the
    // rounding of 18.625 is also 19, but 100px is 93 + 24 = 117 where the
    // rounding of 116.4 would say 116 (Phase 1198).
    return static_cast<float>(std::lround(static_cast<float>(font->ascent()) * scale)) +
           static_cast<float>(std::lround(-static_cast<float>(font->descent()) * scale)) +
           static_cast<float>(std::lround(static_cast<float>(font->line_gap()) * scale));
}

float FontRenderer::css_baseline_offset(float font_size, int font_weight,
                                        std::string_view css_family, bool italic,
                                        int width_class, float line_height) const {
    const auto [raw_ascent, raw_descent] =
        em_ascent_descent(font_size, font_weight, css_family, italic, width_class);
    // CSS 2.1 section 10.8.1: the leading is the line box's height less the
    // content area's, half above and half below -- negative when the content
    // area is the taller, which is how a face with a high ascent still fits
    // the line-height its span asked for.
    //
    // Chromium rounds the face's ascent and descent to whole pixels before it
    // applies the leading (Phase 1422). Rounding their sum, or flooring the
    // unrounded baseline, puts a line one pixel off at sizes such as 20px.
    // Layout and the painter both read this, so they keep the same baseline.
    const float ascent = static_cast<float>(std::lround(raw_ascent));
    const float descent = static_cast<float>(std::lround(raw_descent));
    return std::floor(ascent + (line_height - (ascent + descent)) * 0.5f);
}

std::pair<float, float> FontRenderer::decoration_lines(float font_size, int font_weight,
                                                      std::string_view css_family, bool italic,
                                                      int width_class) {
    const auto [ascent, descent] =
        em_ascent_descent(font_size, font_weight, css_family, italic, width_class);
    // The bitmap the painter will use, so the ink measured here is the ink
    // drawn: `draw_text` rounds to the same pixel size.
    const int px_size = std::clamp(static_cast<int>(std::lround(font_size)), 6, 160);
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    const bool bold = font_weight >= 600;

    // Top of the glyph's ink, as a height above the baseline. `bearing_y` is
    // the offset from the baseline to the top of the bitmap and
    // `coverage` rows run down from there; the first row the shape touches
    // is where it starts. Any coverage counts: with the FreeType-exact
    // rasterizer (Phase 1773) that row is the ceiling of the outline's top,
    // which is the x-height Chromium answers; a coverage threshold tuned to
    // the old sampler's smear reads a pixel short where the top row's
    // coverage is faint (suite 1425 at 24px).
    auto ink_top = [&](uint32_t codepoint, float fallback) -> float {
        const GlyphBitmap& g = get_glyph(codepoint, px_size, font_weight, family_id, italic, width_class);
        if (g.width <= 0 || g.height <= 0) return fallback;
        for (int r = 0; r < g.height; ++r) {
            for (int c = 0; c < g.width; ++c) {
                if (g.coverage[static_cast<std::size_t>(r) * g.width + c] > 0) {
                    return static_cast<float>(g.bearing_y - r);
                }
            }
        }
        return fallback;
    };
    (void)bold;

    float x_height = ink_top('x', ascent * 0.5f);
    float cap_height = ink_top('H', ascent);
    // A face with no lowercase (or no capitals) gets the other's shape rather
    // than a line through the middle of the text.
    if (!(x_height > 0.0f)) x_height = cap_height * 0.7f;
    if (!(cap_height > 0.0f)) cap_height = ascent;
    return {x_height, cap_height};
}

float FontRenderer::glyph_advance_px(uint32_t codepoint, float font_size, int font_weight,
                                     std::string_view css_family, bool italic,
                                     int width_class) const {
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    return advance_in_family(codepoint, font_size, font_weight, family_id, italic, width_class);
}

float FontRenderer::glyph_ink_top_px(uint32_t codepoint, float font_size, int font_weight,
                                     std::string_view css_family, bool italic,
                                     int width_class) const {
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    // Slant and width reach `face_for` as they do in `advance_in_family`: an
    // oblique face has its own outline, and the synthetic slant shears x
    // only, which cannot move the top. Synthetic oblique changes ink, not
    // pen movement — and not its height either.
    const TrueTypeFont* font = face_for(codepoint, font_weight, family_id, italic,
                                        nullptr, width_class);
    if (font) {
        const float top = font->glyph_ink_top(codepoint, font_size);
        if (top > 0.0f) return top;
    }
    // No face, or a glyph with no outline: the hardcoded fallback a browser
    // answers for a font it cannot measure is half an em.
    return font_size * 0.5f;
}

float FontRenderer::kerning_px(uint32_t left, uint32_t right, float font_size, int font_weight,
                               std::string_view css_family, bool italic, int width_class) const {
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    return kerning_in_family(left, right, font_size, font_weight, family_id, italic, width_class);
}

float FontRenderer::kerning_in_family(uint32_t left, uint32_t right, float font_size, int font_weight,
                                      int family_id, bool italic, int width_class) const {
    if (!(font_size > 0.0f)) return 0.0f;
    // Both glyphs have to come from the same face: a pair split across a
    // family and a fallback was never a pair the font had an opinion about.
    const TrueTypeFont* left_face = face_for(left, font_weight, family_id, italic, nullptr, width_class);
    if (!left_face || !left_face->has_kerning()) return 0.0f;
    std::shared_ptr<const TrueTypeFont> owner;
    for (const auto& loaded : m_family_faces) {
        if (loaded.get() == left_face) { owner = loaded; break; }
    }
    if (face_for(right, font_weight, family_id, italic, nullptr, width_class) != left_face) return 0.0f;
    const float units = static_cast<float>(left_face->kerning_units(left, right));
    if (units == 0.0f) return 0.0f;
    return units * font_size / static_cast<float>(left_face->units_per_em());
}

bool FontRenderer::font_kerning(std::string_view css_family, int font_weight, bool italic,
                                int width_class) const {
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    // `'M'` stands for "some codepoint this face covers": the question is
    // whether the face has a table, not what it says about one pair.
    const TrueTypeFont* face = face_for('M', font_weight, family_id, italic, nullptr, width_class);
    return face && face->has_kerning();
}

uint32_t FontRenderer::classify_codepoint_script(uint32_t codepoint) {
    return litebird::classify_codepoint_script(codepoint);
}

std::pair<uint32_t, uint32_t> FontRenderer::strong_script_endpoints(std::string_view utf8_text) {
    uint32_t first = 0u;
    uint32_t last = 0u;
    std::size_t pos = 0u;
    while (pos < utf8_text.size()) {
        const uint32_t cp = next_utf8_codepoint(utf8_text, pos);
        const uint32_t sc = litebird::classify_codepoint_script(cp);
        if (sc != kTagCommon && sc != kTagInherited && sc != kTagZzzz) {
            if (first == 0u) first = sc;
            last = sc;
        }
    }
    return {first, last};
}

std::vector<FontRenderer::ShapedGlyph> FontRenderer::shape_text(std::string_view utf8_text,
                                                                float font_size, int font_weight,
                                                                int family_id, bool italic,
                                                                bool kerning, bool visual_rtl,
                                                                bool pre_reversed, int width_class,
                                                                uint8_t ligature_flags,
                                                                uint32_t script_context,
                                                                uint32_t script_context_danda,
                                                                float oblique_skew,
                                                                uint8_t caps_flags,
                                                                std::string_view language) const {
    std::vector<ShapedGlyph> out;
    if (utf8_text.empty()) return out;
    // Phase 1350: the run's language, as OpenType language-system candidates,
    // once per text: `sr` gives `SRB `, and a language the table does not
    // know gives the empty list — the script's `defaultLangSys` answers then.
    const std::vector<uint32_t> lang_tags = ot_language_tags(language);

    std::vector<uint32_t> cps;
    std::vector<uint32_t> cp_byte_offsets;
    cps.reserve(utf8_text.size());
    cp_byte_offsets.reserve(utf8_text.size());
    std::size_t pos = 0;
    while (pos < utf8_text.size()) {
        cp_byte_offsets.push_back(static_cast<uint32_t>(pos));
        cps.push_back(next_utf8_codepoint(utf8_text, pos));
    }
    if (pre_reversed && cps.size() > 1u) {
        // Bidi L2 wrote this odd-level run in visual order; restore logical
        // codepoint order before script itemization, Arabic joining, and GSUB/GPOS.
        std::reverse(cps.begin(), cps.end());
        std::reverse(cp_byte_offsets.begin(), cp_byte_offsets.end());
    }
    const std::vector<uint32_t> scripts = itemize_codepoint_scripts(cps, script_context, script_context_danda);

    struct FaceRun {
        const TrueTypeFont* face{nullptr};
        std::shared_ptr<const TrueTypeFont> owner;
        bool shear{false};
        bool is_rtl{false};
        bool has_devanagari{false};
        std::vector<uint32_t> cps;
        std::vector<uint32_t> scripts;
        std::vector<uint32_t> byte_offsets;
        std::vector<ShapedGlyph> glyphs;
    };

    std::vector<FaceRun> runs;
    const TrueTypeFont* cur_face = nullptr;
    bool cur_shear = false;
    bool cur_rtl = false;
    uint32_t prev_script = 0;
    // Explicit lists must honor their order even within an RTL run. A
    // single unrestricted family still preserves the legacy installed-font
    // fallback run across common spaces (the Arabic joining regression).
    bool has_subsets = m_family_chains.contains(family_id);
    if (!has_subsets && family_id >= 0 && static_cast<std::size_t>(family_id) < m_families.size()) {
        for (auto index : m_families[static_cast<std::size_t>(family_id)].faces) {
            const auto& ranges = m_face_entries[index].unicode_ranges;
            if (ranges.size() != 1 || ranges[0] != std::pair<uint32_t, uint32_t>{0, 0x10ffff}) { has_subsets = true; break; }
        }
    }

    const auto ccc = [](uint32_t cp) -> uint8_t {
        if (cp < 0x0300u) return 0;
        using namespace unicode::tables;
        const auto* r = std::lower_bound(kCccRanges, kCccRanges + kCccRangesCount,
            cp, [](const CccRange& range, uint32_t c) { return range.hi < c; });
        return r != kCccRanges + kCccRangesCount && r->lo <= cp ? r->ccc : 0;
    };
    // The shared continuation table is Mn/Mc/Me plus the listed non-mark
    // grapheme components. CCC is an ordering property, not a mark test:
    // ordinary spacing/enclosing marks often have CCC zero. Keep selectors,
    // joiners, default ignorables and emoji/modifier components out of this
    // bounded matching slice; the boundary check still rejects their prefix.
    const auto matching_mark = [](uint32_t cp) {
        return is_grapheme_continuation(cp) && !is_default_ignorable(cp) &&
               !is_variation_selector(cp) && !is_join_control(cp) &&
               !(cp >= 0xFF9Eu && cp <= 0xFF9Fu) &&
               !(cp >= 0x1F3FBu && cp <= 0x1F3FFu);
    };
    const auto canonical_cluster = [&ccc](std::span<const uint32_t> cluster) -> uint32_t {
        using namespace unicode::tables;
        const auto compose = [](uint32_t a, uint32_t b) -> uint32_t {
            const uint64_t key = (uint64_t(a) << 21) | b;
            const auto* p = std::lower_bound(kComposePairs, kComposePairs + kComposePairsCount,
                key, [](const ComposePair& pair, uint64_t k) { return pair.key < k; });
            return p != kComposePairs + kComposePairsCount && p->key == key ? p->composite : 0;
        };
        if (cluster.size() == 2u) {
            if (const uint32_t direct = compose(cluster[0], cluster[1])) return direct;
        }
        // CSS canonical equivalence is font-independent: aliases such as
        // U+0341 and U+212B, and reordered decompositions such as circumflex
        // + dot below, cannot be recognized by direct composition alone.
        // kCanonDecomp contains fully recursive canonical NFD (not NFKD).
        uint32_t nfd[32];
        std::size_t count = 0;
        for (uint32_t cp : cluster) {
            const auto* d = std::lower_bound(kCanonDecomp, kCanonDecomp + kCanonDecompCount,
                cp, [](const DecompEntry& entry, uint32_t c) { return entry.cp < c; });
            if (d == kCanonDecomp + kCanonDecompCount || d->cp != cp) {
                if (count == 32u) return 0;
                nfd[count++] = cp;
            } else {
                if (count + d->len > 32u) return 0;
                for (unsigned j = 0; j < d->len; ++j) nfd[count++] = kDecompPool[d->offset + j];
            }
        }
        if (count < 2u) return 0;
        // Stable canonical ordering, without crossing a CCC-zero starter.
        for (std::size_t i = 1; i < count; ++i) {
            const uint8_t cls = ccc(nfd[i]);
            if (!cls) continue;
            std::size_t j = i;
            while (j && ccc(nfd[j - 1]) > cls) {
                std::swap(nfd[j], nfd[j - 1]);
                --j;
            }
        }
        uint32_t result = nfd[0];
        for (std::size_t i = 1; i < count; ++i) {
            result = compose(result, nfd[i]);
            // We only need a SINGLE NFC scalar. Any uncomposed component
            // would remain in the output, so fail rather than returning a
            // composed prefix. Hangul + an ordinary combining mark cannot be single.
            if (!result) return 0;
        }
        return result;
    };
    std::size_t combining_cluster_end = 0;
    for (std::size_t k = 0; k < cps.size(); ++k) {
        const uint32_t cp = cps[k];
        const uint32_t sc = scripts[k];
        const bool rtl = is_rtl_script_tag(sc);

        const TrueTypeFont* face = nullptr;
        bool shear = false;
        uint32_t matched_composite = 0;
        if (k < combining_cluster_end) {
            face = cur_face;
            shear = cur_shear;
        } else if (k + 1 < cps.size() && matching_mark(cps[k + 1]) &&
                   cp >= 0x20u && !is_default_ignorable(cp) && !is_grapheme_continuation(cp) &&
                   ccc(cp) == 0 && (k == 0 || !is_join_control(cps[k - 1]))) {
            // This is not general UAX #29 segmentation: accept only a starter
            // followed by 1..31 ordinary marks of the same itemized script.
            // Look one past the bound so an overlong unit cannot match a prefix.
            constexpr std::size_t max_cluster_scalars = 32u;
            std::size_t end = k + 1u;
            bool same_script = true;
            while (end < cps.size() && end - k <= max_cluster_scalars && matching_mark(cps[end])) {
                same_script = same_script && scripts[end] == sc;
                ++end;
            }
            const bool isolated = end == cps.size() ||
                (!is_grapheme_continuation(cps[end]) && !is_join_control(cps[end]));
            if (end - k <= max_cluster_scalars && same_script && isolated) {
                const std::span<const uint32_t> cluster(cps.data() + k, end - k);
                const auto marks = cluster.subspan(1);
                const int weight = std::clamp(font_weight, 1, 1000);
                const uint32_t composite = canonical_cluster(cluster);
                bool canonical_match = false;
                face = family_face(family_id, weight, weight >= 600, italic, width_class,
                                   &shear, cp, true, 0, marks, composite, &canonical_match);
                if (!face) {
                    // Optional installed combining-cluster search, within the
                    // existing discovery order and valid active-face cap.
                    face = installed_face(cp, weight >= 600, 0, marks, composite, &canonical_match);
                    if (face) shear = italic;
                }
                if (face) {
                    combining_cluster_end = end;
                    if (canonical_match) matched_composite = composite;
                }
            }
        }
        // CSS Fonts cluster matching: try the whole base+selector in the
        // ordered named list before falling back to nominal base coverage.
        // Only FE0E/FE0F affect selection (font-variant-emoji); other selectors
        // still shape within the already selected face. Never rematch a
        // selector or join control as if it were an independent base.
        const uint32_t selector = k + 1 < cps.size() ? cps[k + 1] : 0;
        if (!face && !is_variation_selector(cp) && !is_join_control(cp) &&
            (selector == 0xfe0e || selector == 0xfe0f)) {
            const int weight = std::clamp(font_weight, 1, 1000);
            face = family_face(family_id, weight, weight >= 600, italic, width_class,
                               &shear, cp, true, selector);
            if (!face) {
                face = installed_face(cp, weight >= 600, selector);
                if (face) shear = italic;
            }
        }
        // A sequence-selected face overrides the legacy RTL run heuristic.
        // Default ignorables also remain on the selected face so unmapped
        // controls (or fallback-only fonts) do not break shaping runs into
        // separate `FaceRun`s and block ligatures or fallback hiding.
        if (!face && !runs.empty() && cur_face &&
            (is_join_control(cp) || is_variation_selector(cp) ||
             is_default_ignorable(cp) ||
             (!has_subsets && sc == prev_script && rtl && cur_face->glyph_index(cp) != 0))) {
            face = cur_face;
            shear = cur_shear;
        } else if (!face) {
            face = face_for(cp, font_weight, family_id, italic, &shear, width_class);
        }

        if (runs.empty() || face != cur_face || shear != cur_shear || rtl != cur_rtl) {
            FaceRun fr;
            fr.face = face;
            for (const auto& loaded : m_family_faces) {
                if (loaded.get() == face) { fr.owner = loaded; break; }
            }
            if (!fr.owner) {
                for (const auto& loaded : m_fallbacks) {
                    if (loaded.get() == face) { fr.owner = loaded; break; }
                }
            }
            fr.shear = shear;
            fr.is_rtl = rtl;
            runs.push_back(std::move(fr));
            cur_face = face;
            cur_shear = shear;
            cur_rtl = rtl;
        }
        if (sc == kTagDev2 && litebird::classify_codepoint_script(cp) == kTagDev2) runs.back().has_devanagari = true;
        runs.back().cps.push_back(matched_composite ? matched_composite : cp);
        runs.back().scripts.push_back(sc);
        runs.back().byte_offsets.push_back(cp_byte_offsets[k]);
        prev_script = sc;
        // Step 1.2 uses the supported canonical glyph, not unsupported
        // intermediate decomposition glyphs. Keep the original base byte
        // offset, consume all marks, and leave nominal / literal shaping alone.
        if (matched_composite) k = combining_cluster_end - 1u;
    }

    for (FaceRun& fr : runs) {
        if (pre_reversed && visual_rtl && !fr.is_rtl && fr.cps.size() > 1u) {
            // Reorder non-RTL directional override clusters visually BEFORE
            // GSUB/GPOS so directional reversal breaks logical ligatures (e.g.
            // `<bdo dir="rtl">AB</bdo>` -> `BA`, matching Chrome/HarfBuzz) while
            // keeping non-ignorable combining marks and variation selectors
            // attached to their base scalar (`467:226` `ab\u0301` -> `b\u0301a`).
            std::vector<std::pair<std::size_t, std::size_t>> clusters;
            std::size_t c = 0;
            while (c < fr.cps.size()) {
                std::size_t ce = c + 1u;
                while (ce < fr.cps.size() &&
                       !is_join_control(fr.cps[ce]) &&
                       ((!is_default_ignorable(fr.cps[ce]) && is_grapheme_continuation(fr.cps[ce])) ||
                        is_variation_selector(fr.cps[ce]))) {
                    ++ce;
                }
                clusters.emplace_back(c, ce);
                c = ce;
            }
            std::vector<uint32_t> rev_cps;
            std::vector<uint32_t> rev_scripts;
            std::vector<uint32_t> rev_offs;
            rev_cps.reserve(fr.cps.size());
            rev_scripts.reserve(fr.scripts.size());
            rev_offs.reserve(fr.byte_offsets.size());
            for (auto it = clusters.rbegin(); it != clusters.rend(); ++it) {
                rev_cps.insert(rev_cps.end(),
                               fr.cps.begin() + static_cast<std::ptrdiff_t>(it->first),
                               fr.cps.begin() + static_cast<std::ptrdiff_t>(it->second));
                rev_scripts.insert(rev_scripts.end(),
                                   fr.scripts.begin() + static_cast<std::ptrdiff_t>(it->first),
                                   fr.scripts.begin() + static_cast<std::ptrdiff_t>(it->second));
                rev_offs.insert(rev_offs.end(),
                                fr.byte_offsets.begin() + static_cast<std::ptrdiff_t>(it->first),
                                fr.byte_offsets.begin() + static_cast<std::ptrdiff_t>(it->second));
            }
            fr.cps = std::move(rev_cps);
            fr.scripts = std::move(rev_scripts);
            fr.byte_offsets = std::move(rev_offs);
        }
        const bool face_visual_rtl = visual_rtl && (!pre_reversed || fr.is_rtl);
        if (fr.face) {
            const float upem = static_cast<float>(fr.face->units_per_em());
            const float scale = (upem > 0.0f) ? (font_size / upem) : 0.0f;
            const std::vector<TrueTypeFont::PositionedGlyph> positioned =
                fr.face->shape_glyphs(fr.cps, kerning, face_visual_rtl, ligature_flags,
                                      fr.scripts, caps_flags, lang_tags);
            // CSS Fonts 4 §6.2 names the features and says nothing about the
            // face that has none of them, and a browser does not leave the page
            // unrendered: Chromium 158 uppercases the letters and draws them at
            // 7/10 of the size, scaling the rest of the run too under an
            // `all-` value, and `unicase` scales everything but the lowercase.
            // `tools/shaping/caps_synthesis.py` is the measurement; the plan is
            // what that table says, asked only where the face is missing the
            // feature the page named.
            const uint8_t caps_present = (caps_flags != TrueTypeFont::kCapsNone)
                                             ? fr.face->caps_feature_mask()
                                             : TrueTypeFont::kCapsNone;
            const CapsSynthesis caps_plan = caps_synthesis_plan(caps_flags, caps_present);
            const int caps_px = caps_plan.any() ? synthetic_caps_px(font_size) : 0;
            fr.glyphs.reserve(positioned.size());
            for (const TrueTypeFont::PositionedGlyph& pg : positioned) {
                ShapedGlyph shaped;
                shaped.glyph = pg.glyph;
                shaped.face = fr.face;
                shaped.face_owner = fr.owner;
                shaped.shear = fr.shear;
                shaped.is_mark = pg.is_mark;
                shaped.cluster = (pg.cluster < fr.byte_offsets.size())
                    ? fr.byte_offsets[pg.cluster]
                    : 0u;
                shaped.advance = static_cast<float>(pg.x_advance) * scale;
                shaped.x_offset = static_cast<float>(pg.x_offset) * scale;
                shaped.y_offset = static_cast<float>(pg.y_offset) * scale;
                if (caps_px > 0 && !pg.is_mark && pg.cluster < fr.cps.size()) {
                    const uint32_t codepoint = fr.cps[pg.cluster];
                    const uint32_t upper = simple_upper_codepoint(codepoint);
                    const bool is_lower = (upper != 0u && upper != codepoint);
                    uint16_t glyph = shaped.glyph;
                    bool synthesise = false;
                    if (is_lower && caps_plan.lower) {
                        // The substitution is the point: a face whose `a` is
                        // narrower than its `A` gets the wider glyph, at the
                        // smaller size, which is what a reader sees.
                        const uint16_t upper_glyph = fr.face->glyph_index(upper);
                        if (upper_glyph != 0u) {
                            glyph = upper_glyph;
                            synthesise = true;
                        }
                    } else if (!is_lower && caps_plan.other) {
                        synthesise = true;
                    }
                    if (synthesise) {
                        shaped.glyph = glyph;
                        shaped.synth_px = static_cast<int16_t>(caps_px);
                        shaped.advance = fr.face->glyph_advance_by_index(
                            glyph, static_cast<float>(caps_px));
                        shaped.x_offset = 0.0f;
                        shaped.y_offset = 0.0f;
                    }
                }
                if (fr.shear && shaped.y_offset != 0.0f) {
                    shaped.x_offset += oblique_skew * shaped.y_offset;
                }
                fr.glyphs.push_back(shaped);
            }
        } else {
            std::vector<std::pair<uint32_t, uint32_t>> vis;
            vis.reserve(fr.cps.size());
            for (std::size_t idx = 0; idx < fr.cps.size(); ++idx) {
                if (!is_join_control(fr.cps[idx]) && !is_variation_selector(fr.cps[idx]) &&
                    !is_default_ignorable(fr.cps[idx])) {
                    vis.emplace_back(fr.cps[idx], fr.byte_offsets[idx]);
                }
            }
            if (visual_rtl && fr.is_rtl && vis.size() > 1u) {
                std::reverse(vis.begin(), vis.end());
            }
            for (const auto& [cp, byte_off] : vis) {
                ShapedGlyph shaped;
                shaped.glyph = static_cast<uint16_t>(cp <= 0xFFFFu ? cp : '?');
                shaped.face = nullptr;
                shaped.shear = fr.shear;
                shaped.cluster = byte_off;
                shaped.advance = std::max(1.0f, font_size * 0.55f);
                fr.glyphs.push_back(shaped);
            }
        }
    }

    if (pre_reversed) {
        if (visual_rtl) {
            for (auto it = runs.rbegin(); it != runs.rend(); ++it) {
                out.insert(out.end(), it->glyphs.begin(), it->glyphs.end());
            }
        } else {
            for (const FaceRun& fr : runs) {
                out.insert(out.end(), fr.glyphs.begin(), fr.glyphs.end());
            }
        }
        return out;
    }

    // Emit shaped runs; if a contiguous RTL script span split across fallback
    // faces, reverse those subruns visually while keeping cluster order intact.
    std::size_t r = 0;
    while (r < runs.size()) {
        if (visual_rtl && runs[r].is_rtl) {
            std::size_t re = r + 1u;
            while (re < runs.size() && runs[re].is_rtl) ++re;
            for (std::size_t k = re; k > r; --k) {
                const auto& gs = runs[k - 1u].glyphs;
                out.insert(out.end(), gs.begin(), gs.end());
            }
            r = re;
        } else {
            const auto& gs = runs[r].glyphs;
            out.insert(out.end(), gs.begin(), gs.end());
            ++r;
        }
    }
    return out;
}

std::vector<FontRenderer::ShapedGlyph> FontRenderer::shape_text(std::string_view utf8_text,
                                                               float font_size, int font_weight,
                                                               std::string_view css_family,
                                                               bool italic, bool kerning,
                                                               bool visual_rtl,
                                                               bool pre_reversed,
                                                               int width_class,
                                                               uint8_t ligature_flags,
                                                               uint32_t script_context,
                                                               uint32_t script_context_danda,
                                                               float oblique_skew,
                                                               uint8_t caps_flags,
                                                               std::string_view language) const {
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    return shape_text(utf8_text, font_size, font_weight, family_id, italic, kerning,
                      visual_rtl, pre_reversed, width_class, ligature_flags, script_context,
                      script_context_danda, oblique_skew, caps_flags, language);
}

float FontRenderer::kerning_px_shaped(const ShapedGlyph& left, const ShapedGlyph& right,
                                      float font_size) const {
    if (!(font_size > 0.0f)) return 0.0f;
    if (!left.face || left.face != right.face) return 0.0f;
    if (!left.face->has_kerning()) return 0.0f;
    const float units = static_cast<float>(left.face->kerning_units_for_glyphs(left.glyph, right.glyph));
    if (units == 0.0f) return 0.0f;
    return units * font_size / static_cast<float>(left.face->units_per_em());
}

const GlyphBitmap& FontRenderer::get_glyph_shaped(const ShapedGlyph& glyph, int pixel_size,
                                                  int font_weight, float oblique_skew) {
    return get_glyph_shaped(glyph, static_cast<int64_t>(pixel_size) * 64, 0, font_weight, oblique_skew);
}

int64_t FontRenderer::size26_from_px(float font_size) {
    const float scaled = font_size * 64.0f;
    if (!std::isfinite(scaled) || scaled <= 0.0f) return 6 * 64;
    return std::clamp<int64_t>(static_cast<int64_t>(scaled), 6 * 64, 160 * 64);
}

void FontRenderer::pen_cell_phase26(float pos, int64_t& cell, int& phase26) {
    const int64_t pos64 = static_cast<int64_t>(std::floor(static_cast<double>(pos) * 64.0));
    int64_t q = pos64 / 64;
    int64_t r = pos64 % 64;
    if (r < 0) {
        r += 64;
        --q;
    }
    int64_t ph = ((r + 8) >> 4) << 4;
    if (ph >= 64) {
        ph = 0;
        ++q;
    }
    cell = q;
    phase26 = static_cast<int>(ph);
}

const GlyphBitmap& FontRenderer::get_glyph_shaped(const ShapedGlyph& glyph, int64_t pixel_size26,
                                                  int phase_x26, int font_weight, float oblique_skew) {
    const int64_t px26 = std::clamp<int64_t>(pixel_size26, 6 * 64, 160 * 64);
    const int weight = std::clamp(font_weight, 1, 1000);
    const bool bold = weight >= 600;
    // Full face identity: folding pointer bits aliases simultaneously live
    // family faces, now commonplace when one list spans many fonts. The skew
    // is in the key as an amount, not as "slanted": `oblique` leans 14deg and
    // `oblique 10deg` does not, and the two are different bitmaps of a glyph.
    const int skew_milli = glyph.shear ? static_cast<int>(std::lround(oblique_skew * 1000.0f)) : 0;
    const GlyphCacheKey key{glyph.face, glyph.glyph, 0, static_cast<int>(px26), weight, 5, skew_milli, true, phase_x26};
    auto it = m_cache.find(key);
    if (it != m_cache.end()) return it->second;
    if (m_cache.size() >= kMaxCachedGlyphs) m_cache.clear();

    GlyphBitmap bmp;
    if (glyph.face) {
        bmp = glyph.face->rasterize_glyph_index26(glyph.glyph, px26, phase_x26);
    } else {
        bmp = rasterize_fallback_8x8(glyph.glyph, static_cast<int>(std::lround(static_cast<double>(px26) / 64.0)), bold);
    }
    if (glyph.shear) apply_synthetic_oblique(bmp, oblique_skew);

    auto [ins, _] = m_cache.emplace(key, std::move(bmp));
    return ins->second;
}

float FontRenderer::advance_in_family(uint32_t codepoint, float font_size, int font_weight,
                                      int family_id, bool italic, int width_class) const {
    // Slant and width both reach `face_for`: an italic or condensed face can
    // have its own advances. Synthetic oblique changes ink, not pen movement.
    const TrueTypeFont* font = face_for(codepoint, font_weight, family_id, italic,
                                        nullptr, width_class);
    if (font) return font->glyph_advance(codepoint, font_size);
    return std::max(1.0f, font_size * 0.55f);
}

// The characters of a UTF-8 run, so a space can be told from the rest. Only
// the count and which are U+0020 matter here.
static std::vector<uint32_t> spacing_codepoints(std::string_view text) {
    std::vector<uint32_t> cps;
    cps.reserve(text.size());
    std::size_t pos = 0;
    while (pos < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[pos]);
        uint32_t cp = lead;
        std::size_t extra = 0;
        if (lead >= 0xF0) { cp = lead & 0x07u; extra = 3; }
        else if (lead >= 0xE0) { cp = lead & 0x0Fu; extra = 2; }
        else if (lead >= 0xC0) { cp = lead & 0x1Fu; extra = 1; }
        for (std::size_t k = 0; k < extra && pos + 1 < text.size(); ++k) {
            cp = (cp << 6) | (static_cast<unsigned char>(text[++pos]) & 0x3Fu);
        }
        cps.push_back(cp);
        ++pos;
    }
    return cps;
}

void FontRenderer::apply_char_spacing(std::vector<ShapedGlyph>& run, std::string_view text,
                                      float letter_px, float word_px, bool after_last) {
    if (run.empty()) return;
    if (letter_px == 0.0f && word_px == 0.0f) return;

    // A shaped run holds one glyph per character except where `GSUB` made a
    // ligature (fewer) or a mark was attached (more). The character boundary
    // is the run's own structure: a glyph that is not a mark ends one.
    const std::vector<uint32_t> cps = spacing_codepoints(text);
    const bool counts_agree = (run.size() == cps.size());
    std::size_t char_index = 0;
    for (std::size_t i = 0; i < run.size(); ++i) {
        const bool last_of_character = (i + 1 == run.size()) || !run[i + 1].is_mark;
        if (!last_of_character) continue;
        const bool is_space = counts_agree ? (i < cps.size() && cps[i] == 0x20)
                                           : (char_index < cps.size() && cps[char_index] == 0x20);
        ++char_index;
        if (!after_last && i + 1 == run.size()) break;
        float add = letter_px;
        if (is_space) add += word_px;
        if (add == 0.0f) continue;
        // The character does not stretch: the distance after it does.
        run[i].advance += add;
    }
}

float FontRenderer::measure_text(std::string_view utf8_text, float font_size, int font_weight,
                                 std::string_view css_family, bool italic, bool kerning,
                                 int width_class, bool visual_rtl, bool pre_reversed,
                                 uint8_t ligature_flags, uint32_t script_context,
                                 uint32_t script_context_danda,
                                 float letter_spacing, float word_spacing, uint8_t caps_flags,
                                 std::string_view language) {
    if (utf8_text.empty() || font_size <= 0.0f) return 0.0f;
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    // Most intrinsic-size calls ask for the same short words repeatedly, even
    // across relayout. Avoid retaining large or non-finite inputs.
    const bool cacheable = utf8_text.size() <= 64 && std::isfinite(font_size);
    MeasureKey key;
    if (cacheable) {
        key = MeasureKey{std::string(utf8_text), font_size, family_id, font_weight,
                         width_class, script_context, script_context_danda, ligature_flags,
                         caps_flags, italic,
                         kerning, visual_rtl, pre_reversed, letter_spacing, word_spacing,
                         std::string(language)};
        const auto found = m_measure_cache.find(key);
        if (found != m_measure_cache.end()) return found->second;
    }
    // The slant is a painting choice and changes no advance, so the measurement
    // asks the shaper for the default one and reads the widths it already had.
    std::vector<ShapedGlyph> shaped =
        shape_text(utf8_text, font_size, font_weight, family_id, italic, kerning,
                   visual_rtl, pre_reversed, width_class, ligature_flags, script_context,
                   script_context_danda, kSyntheticObliqueSkew, caps_flags, language);
    // CSS adds the spacing of the last character as well; see
    // `apply_char_spacing`. Measured here, drawn by `draw_text` with the same
    // call, so the box is sized for the ink that lands in it.
    apply_char_spacing(shaped, utf8_text, letter_spacing, word_spacing, true);
    float total = 0.0f;
    for (const ShapedGlyph& sg : shaped) {
        total += sg.advance;
    }
    if (cacheable) {
        if (m_measure_cache.size() >= kMaxCachedMeasures) m_measure_cache.clear();
        m_measure_cache.emplace(std::move(key), total);
    }
    return total;
}

const GlyphBitmap& FontRenderer::get_glyph(uint32_t codepoint, int pixel_size, int font_weight,
                                           int family_id, bool italic, int width_class) {
    const int px = std::clamp(pixel_size, 6, 160);
    const int weight = std::clamp(font_weight, 1, 1000);
    const int stretch_class = std::clamp(width_class, 1, 9);
    const bool bold = weight >= 600;
    // Keep every family/list id bit. Expanded lists must not collide with
    // each other, the public sentinels, or families 8192 positions apart.
    const int skew_milli = italic ? static_cast<int>(std::lround(kSyntheticObliqueSkew * 1000.0f)) : 0;
    const GlyphCacheKey key{nullptr, codepoint, family_id, px * 64, weight, stretch_class, skew_milli, false, 0};
    auto it = m_cache.find(key);
    if (it != m_cache.end()) return it->second;

    if (m_cache.size() >= kMaxCachedGlyphs) {
        m_cache.clear();
    }

    GlyphBitmap bmp;
    bool shear = false;
    const TrueTypeFont* face = face_for(codepoint, weight, family_id, italic, &shear, stretch_class);
    if (face) {
        bmp = face->rasterize_glyph(codepoint, px);
    } else {
        bmp = rasterize_fallback_8x8(codepoint, px, bold);
    }
    if (shear) apply_synthetic_oblique(bmp, kSyntheticObliqueSkew);

    auto [ins, _] = m_cache.emplace(key, std::move(bmp));
    return ins->second;
}

void FontRenderer::draw_text(
    float top_x,
    float top_y,
    std::string_view utf8_text,
    float font_size,
    int font_weight,
    const std::function<void(int px, int py, uint8_t coverage)>& emit_pixel,
    std::string_view css_family,
    bool italic,
    bool kerning,
    bool visual_rtl,
    bool pre_reversed,
    int width_class,
    uint8_t ligature_flags,
    float baseline_offset,
    uint32_t script_context,
    uint32_t script_context_danda,
    float oblique_skew,
    float letter_spacing,
    float word_spacing,
    uint8_t caps_flags,
    std::string_view language
) {
    if (utf8_text.empty() || font_size <= 0.0f) return;
    const int family_id = css_family.empty() ? kDefaultFamily : text_family_id_for(css_family);
    const int64_t px_size26 = size26_from_px(font_size);
    const bool bold = font_weight >= 600;
    const bool synthetic_bold = bold && !m_bold.is_loaded() && m_regular.is_loaded();

    // The baseline comes from the face the element asked for, which is the
    // face the line builder measured with. It used to come from the primary
    // whatever the family was, so text in a named family sat a little higher
    // or lower than the box that had been laid out around it.
    const TrueTypeFont* font = family_face(family_id, font_weight, bold, italic, width_class);
    if (!font) {
        font = (bold && m_bold.is_loaded())
                   ? &m_bold
                   : (m_regular.is_loaded() ? &m_regular : nullptr);
    }
    // Position the baseline inside the line box: a run laid out by the inline
    // formatting context carries its CSS baseline offset (`ascent +
    // (line-height - (ascent + descent)) / 2`, the used line-height's own);
    // a run without one keeps the `1.25 * font_size` ink-box convention.
    float ink_box_offset = font_size * 0.92f;
    if (font) {
        const float scale = font_size / static_cast<float>(font->units_per_em());
        const float asc = static_cast<float>(font->ascent()) * scale;
        const float desc = static_cast<float>(-font->descent()) * scale;
        const float leading = std::max(0.0f, font_size * 1.25f - (asc + desc));
        ink_box_offset = asc + leading * 0.5f;
    }
    if (baseline_offset < 0.0f) baseline_offset = ink_box_offset;

    float pen_x = top_x;
    const float baseline_f = top_y + baseline_offset;

    // The same list `measure_text` summed, glyph for glyph: painting walks what
    // shaping produced (`GSUB` ligatures and `GPOS`/legacy-`kern` positioning
    // already baked into `advance`, `x_offset`, `y_offset`), so measurement and
    // ink agree to the pixel.
    std::vector<ShapedGlyph> shaped =
        shape_text(utf8_text, font_size, font_weight, family_id, italic, kerning,
                   visual_rtl, pre_reversed, width_class, ligature_flags, script_context,
                   script_context_danda, oblique_skew, caps_flags, language);
    // The same words `measure_text` widened, widened the same way: the pen
    // lands where layout said the next glyph goes, not where the face alone
    // would have put it.
    apply_char_spacing(shaped, utf8_text, letter_spacing, word_spacing, true);
    for (std::size_t i = 0; i < shaped.size(); ++i) {
        // A synthesised small capital is drawn at its own pixel size; every
        // other glyph at the run's.
        const int64_t glyph_px26 = shaped[i].synth_px > 0 ? static_cast<int64_t>(shaped[i].synth_px) * 64 : px_size26;
        int64_t pen_cell = 0;
        int phase26 = 0;
        pen_cell_phase26(pen_x + shaped[i].x_offset, pen_cell, phase26);
        const GlyphBitmap& g = get_glyph_shaped(shaped[i], glyph_px26, phase26, font_weight, oblique_skew);
        if (g.width > 0 && g.height > 0) {
            const int gx0 = static_cast<int>(pen_cell) + g.bearing_x;
            const int gy0 = static_cast<int>(std::lround(baseline_f - shaped[i].y_offset)) - g.bearing_y;
            for (int r = 0; r < g.height; ++r) {
                for (int c = 0; c < g.width; ++c) {
                    const uint8_t cov = g.coverage[static_cast<std::size_t>(r * g.width + c)];
                    if (cov > 0) {
                        emit_pixel(gx0 + c, gy0 + r, cov);
                        if (synthetic_bold) {
                            emit_pixel(gx0 + c + 1, gy0 + r, cov);
                        }
                    }
                }
            }
        }
        pen_x += shaped[i].advance;
    }
}

} // namespace litebird
