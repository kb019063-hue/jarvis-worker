#include "litebird/render/TerminalRenderer.hpp"
#include "litebird/render/TerminalGraphemeTables.hpp"
#include "litebird/render/TerminalWidthTables.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>

namespace litebird {

namespace {
// A cell is a character, not a byte (Phase 241). The bytes of a UTF-8 sequence
// used to be one cell each and every one of them outside `0x20..0x7e` was
// replaced by `?`, so no page in any language but English could be shown.
//
// The stream still never carries an untrusted byte: a cluster is written out
// only when it is a scalar value, and a control character, a lone surrogate or
// malformed UTF-8 becomes U+FFFD, which no terminal reads as a command.

/// Whether `cp` may be written into the terminal stream at all. C0 (including
/// ESC, BEL and CR), DEL, the C1 range that 8-bit terminals read as commands,
/// and the two Unicode line/paragraph separators are not text a page may put in
/// front of a reader's terminal.
bool is_forbidden_in_terminal(uint32_t cp) {
    if (cp < 0x20) return true;
    if (cp == 0x7F) return true;
    if (cp >= 0x80 && cp <= 0x9F) return true;
    if (cp == 0x2028 || cp == 0x2029) return true;
    return false;
}

/// `cp` as UTF-8. The replacement character and every character that gets this
/// far is a scalar value, so there is no error case.
std::string utf8_encode(uint32_t cp) {
    std::string out;
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
    return out;
}

/// Decodes one code point from `bytes` at `at`. Answers the number of bytes
/// consumed (1 for an error) and sets `cp` to U+FFFD when the sequence is
/// malformed, so a bad byte advances the walk by exactly one and cannot loop.
size_t decode_cluster_codepoint(std::string_view bytes, size_t at, uint32_t& cp) {
    const auto lead = static_cast<unsigned char>(bytes[at]);
    if (lead < 0x80) { cp = lead; return 1; }
    size_t need = 0;
    uint32_t value = 0;
    uint32_t minimum = 0;
    if ((lead & 0xE0) == 0xC0) { need = 1; value = lead & 0x1Fu; minimum = 0x80u; }
    else if ((lead & 0xF0) == 0xE0) { need = 2; value = lead & 0x0Fu; minimum = 0x800u; }
    else if ((lead & 0xF8) == 0xF0) { need = 3; value = lead & 0x07u; minimum = 0x10000u; }
    else { cp = 0xFFFD; return 1; }
    if (at + need >= bytes.size()) { cp = 0xFFFD; return 1; }
    for (size_t i = 1; i <= need; ++i) {
        const auto byte = static_cast<unsigned char>(bytes[at + i]);
        if ((byte & 0xC0) != 0x80) { cp = 0xFFFD; return 1; }
        value = (value << 6) | (byte & 0x3Fu);
    }
    if (value < minimum || value > 0x10FFFFu || (value >= 0xD800u && value <= 0xDFFFu)) {
        cp = 0xFFFD;
        return 1;
    }
    cp = value;
    return need + 1;
}

/// Whether `cp` is an Extended_Pictographic: one that may follow a zero-width
/// joiner under GB10. The ZWJ-follow table holds the pictographs and the marks
/// that join them; the Extend table holds the marks, so the difference is the
/// pictographs themselves.
bool zwj_follows_extpict(uint32_t cp) {
    return terminal_zwj_follows(cp) && !terminal_gcb_extend(cp);
}

/// The Hangul jamo join matrix GB11 induces: L joins L and V, V joins V and T,
/// T joins T.
bool hangul_joins(int previous_class, int next_class) {
    return (previous_class == 1 && next_class == 1) ||
           (previous_class == 1 && next_class == 2) ||
           (previous_class == 2 && next_class == 2) ||
           (previous_class == 2 && next_class == 3) ||
           (previous_class == 3 && next_class == 3);
}

/// Whether `next` extends the cluster `previous` belongs to, in the terms of
/// UAX #29 that this renderer needs. Every class comes from the generated
/// Grapheme_Cluster_Break tables (Phase 628): Extend joins what it follows
/// (GB7, and the joiner itself by GB8), a Control breaks the cluster on both
/// sides (GB4/GB5/GB6), a zero-width joiner lets an Extended_Pictographic
/// follow it when the joiner is itself glued to a preceding ExtPict (GB10),
/// Hangul jamo join by their classes (GB11), and a Prepend never breaks
/// before what follows (GB9). Regional indicators are handled by the caller:
/// GB12/GB13 need the parity of the whole preceding RI run, not only these two
/// code points. CR and LF cannot reach this function -- the sanitizer
/// replaces them with U+FFFD before the walk -- so GB3 has no case here.
///
/// `previous_is_glued_zwj` says whether `previous` is a zero-width joiner
/// that is itself glued to a preceding Extended_Pictographic; the caller
/// tracks it as it walks, because GB10 needs the character before the joiner
/// and this function only sees two.
bool extends_cluster(uint32_t previous, uint32_t next, bool previous_is_glued_zwj) {
    if (terminal_gcb_control(previous)) return false;  // GB4/GB5/GB6: break after a Control
    if (terminal_gcb_control(next)) return false;      // GB5/GB6: break before a Control
    if (terminal_gcb_extend(next)) return true;        // GB7, and GB8 for the joiner itself
    if (previous == 0x200D && previous_is_glued_zwj && zwj_follows_extpict(next)) return true;  // GB10
    const int previous_hangul = terminal_hangul_class(previous);
    if (previous_hangul != 0) {
        const int next_hangul = terminal_hangul_class(next);
        if (next_hangul != 0 && hangul_joins(previous_hangul, next_hangul)) return true;  // GB11
    }
    if (terminal_gcb_prepend(previous)) return true;  // GB9
    return false;
}

Color over_opaque(Color src, Color dst) {
    const unsigned a = src.a;
    auto over = [a](unsigned s, unsigned d) -> uint8_t {
        return static_cast<uint8_t>((s * a + d * (255u - a) + 127u) / 255u);
    };
    return Color(over(src.r, dst.r), over(src.g, dst.g), over(src.b, dst.b));
}

// map_rect takes extrema of four transformed corners; std::min/max can hide
// a NaN in one corner, so reject invalid transforms before mapping geometry.
bool finite_transform(const TransformMatrix2D& t) {
    return std::isfinite(t.a) && std::isfinite(t.b) && std::isfinite(t.c) &&
           std::isfinite(t.d) && std::isfinite(t.e) && std::isfinite(t.f);
}

struct CellRange { int first_col, last_col, first_row, last_row; };

// Intersect in double precision before converting to integers: huge and
// non-finite geometry must not overflow an integer or get clamped onto an
// edge cell. Right and bottom are exclusive, as for bitmap rectangles.
bool intersecting_cells(const Rect& rect, float scroll_x, float scroll_y,
                        int cols, int rows, float cell_w, float cell_h,
                        CellRange& cells) {
    if (cols <= 0 || rows <= 0 || cell_w <= 0 || cell_h <= 0 ||
        !std::isfinite(rect.x) || !std::isfinite(rect.y) ||
        !std::isfinite(rect.width) || !std::isfinite(rect.height) ||
        !std::isfinite(scroll_x) || !std::isfinite(scroll_y) ||
        !std::isfinite(cell_w) || !std::isfinite(cell_h) ||
        rect.width <= 0 || rect.height <= 0) return false;

    const double left = (static_cast<double>(rect.x) - scroll_x) / cell_w;
    const double right = (static_cast<double>(rect.x) + rect.width - scroll_x) / cell_w;
    const double top = (static_cast<double>(rect.y) - scroll_y) / cell_h;
    const double bottom = (static_cast<double>(rect.y) + rect.height - scroll_y) / cell_h;
    if (right <= 0 || bottom <= 0 || left >= cols || top >= rows) return false;
    cells = {static_cast<int>(std::floor(std::clamp(left, 0.0, static_cast<double>(cols)))),
             static_cast<int>(std::ceil(std::clamp(right, 0.0, static_cast<double>(cols)))) - 1,
             static_cast<int>(std::floor(std::clamp(top, 0.0, static_cast<double>(rows)))),
             static_cast<int>(std::ceil(std::clamp(bottom, 0.0, static_cast<double>(rows)))) - 1};
    return cells.first_col <= cells.last_col && cells.first_row <= cells.last_row;
}

struct CellOutline {
    CellRange visible;
    double left, right, top, bottom; // original edges, not clamped to the viewport
};

bool intersecting_outline(const Rect& rect, float scroll_x, float scroll_y,
                          int cols, int rows, float cell_w, float cell_h,
                          CellOutline& outline) {
    if (!intersecting_cells(rect, scroll_x, scroll_y, cols, rows, cell_w, cell_h,
                            outline.visible)) return false;
    outline.left = std::floor((static_cast<double>(rect.x) - scroll_x) / cell_w);
    outline.right = std::ceil((static_cast<double>(rect.x) + rect.width - scroll_x) / cell_w) - 1;
    outline.top = std::floor((static_cast<double>(rect.y) - scroll_y) / cell_h);
    outline.bottom = std::ceil((static_cast<double>(rect.y) + rect.height - scroll_y) / cell_h) - 1;
    return true;
}

enum class OutlineSide { Top, Right, Bottom, Left };
struct OutlineSides { bool top, right, bottom, left; };

// The glyphs an outline edge paints per cell, per style. UTF-8 box-drawing
// characters are width 1 here (the width tables default to 1 outside the
// ranges they name). A dashed or dotted edge leaves every other cell empty.
// `dotted` is a middle dot, not the box-drawing quadruple dash: the bitmap
// backend draws circles for it, and a dash mark made `dotted` look like
// `dashed` in a terminal.
// `groove` and `ridge` split the cell the way the bitmap splits the band
// (Phase 834): the glyph is a half block, its own half painted in the inner
// tone as the foreground colour and the background colour left showing the
// outer one, so one cell carries the two tones and the two members of the
// pair draw opposite ways. Which half is the glyph's depends on the edge:
// the outer tone must fall on the half that faces out of the box, so a top
// edge (outside up) paints `▄` -- its lower, inner half in the foreground --
// and a bottom edge paints `▀`; a left edge paints `▐` and a right one `▌`.
// `inset` and `outset` keep the heavy lines, `━` and `┃`, tinted per edge in
// the handler below, where they had been drawn in the edge's own colour.
const char* outline_glyph_horizontal(BorderStyle style, OutlineSide side) {
    switch (style) {
        case BorderStyle::Double: return "\u2550";   // ═
        case BorderStyle::Dashed: return "\u2504";   // ┄
        case BorderStyle::Dotted: return "\u00b7";   // ·
        case BorderStyle::Groove:
        case BorderStyle::Ridge:
            return side == OutlineSide::Top ? "\u2584" /* ▄ */ : "\u2580" /* ▀ */;
        case BorderStyle::Inset:
        case BorderStyle::Outset: return "\u2501";   // ━
        default: return "-";
    }
}
const char* outline_glyph_vertical(BorderStyle style, OutlineSide side) {
    switch (style) {
        case BorderStyle::Double: return "\u2551";   // ║
        case BorderStyle::Dashed: return "\u2506";   // ┆
        case BorderStyle::Dotted: return "\u00b7";   // ·
        case BorderStyle::Groove:
        case BorderStyle::Ridge:
            return side == OutlineSide::Left ? "\u2590" /* ▐ */ : "\u258C" /* ▌ */;
        case BorderStyle::Inset:
        case BorderStyle::Outset: return "\u2503";   // ┃
        default: return "|";
    }
}
const char* outline_glyph_corner(BorderStyle h_style, BorderStyle v_style, int corner) {
    // 0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right; `h_style` is
    // the horizontal edge that owns the corner and `v_style` the vertical
    // one that meets it there. The horizontal edge owns the corner, so a
    // style that is not itself toned keeps the glyph it always had.
    if (h_style == BorderStyle::Double) {
        switch (corner) {
            case 0: return "\u2554";   // ╔
            case 1: return "\u2557";   // ╗
            case 2: return "\u255a";   // ╚
            default: return "\u255d";  // ╝
        }
    }
    if (h_style == BorderStyle::Groove || h_style == BorderStyle::Ridge) {
        // A triangle whose painted half faces the box's interior: the cell's
        // foreground carries the owning edge's inner tone there and its
        // background the outer one, so the corner splits along the diagonal
        // the bitmap's miter join divides it by (Phase 597) -- outer tone
        // out, inner tone in.
        switch (corner) {
            case 0: return "\u25e3";   // ◢ lower right: the interior of a top-left corner
            case 1: return "\u25e2";   // ◣ lower left: the interior of a top-right corner
            case 2: return "\u25e5";   // ◥ upper right: the interior of a bottom-left corner
            default: return "\u25e4";  // ◤ upper left: the interior of a bottom-right corner
        }
    }
    if (h_style == BorderStyle::Inset || h_style == BorderStyle::Outset) {
        // The corner halves take the tone of the edge that continues into
        // them. When both edges are of the inset/outset family and take the
        // same tone here (both dark or both light: `inset`'s top-left and
        // bottom-right, `outset`'s too), the box glyph says it all; the
        // mixed corners draw the triangle whose painted half is the
        // horizontal edge's, with the vertical edge's tone in the background.
        const bool h_dark = (h_style == BorderStyle::Inset) == (corner <= 1);
        const bool v_dark = (v_style == BorderStyle::Inset) == (corner == 0 || corner == 2);
        const bool uniform = (v_style == BorderStyle::Inset || v_style == BorderStyle::Outset) &&
                             h_dark == v_dark;
        if (uniform) {
            switch (corner) {
                case 0: return "\u250f";   // ┏
                case 1: return "\u2513";   // ┓
                case 2: return "\u2517";   // ┗
                default: return "\u251b";  // ┛
            }
        }
        switch (corner) {
            case 0: return "\u25e5";   // ◥ upper right: a top-left corner's horizontal half
            case 1: return "\u25e4";   // ◤ upper left: a top-right corner's horizontal half
            case 2: return "\u25e3";   // ◢ lower right: a bottom-left corner's horizontal half
            default: return "\u25e2";  // ◣ lower left: a bottom-right corner's horizontal half
        }
    }
    return "+";
}
bool outline_edge_gap(BorderStyle style) {
    return style == BorderStyle::Dashed || style == BorderStyle::Dotted;
}

// Visit only real outline edges. Clamping the edges themselves would invent
// borders at the viewport boundary when a box is partially or wholly outside.
// The visitor performs clipping and chooses what to paint in each cell; the
// glyph is UTF-8 text whose width is one cell. `paint` takes the cell, the
// glyph, the edge the cell belongs to, and -- at a corner -- the edge that
// meets it there (the same edge twice along a run).
template <typename PaintCell>
void visit_outline(const CellOutline& o, OutlineSides sides, int cols, int rows,
                   const EdgeStyles& styles, PaintCell paint) {
    auto on_screen = [](double value, int size) { return value >= 0 && value < size; };
    const bool has_top = sides.top && on_screen(o.top, rows);
    const bool has_bottom = sides.bottom && on_screen(o.bottom, rows);
    const bool has_left = sides.left && on_screen(o.left, cols);
    const bool has_right = sides.right && on_screen(o.right, cols);
    const auto gap = [&styles](OutlineSide side) {
        switch (side) {
            case OutlineSide::Top: return outline_edge_gap(styles.top);
            case OutlineSide::Right: return outline_edge_gap(styles.right);
            case OutlineSide::Bottom: return outline_edge_gap(styles.bottom);
            case OutlineSide::Left: return outline_edge_gap(styles.left);
        }
        return false;
    };
    // A dashed or dotted edge leaves every other cell empty, counting from
    // the box's own edge -- the bitmap backend starts its first dash or dot
    // at the box, so the pattern is fixed to the box and not to the screen
    // grid. Counting from the absolute column would shift the pattern by a
    // cell whenever the box sits at an odd column, and again on every scroll.
    if (has_top) {
        const char* glyph = outline_glyph_horizontal(styles.top, OutlineSide::Top);
        const bool skip = gap(OutlineSide::Top);
        for (int c = o.visible.first_col; c <= o.visible.last_col; ++c) {
            if (skip && ((c - o.visible.first_col) % 2) != 0) continue;
            paint(c, static_cast<int>(o.top), glyph, OutlineSide::Top, OutlineSide::Top);
        }
    }
    if (has_bottom) {
        const char* glyph = outline_glyph_horizontal(styles.bottom, OutlineSide::Bottom);
        const bool skip = gap(OutlineSide::Bottom);
        for (int c = o.visible.first_col; c <= o.visible.last_col; ++c) {
            if (skip && ((c - o.visible.first_col) % 2) != 0) continue;
            paint(c, static_cast<int>(o.bottom), glyph, OutlineSide::Bottom, OutlineSide::Bottom);
        }
    }
    if (has_left) {
        const char* glyph = outline_glyph_vertical(styles.left, OutlineSide::Left);
        const bool skip = gap(OutlineSide::Left);
        for (int r = o.visible.first_row; r <= o.visible.last_row; ++r) {
            if (skip && ((r - o.visible.first_row) % 2) != 0) continue;
            paint(static_cast<int>(o.left), r, glyph, OutlineSide::Left, OutlineSide::Left);
        }
    }
    if (has_right) {
        const char* glyph = outline_glyph_vertical(styles.right, OutlineSide::Right);
        const bool skip = gap(OutlineSide::Right);
        for (int r = o.visible.first_row; r <= o.visible.last_row; ++r) {
            if (skip && ((r - o.visible.first_row) % 2) != 0) continue;
            paint(static_cast<int>(o.right), r, glyph, OutlineSide::Right, OutlineSide::Right);
        }
    }
    // At a visible intersection the horizontal edge owns the corner color.
    if (has_top && has_left) paint(static_cast<int>(o.left), static_cast<int>(o.top), outline_glyph_corner(styles.top, styles.left, 0), OutlineSide::Top, OutlineSide::Left);
    if (has_top && has_right) paint(static_cast<int>(o.right), static_cast<int>(o.top), outline_glyph_corner(styles.top, styles.right, 1), OutlineSide::Top, OutlineSide::Right);
    if (has_bottom && has_left) paint(static_cast<int>(o.left), static_cast<int>(o.bottom), outline_glyph_corner(styles.bottom, styles.left, 2), OutlineSide::Bottom, OutlineSide::Left);
    if (has_bottom && has_right) paint(static_cast<int>(o.right), static_cast<int>(o.bottom), outline_glyph_corner(styles.bottom, styles.right, 3), OutlineSide::Bottom, OutlineSide::Right);
}
} // namespace

TerminalRenderer::TerminalRenderer(int cols, int rows, float cell_w, float cell_h,
                                   bool ambiguous_wide)
    : m_cols(std::max(cols, 0)), m_rows(std::max(rows, 0)), m_cell_w(cell_w), m_cell_h(cell_h),
      m_ambiguous_wide(ambiguous_wide),
      m_grid(static_cast<size_t>(m_cols) * static_cast<size_t>(m_rows)) {
    // Fill with default background
    for (auto& cell : m_grid) {
        cell.cluster = " ";
        cell.codepoint = ' ';
        cell.width = 1;
        cell.fg = Color(220, 220, 220);
        cell.bg = Color(30, 30, 30);
    }
}

bool TerminalRenderer::ambiguous_wide_from_env() {
    // The setting is the terminal's, not the page's (Phase 241): the process
    // is told which terminal it is drawing to, the way it is told the clock
    // and the CA file. The value-word `wide` reads as itself; anything else
    // is the default one-column mode most terminals use.
    const char* value = std::getenv("LITEBIRD_TERMINAL_AMBIGUOUS");
    return value != nullptr && std::string_view(value) == "wide";
}

bool TerminalRenderer::inside_clip(int col, int row) const {
    if (m_clip_stack.empty()) return true;
    // The cell's centre, not its top-left corner: an ordinary cell is
    // ten pixels wide and a corner radius may be small, so the corner of a
    // cell says nothing about whether that cell is round. The centre is the
    // point whose answer is the cell's own (a point, not the bitmap path's
    // fraction of coverage -- a cell is whole or absent).
    const double px = (static_cast<double>(col) + 0.5) * m_cell_w + m_scroll_x;
    const double py = (static_cast<double>(row) + 0.5) * m_cell_h + m_scroll_y;
    if (!std::isfinite(px) || !std::isfinite(py)) return false;
    for (const auto& clip : m_clip_stack) {
        const Rect& r = clip.rect;
        if (!std::isfinite(r.x) || !std::isfinite(r.y) ||
            !std::isfinite(r.width) || !std::isfinite(r.height) ||
            r.width <= 0 || r.height <= 0 || px < r.x || py < r.y ||
            px >= static_cast<double>(r.x) + r.width ||
            py >= static_cast<double>(r.y) + r.height) return false;
        if (clip.radius > 0.5f) {
            // An `overflow: hidden` box with a `border-radius` clips to the
            // rounded box, not to its bounding rectangle (CSS 2.1 §11.1.1).
            // The bitmap renderer asks its signed distance per pixel and keeps
            // a fraction of coverage; a cell cannot show a fraction, so the
            // question asked here is the one that keeps the terminal honest
            // with the pixels: would *any* pixel of this cell have been kept?
            // That is `min over the cell of sdf <= 0`, which is the distance
            // from the cell's rectangle to the corner circle, not from its
            // centre. Asking the centre alone lost a corner cell a renderer
            // that paints by pixels would have painted (finding 903): a
            // 70x90 box with a 40px radius drew as a rectangle.
            const double radius = std::min({static_cast<double>(clip.radius),
                                            static_cast<double>(r.width) / 2.0,
                                            static_cast<double>(r.height) / 2.0});
            const double cell_x = static_cast<double>(col) * m_cell_w + m_scroll_x;
            const double cell_y = static_cast<double>(row) * m_cell_h + m_scroll_y;
            // The straight part of each edge, the box inset by the radius.
            const double qx = std::clamp(cell_x + static_cast<double>(m_cell_w) / 2.0,
                                         static_cast<double>(r.x) + radius,
                                         static_cast<double>(r.x) + static_cast<double>(r.width) - radius);
            const double qy = std::clamp(cell_y + static_cast<double>(m_cell_h) / 2.0,
                                         static_cast<double>(r.y) + radius,
                                         static_cast<double>(r.y) + static_cast<double>(r.height) - radius);
            // The cell's nearest point to that inset box's nearest point:
            // zero when the cell straddles the straight edge or reaches the
            // corner's arc, and positive only away from the whole box.
            const double nearest_x = std::clamp(qx, cell_x, cell_x + static_cast<double>(m_cell_w));
            const double nearest_y = std::clamp(qy, cell_y, cell_y + static_cast<double>(m_cell_h));
            if (std::hypot(nearest_x - qx, nearest_y - qy) > radius) return false;
        }
    }
    return true;
}

void TerminalRenderer::execute_command(const PaintCommand& cmd) {
    std::visit([this](auto&& arg) {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, PushOpacityCommand>) {
            const bool skip = (m_skip_depth > 0 || arg.opacity <= 0.0f);
            m_opacity_skip_stack.push_back(skip);
            if (skip) ++m_skip_depth;
            return;
        } else if constexpr (std::is_same_v<T, PopOpacityCommand>) {
            if (!m_opacity_skip_stack.empty()) {
                if (m_opacity_skip_stack.back() && m_skip_depth > 0) --m_skip_depth;
                m_opacity_skip_stack.pop_back();
            }
            return;
        } else if (m_skip_depth > 0) {
            return;
        } else if constexpr (std::is_same_v<T, DrawCanvasCommand>) {
            // A canvas covers the viewport even after terminal scrolling. Its
            // transparent channels composite over the ordinary white canvas,
            // just as they do in the bitmap/PNG renderer.
            Color base = arg.color;
            if (arg.gradient && !arg.gradient->stops.empty()) {
                base = over_opaque(arg.gradient->stops.front().color, over_opaque(base, Color::white()));
            }
            const Color background = over_opaque(base, Color::white());
            for (int row = 0; row < m_rows; ++row) {
                for (int col = 0; col < m_cols; ++col) {
                    if (inside_clip(col, row)) m_grid[row * m_cols + col].bg = background;
                }
            }
        } else if constexpr (std::is_same_v<T, DrawBackdropCommand>) {
            // A terminal cell has no alpha to blend with, so the backdrop's
            // colour is composited over whatever each cell already shows. The
            // UA colour is 10% black, which is what makes a modal dialog's
            // surroundings visibly dimmer here too.
            for (int row = 0; row < m_rows; ++row) {
                for (int col = 0; col < m_cols; ++col) {
                    if (!inside_clip(col, row)) continue;
                    auto& cell = m_grid[row * m_cols + col];
                    cell.bg = over_opaque(arg.color, cell.bg);
                }
            }
        } else if constexpr (std::is_same_v<T, PushTransformCommand>) {
            auto curr = current_transform();
            m_transform_stack.push_back(curr.multiply(arg.matrix));
        } else if constexpr (std::is_same_v<T, PopTransformCommand>) {
            if (!m_transform_stack.empty()) m_transform_stack.pop_back();
        } else if constexpr (std::is_same_v<T, PushClipCommand>) {
            if (!finite_transform(current_transform()) ||
                !std::isfinite(arg.rect.x) || !std::isfinite(arg.rect.y) ||
                !std::isfinite(arg.rect.width) || !std::isfinite(arg.rect.height) ||
                arg.rect.width <= 0 || arg.rect.height <= 0) {
                m_clip_stack.emplace_back(); // an invalid/empty clip admits no ink
            } else {
                ClipRegion region;
                region.rect = current_transform().map_rect(arg.rect);
                // The radius is mapped the way the bitmap path maps it: a
                // scale of 2 makes a 16px corner a 32px one on the cells
                // actually clipped.
                const Rect& tr = region.rect;
                const Rect& src = arg.rect;
                const float sx = src.width > 0.0f ? tr.width / src.width : 1.0f;
                const float sy = src.height > 0.0f ? tr.height / src.height : 1.0f;
                region.radius = arg.border_radius * std::min(sx, sy);
                m_clip_stack.push_back(region);
            }
        } else if constexpr (std::is_same_v<T, PopClipCommand>) {
            if (!m_clip_stack.empty()) m_clip_stack.pop_back();
        } else if constexpr (std::is_same_v<T, DrawShadowCommand>) {
            if (!finite_transform(current_transform()) ||
                !std::isfinite(arg.rect.x) || !std::isfinite(arg.rect.y) ||
                !std::isfinite(arg.rect.width) || !std::isfinite(arg.rect.height) ||
                arg.rect.width <= 0 || arg.rect.height <= 0) return;
            Rect tr = current_transform().map_rect(arg.rect);
            tr.x += arg.x_offset;
            tr.y += arg.y_offset;
            CellRange cells;
            if (!intersecting_cells(tr, m_scroll_x, m_scroll_y, m_cols, m_rows,
                                    m_cell_w, m_cell_h, cells)) return;
            // The bitmap painter uses 0.6 of the shadow's alpha at its core.
            // A terminal has no blur kernel: approximate only that core, with
            // the specified color, and still honor its enclosing clips.
            Color shadow = arg.color;
            shadow.a = static_cast<uint8_t>(shadow.a * 0.6f);
            if (shadow.is_transparent()) return;
            for (int r = cells.first_row; r <= cells.last_row; ++r) {
                for (int c = cells.first_col; c <= cells.last_col; ++c) {
                    if (!inside_clip(c, r)) continue;
                    auto& cell = m_grid[static_cast<size_t>(r) * m_cols + c];
                    cell.bg = over_opaque(shadow, cell.bg);
                }
            }
        } else if constexpr (std::is_same_v<T, DrawRectCommand>) {
            Rect tr = current_transform().map_rect(arg.rect);
            CellRange cells;
            if (!intersecting_cells(tr, m_scroll_x, m_scroll_y, m_cols, m_rows,
                                    m_cell_w, m_cell_h, cells)) return;
            Color fill = arg.color;
            if (arg.gradient && !arg.gradient->stops.empty()) {
                fill = arg.gradient->stops.front().color;
            }
            for (int r = cells.first_row; r <= cells.last_row; ++r) {
                for (int c = cells.first_col; c <= cells.last_col; ++c) {
                    if (!inside_clip(c, r)) continue;
                    auto& cell = m_grid[r * m_cols + c];
                    cell.bg = over_opaque(fill, cell.bg);
                }
            }
        } else if constexpr (std::is_same_v<T, DrawBorderCommand>) {
            if (!finite_transform(current_transform()) ||
                !std::isfinite(arg.rect.x) || !std::isfinite(arg.rect.y) ||
                !std::isfinite(arg.rect.width) || !std::isfinite(arg.rect.height) ||
                arg.rect.width <= 0 || arg.rect.height <= 0) return;
            const Rect tr = current_transform().map_rect(arg.rect);
            CellOutline outline;
            if (!intersecting_outline(tr, m_scroll_x, m_scroll_y, m_cols, m_rows,
                                      m_cell_w, m_cell_h, outline)) return;
            const EdgeColors colors = arg.edge_colors.value_or(EdgeColors(arg.color));
            const OutlineSides sides{
                arg.width.top > 0 && border_style_draws(arg.styles.top) && !colors.top.is_transparent(),
                arg.width.right > 0 && border_style_draws(arg.styles.right) && !colors.right.is_transparent(),
                arg.width.bottom > 0 && border_style_draws(arg.styles.bottom) && !colors.bottom.is_transparent(),
                arg.width.left > 0 && border_style_draws(arg.styles.left) && !colors.left.is_transparent()};
            visit_outline(outline, sides, m_cols, m_rows, arg.styles, [&](int c, int r, const char* glyph, OutlineSide side, OutlineSide other) {
                if (!inside_clip(c, r)) return;
                const auto color_of = [&](OutlineSide s) {
                    switch (s) {
                        case OutlineSide::Right: return colors.right;
                        case OutlineSide::Bottom: return colors.bottom;
                        case OutlineSide::Left: return colors.left;
                        default: return colors.top;
                    }
                };
                const auto style_of = [&](OutlineSide s) {
                    switch (s) {
                        case OutlineSide::Right: return arg.styles.right;
                        case OutlineSide::Bottom: return arg.styles.bottom;
                        case OutlineSide::Left: return arg.styles.left;
                        default: return arg.styles.top;
                    }
                };
                Color color = color_of(side);
                const BorderStyle style = style_of(side);
                // The tones the bitmap derives (Phase 512): halfway towards
                // black for the dark side, halfway towards white for the
                // light one, `dark_side` true for the top and left edges --
                // the sides `inset` makes dark. `groove`/`ridge` split the
                // band: the outer half of a dark-side edge is dark and its
                // inner half light (`groove`), `ridge` the exact inverse.
                const bool dark_side = side == OutlineSide::Top || side == OutlineSide::Left;
                const auto darken = [](Color base) {
                    return Color{static_cast<uint8_t>(base.r * 0.5f), static_cast<uint8_t>(base.g * 0.5f),
                                 static_cast<uint8_t>(base.b * 0.5f), base.a};
                };
                const auto lighten = [](Color base) {
                    return Color{static_cast<uint8_t>(base.r + (255 - base.r) * 0.5f),
                                 static_cast<uint8_t>(base.g + (255 - base.g) * 0.5f),
                                 static_cast<uint8_t>(base.b + (255 - base.b) * 0.5f), base.a};
                };
                auto& cell = m_grid[static_cast<size_t>(r) * m_cols + c];
                // The glyphs this renderer writes are single-column, so the
                // outline needs no width table.
                cell.cluster.assign(glyph);
                uint32_t cp = 0;
                decode_cluster_codepoint(glyph, 0, cp);
                cell.codepoint = cp != 0 ? cp : static_cast<unsigned char>('+');
                cell.width = 1;
                if (side != other) {
                    // A corner. The bitmap divides it by the diagonal between
                    // the two edges (Phase 597's miter join) and hands each
                    // half the tone of the edge that continues there; the
                    // glyph above says which half the foreground paints.
                    if (style == BorderStyle::Groove || style == BorderStyle::Ridge) {
                        // The owning edge's outer/inner pair along the
                        // diagonal -- outer tone in the background, inner
                        // tone in the painted, interior-facing half. (The
                        // bitmap's halves each carry their own two-tone band,
                        // four tones; one cell holds two, and the owning
                        // edge's pair is the one it shows.)
                        const bool outer_dark = (style == BorderStyle::Groove) == dark_side;
                        cell.bg = over_opaque(outer_dark ? darken(color) : lighten(color), cell.bg);
                        cell.fg = over_opaque(outer_dark ? lighten(color) : darken(color), cell.bg);
                    } else if (style == BorderStyle::Inset || style == BorderStyle::Outset) {
                        // Each half takes the tone of the edge that continues
                        // into it: the foreground paints the horizontal
                        // edge's half. A vertical edge of the same family is
                        // tinted as its own side dictates; any other style's
                        // band shows its own colour there. When both halves
                        // would take the same tone the glyph is the box
                        // glyph, which is foreground-only ink: the background
                        // stays as the page left it.
                        const BorderStyle v_style = style_of(other);
                        const bool v_dark = (v_style == BorderStyle::Inset) == (other == OutlineSide::Left);
                        const bool uniform = (v_style == BorderStyle::Inset || v_style == BorderStyle::Outset) &&
                                             ((style == BorderStyle::Inset) == dark_side) == v_dark;
                        const Color h_tone = (style == BorderStyle::Inset) == dark_side ? darken(color) : lighten(color);
                        if (!uniform) {
                            const Color v_color = color_of(other);
                            const Color v_tone = (v_style == BorderStyle::Inset || v_style == BorderStyle::Outset)
                                                     ? (v_dark ? darken(v_color) : lighten(v_color))
                                                     : v_color;
                            cell.bg = over_opaque(v_tone, cell.bg);
                        }
                        cell.fg = over_opaque(h_tone, cell.bg);
                    } else {
                        cell.fg = over_opaque(color, cell.bg);
                    }
                    return;
                }
                if (style == BorderStyle::Groove || style == BorderStyle::Ridge) {
                    // One cell carries both tones: the half block paints its
                    // own half in the inner tone as the foreground, and the
                    // background colour is left showing the outer half. The
                    // glyph was chosen by edge above, so the outer tone falls
                    // on the half that faces out of the box. The foreground
                    // is composited over the background it sits on, as the
                    // bitmap composites the inner half over the outer one.
                    const bool outer_dark = (style == BorderStyle::Groove) == dark_side;
                    const Color outer = outer_dark ? darken(color) : lighten(color);
                    const Color inner = outer_dark ? lighten(color) : darken(color);
                    cell.bg = over_opaque(outer, cell.bg);
                    cell.fg = over_opaque(inner, cell.bg);
                } else if (style == BorderStyle::Inset || style == BorderStyle::Outset) {
                    // The whole edge is tinted, as the bitmap tints it: `inset`
                    // makes the top and left dark (and bottom/right light),
                    // `outset` the reverse; the heavy line keeps its weight.
                    const bool tone_dark = (style == BorderStyle::Inset) == dark_side;
                    cell.fg = over_opaque(tone_dark ? darken(color) : lighten(color), cell.bg);
                } else {
                    cell.fg = over_opaque(color, cell.bg);
                }
            });
        } else if constexpr (std::is_same_v<T, DrawTextCommand>) {
            if (m_cols <= 0 || m_rows <= 0 || m_cell_w <= 0 || m_cell_h <= 0 ||
                !std::isfinite(m_cell_w) || !std::isfinite(m_cell_h) ||
                !std::isfinite(m_scroll_x) || !std::isfinite(m_scroll_y) ||
                !finite_transform(current_transform()) || arg.color.is_transparent()) return;
            const Point tp = current_transform().map_point(arg.position);
            if (!std::isfinite(tp.x) || !std::isfinite(tp.y)) return;
            const double col0 = std::floor((static_cast<double>(tp.x) - m_scroll_x) / m_cell_w);
            const double row0 = std::floor((static_cast<double>(tp.y) - m_scroll_y) / m_cell_h);
            if (row0 < 0 || row0 >= m_rows || col0 >= m_cols ||
                col0 + static_cast<double>(arg.text.size()) <= 0) return;
            const int row = static_cast<int>(row0);
            // The text is a UTF-8 string and a cell is a character, so the walk
            // is over clusters, not bytes (Phase 241). `col` starts at the
            // device column the text begins at, which may be left of the
            // viewport; clusters before it are still measured, so the ones that
            // are visible land in the column the layout gave them.
            int col = static_cast<int>(col0);
            size_t at = 0;
            size_t regional_indicator_run = 0;
            while (at < arg.text.size()) {
                uint32_t first = 0;
                const size_t lead = decode_cluster_codepoint(arg.text, at, first);
                // A control character is not text a terminal may be given: C0,
                // DEL and C1 can act as commands, and U+2028/U+2029 split the
                // grid a row at a time. Every one of them becomes U+FFFD, which
                // prints as a replacement glyph and commands nothing. This is
                // the rule the old byte-at-a-time version enforced by keeping
                // only `0x20..0x7e`; it is still enforced, one character at a
                // time instead of one byte (Phase 241).
                if (is_forbidden_in_terminal(first)) first = 0xFFFD;
                if (terminal_is_regional_indicator(first)) ++regional_indicator_run;
                else regional_indicator_run = 0;
                uint32_t previous = first;
                std::string cluster = utf8_encode(first);
                at += lead;
                // Everything that joins this character joins its cell, by the
                // full UAX #29 Grapheme_Cluster_Break classes (Phase 628). GB12
                // and GB13 pair regional indicators according to the parity of
                // their uninterrupted run: RI RI / RI RI, never one unlimited
                // cluster. The run survives a boundary between pairs so the
                // third and fourth indicators pair with each other.
                // Whether `previous` is a zero-width joiner glued to a
                // preceding ExtPict: the state GB10 needs, tracked here
                // because the decision needs the character before the joiner.
                // A cluster's first character is never one.
                bool previous_is_glued_zwj = false;
                while (at < arg.text.size()) {
                    uint32_t next = 0;
                    const size_t size = decode_cluster_codepoint(arg.text, at, next);
                    if (is_forbidden_in_terminal(next)) break;  // a control byte ends the cluster
                    const bool regional_pair = terminal_is_regional_indicator(previous) &&
                        terminal_is_regional_indicator(next) && (regional_indicator_run % 2 == 1);
                    if (!regional_pair && !extends_cluster(previous, next, previous_is_glued_zwj)) break;
                    cluster.append(utf8_encode(next));
                    if (next == 0x200D) previous_is_glued_zwj = zwj_follows_extpict(previous);
                    else previous_is_glued_zwj = false;
                    if (terminal_is_regional_indicator(next)) ++regional_indicator_run;
                    else regional_indicator_run = 0;
                    previous = next;
                    at += size;
                }
                const int width = cluster_width(cluster, m_ambiguous_wide);
                // A character is drawn whole or not at all. A two-column
                // character that starts in the last column has nowhere for its
                // second half, and writing it there would push the rest of the
                // row one column right (Phase 241).
                if (col >= 0 && col + std::max(1, width) <= m_cols) {
                    if (inside_clip(col, row)) {
                        place_cluster(col, row, cluster, over_opaque(arg.color,
                                      m_grid[static_cast<size_t>(row) * m_cols + col].bg),
                                      arg.font_weight >= 700);
                    }
                }
                col += std::max(1, width);
            }
        } else if constexpr (std::is_same_v<T, DrawImageCommand>) {
            if (arg.image && arg.image->is_valid()) {
                Rect tr = current_transform().map_rect(arg.rect);
                CellRange cells;
                if (!intersecting_cells(tr, m_scroll_x, m_scroll_y, m_cols, m_rows,
                                        m_cell_w, m_cell_h, cells)) return;
                for (int r = cells.first_row; r <= cells.last_row; ++r) {
                    for (int c = cells.first_col; c <= cells.last_col; ++c) {
                        if (!inside_clip(c, r)) continue;
                        // Sample in the image's own coordinates, not relative
                        // to the clamped first cell. That matters when a frame
                        // has been partially scrolled out of the viewport.
                        const float u = std::clamp((c * m_cell_w + m_scroll_x - tr.x) / tr.width, 0.0f, 1.0f);
                        const float v = std::clamp((r * m_cell_h + m_scroll_y - tr.y) / tr.height, 0.0f, 1.0f);
                        int sx = std::min(static_cast<int>(u * arg.image->width), arg.image->width - 1);
                        int sy = std::min(static_cast<int>(v * arg.image->height), arg.image->height - 1);
                        Color pixel = arg.image->get_pixel_color(sx, sy);
                        if (pixel.a == 0) continue;
                        auto& cell = m_grid[r * m_cols + c];
                        cell.bg = over_opaque(pixel, cell.bg);
                        cell.cluster = " ";
                        cell.codepoint = ' ';
                        cell.width = 1;
                    }
                }
            }
        }
    }, cmd);
}

void TerminalRenderer::draw_focus_ring(const Rect& rect, Color color) {
    CellOutline outline;
    if (color.is_transparent() ||
        !intersecting_outline(rect, m_scroll_x, m_scroll_y, m_cols, m_rows,
                              m_cell_w, m_cell_h, outline)) return;
    visit_outline(outline, {true, true, true, true}, m_cols, m_rows,
                  EdgeStyles(BorderStyle::Solid),
                  [&](int c, int r, const char*, OutlineSide, OutlineSide) {
        if (!inside_clip(c, r)) return;
        auto& cell = m_grid[static_cast<size_t>(r) * m_cols + c];
        cell.fg = over_opaque(color, cell.bg);
        cell.bold = true;
    });
}

int TerminalRenderer::cluster_width(const std::string& cluster, bool ambiguous_wide) {
    if (cluster.empty()) return 1;
    uint32_t base = 0;
    size_t at = decode_cluster_codepoint(cluster, 0, base);
    // Regional indicators are narrow in isolation, but GB12/GB13 turn a pair
    // into a flag emoji and terminals give that completed grapheme two columns.
    // The parser only puts two adjacent RIs in one cluster; checking the pair
    // here also makes the public width rule answer independently of the parser.
    if (terminal_is_regional_indicator(base) && at < cluster.size()) {
        uint32_t second = 0;
        decode_cluster_codepoint(cluster, at, second);
        if (terminal_is_regional_indicator(second)) return 2;
    }
    // A cluster whose first code point is a mark takes no columns of its own;
    // one that starts with a joiner is malformed and still draws something.
    if (base == 0x200D) return 0;
    return terminal_width_of(base, ambiguous_wide);
}

int TerminalRenderer::place_cluster(int col, int row, const std::string& cluster, Color fg, bool bold) {
    if (col < 0 || col >= m_cols || row < 0 || row >= m_rows) return col + 1;
    uint32_t base = 0;
    decode_cluster_codepoint(cluster, 0, base);
    const int width = cluster_width(cluster, m_ambiguous_wide);
    auto& cell = m_grid[static_cast<size_t>(row) * m_cols + col];
    // A mark with nothing to sit on still has to draw something, or the column
    // would be silently blank; it is narrow, and it is its own cell.
    cell.cluster = (width == 0 && col == 0) ? cluster : (width == 0 ? std::string() : cluster);
    if (width == 0) {
        // Joined to the cell on its left: no character of its own, but it still
        // takes the background of the run it was written in.
        cell.fg = fg;
        cell.bold = bold;
        return col;
    }
    cell.codepoint = base;
    cell.width = width;
    cell.fg = fg;
    cell.bold = bold;
    // The second half of a wide character is a cell of its own that draws
    // nothing: a terminal that is told "this character is two columns" advances
    // twice, and the grid has to agree with that or the row shifts.
    if (width == 2 && col + 1 < m_cols) {
        auto& next = m_grid[static_cast<size_t>(row) * m_cols + col + 1];
        // The second half draws nothing of its own — the terminal moved the
        // cursor to here when it drew the wide character — but it is a cell in
        // the stream all the same, so it is written as one space in the same
        // colours. Without it the row would end one column short.
        next.cluster = " ";
        next.codepoint = ' ';
        next.width = 2;
        next.continuation = true;
        next.fg = fg;
        next.bold = bold;
    }
    return col + width;
}

void TerminalRenderer::render(const DisplayList& display_list, std::ostream& os) {
    execute(display_list);

    // Render ANSI grid
    for (int r = 0; r < m_rows; ++r) {
        for (int c = 0; c < m_cols; ++c) {
            const auto& cell = m_grid[r * m_cols + c];
            // The second column of a wide character is not written at all: the
            // terminal moved two columns when it drew that character, and it
            // paints both columns with the background it was given, so a cell
            // here would add a third. It stays in the grid because the columns
            // of a row are indexed, not counted (Phase 241).
            if (cell.continuation) continue;
            // Set ANSI colors
            os << "\033[38;2;" << (int)cell.fg.r << ";" << (int)cell.fg.g << ";" << (int)cell.fg.b << "m";
            os << "\033[48;2;" << (int)cell.bg.r << ";" << (int)cell.bg.g << ";" << (int)cell.bg.b << "m";
            if (cell.bold) os << "\033[1m";
            os << (cell.cluster.empty() ? std::string(" ") : cell.cluster);
            if (cell.bold) os << "\033[22m";
        }
        // Reset and newline
        os << "\033[0m\n";
    }
    os << "\033[0m" << std::flush;
}

void TerminalRenderer::execute(const DisplayList& display_list) {
    m_opacity_skip_stack.clear();
    m_skip_depth = 0;
    for (const auto& cmd : display_list.commands()) {
        execute_command(cmd);
    }
}

std::string TerminalRenderer::to_ansi_string() {
    std::ostringstream ss;
    for (int r = 0; r < m_rows; ++r) {
        for (int c = 0; c < m_cols; ++c) {
            const auto& cell = m_grid[r * m_cols + c];
            if (cell.continuation) continue;
            ss << "\033[38;2;" << (int)cell.fg.r << ";" << (int)cell.fg.g << ";" << (int)cell.fg.b << "m";
            ss << "\033[48;2;" << (int)cell.bg.r << ";" << (int)cell.bg.g << ";" << (int)cell.bg.b << "m";
            if (cell.bold) ss << "\033[1m";
            ss << (cell.cluster.empty() ? std::string(" ") : cell.cluster);
            if (cell.bold) ss << "\033[22m";
        }
        ss << "\033[0m\n";
    }
    ss << "\033[0m";
    return ss.str();
}

std::string TerminalRenderer::to_ansi_string(const DisplayList& display_list) {
    execute(display_list);
    return to_ansi_string();
}

} // namespace litebird
