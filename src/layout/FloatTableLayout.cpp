#include "litebird/layout/LayoutBox.hpp"
#include "litebird/common/StackLimit.hpp"
#include "litebird/dom/TableLegacyHints.hpp"
#include "litebird/render/FontRenderer.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <string_view>

namespace litebird {

namespace {

struct WordWidthSummary {
    float first{0.0f};
    float last{0.0f};
    float widest{0.0f};
    bool starts_with_space{false};
    bool ends_with_space{false};
    bool one_word{false};
};

/// Widths of the unbreakable words in a text box, using the same font and
/// shaping options as max_content_width: bytes are not glyphs, and even ASCII
/// glyphs in the same face need not have the same advance.
WordWidthSummary summarize_words(const std::string& text, const ComputedStyle& style) {
    WordWidthSummary summary;
    summary.starts_with_space = !text.empty() && std::isspace(static_cast<unsigned char>(text.front()));
    summary.ends_with_space = !text.empty() && std::isspace(static_cast<unsigned char>(text.back()));
    std::size_t word_count = 0;
    uint32_t active_strong_script = 0u;
    FontRenderer& font = FontRenderer::instance();
    auto measure_word = [&](std::string_view word) {
        if (word.empty()) return;
        const auto [first_s, last_s] = FontRenderer::strong_script_endpoints(word);
        const uint32_t ctx = active_strong_script != 0u
            ? active_strong_script
            : (first_s != 0u ? 0u : FontRenderer::kDfltScriptTag);
        const float width = font.measure_text(
            word, style.font_size, style.font_weight, style.font_family,
            style.font_style != FontStyle::Normal, style.kerning_enabled(),
            style.font_width_class(), true, false, style.ligature_flags(), ctx,
            /*script_context_danda=*/0u,
            style.letter_spacing_px, style.word_spacing_px, style.caps_flags(),
            style.lang);
        if (word_count == 0) summary.first = width;
        summary.last = width;
        summary.widest = std::max(summary.widest, width);
        ++word_count;
        if (last_s != 0u) active_strong_script = last_s;
    };
    std::size_t start = 0;
    const bool wraps = style.white_space != WhiteSpace::Nowrap && style.white_space != WhiteSpace::Pre;
    const bool break_all = wraps && (style.word_break_all || style.overflow_wrap_anywhere);
    for (std::size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f') {
            measure_word(std::string_view(text).substr(start, i - start));
            start = i + 1;
        } else if (break_all && i > start && (c & 0xc0u) != 0x80u) {
            // A UTF-8 code point boundary, not a byte boundary. Grapheme
            // clusters and full Unicode line breaking are still unimplemented.
            measure_word(std::string_view(text).substr(start, i - start));
            start = i;
        } else if (!break_all && wraps && c == '-' && i > start && i + 1 < text.size() &&
                   std::isalnum(static_cast<unsigned char>(text[i - 1])) &&
                   std::isalnum(static_cast<unsigned char>(text[i + 1]))) {
            // The hyphen is retained at the end of the preceding fragment.
            measure_word(std::string_view(text).substr(start, i + 1 - start));
            start = i + 1;
        }
    }
    measure_word(std::string_view(text).substr(start));
    summary.one_word = word_count == 1;
    return summary;
}

float longest_word_width(const std::string& text, const ComputedStyle& style) {
    return summarize_words(text, style).widest;
}

float scaled_border(float value, float scale) {
    return value * scale;
}

// At the default CSS pixel scale Chromium resolves a positive border width
// to whole pixels, with a minimum of one, before collapsing and halving it.
float collapsed_border_width(float value) {
    return value > 0.0f ? std::max(1.0f, std::floor(value)) : 0.0f;
}

/// A width the intrinsic sizes can read as a length. A percentage is not one:
/// CSS Intrinsic and Extrinsic Sizing 3 §4.1 has a percentage width treated as
/// `auto` while a min-content or max-content size is computed, because the
/// containing block it is a share of is not known yet. `resolve_percentages`
/// has already turned the percentage into pixels against the width the box
/// was last laid out in, so `width_percent` is what still says where the
/// number came from. Chromium 158 gives a flex item holding `<div style="
/// width:100%">x</div>host` a max-content width of 38.53px (the word), where
/// the resolved 300px made the item 300px wide.
bool definite_width(const ComputedStyle& style) {
    return style.width >= 0.0f && style.width_percent == kNoPercent;
}

/// `white-space: nowrap` and `pre` give a text run no opportunity at its
/// spaces (CSS Text 3 §3, the `white-space` table): its min-content width is
/// the line's, where a wrapping value's is the widest word. `pre-wrap`,
/// `pre-line` and `break-spaces` wrap, so they keep the word.
bool wraps_at_spaces(const ComputedStyle& style) {
    return style.white_space != WhiteSpace::Nowrap && style.white_space != WhiteSpace::Pre;
}

/// Reads the *style* rather than the laid-out dimensions: the table algorithm
/// needs cell spacing before the cells have been laid out, and in a collapsed
/// table each cell only owns half of a shared border.
float horizontal_spacing(const LayoutBox& box) {
    const float scale = box.border_scale;
    const ComputedStyle& bs = *box.style;
    const EdgeSizes edges = box.border_override
                                ? *box.border_override
                                : used_border(bs.border_width, bs.border_style);
    return scaled_border(edges.left, scale) +
           scaled_border(edges.right, scale) +
           bs.padding.left + bs.padding.right;
}

float vertical_spacing(const LayoutBox& box) {
    const float scale = box.border_scale;
    const ComputedStyle& bs = *box.style;
    const EdgeSizes edges = box.border_override
                                ? *box.border_override
                                : used_border(bs.border_width, bs.border_style);
    return scaled_border(edges.top, scale) +
           scaled_border(edges.bottom, scale) +
           bs.padding.top + bs.padding.bottom;
}

} // namespace

// ---------------------------------------------------------------------------
// Float context
// ---------------------------------------------------------------------------

/// A cell placed on the occupancy grid: which row/column band it covers.
struct PlacedCell {
    std::shared_ptr<LayoutBox> box;
    std::size_t row{0};
    std::size_t col{0};
    std::size_t rowspan{1};
    std::size_t colspan{1};
};

/// A row group and the half-open row range it covers in the flattened grid.
struct RowGroupSpan {
    std::shared_ptr<LayoutBox> box;
    std::size_t first_row{0};
    std::size_t last_row{0};
};

/// CSS 2.1 17.6.2.1 conflict resolution for shared cell, row, row-group,
/// column, column-group and table edges. Hidden wins over every non-hidden
/// candidate; otherwise width wins first, then style, then origin — cell over
/// row over row-group over column over column-group over table — and a tie
/// between equal origins goes to whichever candidate comes first in tree
/// order. The winner's width, colour and style are handed to touching cells.
/// Internal shared edges paint one half from each cell; on an outer side the
/// edge cell paints the whole border centred on the grid line, and the table
/// box reserves the matching outside half without painting it.
///
/// One resolved border segment as a ready-to-paint band: the winner on one
/// segment of one grid line, centred on the line. Chromium paints every
/// collapsed border this way — a line band per segment, the cells painting no
/// borders of their own — so a corner pixel belongs to whichever of the two
/// crossing bands has the higher origin, which the layout gets by sorting the
/// bands on `origin` before handing them to PaintCommand.
struct ResolvedBand {
    bool vertical{false};      // a column boundary, not a row boundary
    std::size_t line{0};       // row boundary index, or column boundary index
    std::size_t segment{0};    // grid column (h) or grid row (v) this covers
    int origin{-1};            // the winner's origin, for joint comparisons
    float width{0.0f};
    Color color{Color::black()};
    BorderStyle style{BorderStyle::None};
    // The winning source's order within its origin, for the joint tie-break
    // Chromium's TableBorders box_order makes: cells first in tree order,
    // then rows, row groups, columns, column groups and the table.
    std::size_t box_index{0};
};

struct ResolvedBorders {
    std::vector<EdgeSizes> widths;
    std::vector<EdgeColors> colors;
    std::vector<EdgeStyles> styles;
    EdgeSizes outer_widths{};
    std::array<bool, 4> outer_edges_resolved{};
    std::vector<ResolvedBand> bands;
};

/// A `<col>` or `<colgroup>` and the source-order column range it covers.
struct ColumnSpan {
    std::shared_ptr<LayoutBox> box;
    std::size_t first_col{0};
    std::size_t span{1};
};

// The origin ranks of CSS 2.1 §17.6.2.1, extended to columns: a cell beats a
// row, a row a row-group, a row-group a column, a column a column-group, and
// every one of them the table. Equal ranks fall back to tree order.
constexpr int kOriginTable = -1;
constexpr int kOriginColGroup = 0;
constexpr int kOriginColumn = 1;
constexpr int kOriginRowGroup = 2;
constexpr int kOriginRow = 3;
constexpr int kOriginCell = 4;

ResolvedBorders resolve_collapsed_borders(const ComputedStyle& table_style,
                                          const std::vector<PlacedCell>& placed,
                                          const std::vector<std::shared_ptr<LayoutBox>>& row_boxes,
                                          const std::vector<RowGroupSpan>& row_groups,
                                          const std::vector<ColumnSpan>& cols,
                                          const std::vector<ColumnSpan>& col_groups,
                                          std::size_t row_count,
                                          std::size_t column_count) {
    const std::size_t n = placed.size();
    const bool rtl = table_style.direction == Direction::Rtl;
    auto style_priority = [](BorderStyle style) {
        switch (style) {
            case BorderStyle::Double: return 8;
            case BorderStyle::Solid: return 7;
            case BorderStyle::Dashed: return 6;
            case BorderStyle::Dotted: return 5;
            case BorderStyle::Ridge: return 4;
            case BorderStyle::Outset: return 3;
            case BorderStyle::Groove: return 2;
            case BorderStyle::Inset: return 1;
            case BorderStyle::Hidden: return 9;
            case BorderStyle::None: return 0;
        }
        return 0;
    };
    auto style_ref = [](EdgeStyles& edges, int side) -> BorderStyle& {
        return (side == 0) ? edges.top
             : (side == 1) ? edges.right
             : (side == 2) ? edges.bottom
                           : edges.left;
    };
    auto candidate_wins = [&](float width, BorderStyle style, int origin,
                              float current_width, BorderStyle current_style,
                              int current_origin) {
        // CSS 2.1 §17.6.2.1: a hidden border suppresses every conflicting
        // border before width, style, or origin can decide between the rest.
        if (style == BorderStyle::Hidden && current_style != BorderStyle::Hidden) return true;
        if (style != BorderStyle::Hidden && current_style == BorderStyle::Hidden) return false;
        width = collapsed_border_width(width);
        current_width = collapsed_border_width(current_width);
        if (width != current_width) return width > current_width;
        if (style_priority(style) != style_priority(current_style)) {
            return style_priority(style) > style_priority(current_style);
        }
        return origin >= current_origin;
    };
    // Choosing between the candidates on one segment: the same comparison,
    // except an equal origin keeps the candidate found first. Chromium 158
    // paints the first of two equal cell borders (p6) and the first of two
    // equal row borders (p8), where `>=` handed the segment to the later one.
    auto beats = [&](float width, BorderStyle style, int origin,
                     float current_width, BorderStyle current_style,
                     int current_origin) {
        if (style == BorderStyle::Hidden && current_style != BorderStyle::Hidden) return true;
        if (style != BorderStyle::Hidden && current_style == BorderStyle::Hidden) return false;
        width = collapsed_border_width(width);
        current_width = collapsed_border_width(current_width);
        if (width != current_width) return width > current_width;
        if (style_priority(style) != style_priority(current_style)) {
            return style_priority(style) > style_priority(current_style);
        }
        return origin > current_origin;
    };


    std::vector<EdgeSizes> used;
    std::vector<EdgeColors> used_colors;
    std::vector<EdgeStyles> used_styles;
    used.reserve(n);
    used_colors.reserve(n);
    used_styles.reserve(n);
    for (const auto& entry : placed) {
        const EdgeSizes border = used_border(entry.box->style->border_width, entry.box->style->border_style);
        used.emplace_back(collapsed_border_width(border.top), collapsed_border_width(border.right),
                          collapsed_border_width(border.bottom), collapsed_border_width(border.left));
        used_colors.push_back(entry.box->style->border_color);
        used_styles.push_back(entry.box->style->border_style);
    }

    auto relax = [&](std::size_t index, int side, float width, const Color& color,
                     BorderStyle style) {
        float& edge = (side == 0) ? used[index].top
                    : (side == 1) ? used[index].right
                    : (side == 2) ? used[index].bottom
                                  : used[index].left;
        BorderStyle& edge_style = style_ref(used_styles[index], side);
        if (candidate_wins(width, style, 2, edge, edge_style, 2)) {
            edge = collapsed_border_width(width);
            edge_style = style;
            Color& colored = (side == 0) ? used_colors[index].top
                           : (side == 1) ? used_colors[index].right
                           : (side == 2) ? used_colors[index].bottom
                                         : used_colors[index].left;
            colored = color;
        }
    };

    // Every resolved segment becomes a band; PaintCommand draws them in
    // origin order after the table's own chrome and before the cells.
    std::vector<ResolvedBand> bands;
    auto band_draws = [](BorderStyle style, float width) {
        return style != BorderStyle::None && style != BorderStyle::Hidden &&
               collapsed_border_width(width) > 0.0f;
    };

    // Vertical boundaries between column b - 1 and b, one segment per row band.
    for (std::size_t b = 1; b < column_count; ++b) {
        for (std::size_t r = 0; r < row_count; ++r) {
            float winner = 0.0f;
            Color winner_color = Color::black();
            BorderStyle winning_style = BorderStyle::None;
            int winning_origin = -1;
            std::size_t winner_index = 0;
            std::vector<std::pair<std::size_t, int>> members;
            for (std::size_t i = 0; i < n; ++i) {
                const auto& entry = placed[i];
                if (r < entry.row || r >= entry.row + entry.rowspan) continue;
                float width = -1.0f;
                Color color = Color::black();
                BorderStyle style = BorderStyle::None;
                if (entry.col + entry.colspan == b) {
                    const int side = rtl ? 3 : 1;
                    width = rtl ? entry.box->style->border_width.left
                                : entry.box->style->border_width.right;
                    color = rtl ? entry.box->style->border_color.left
                                : entry.box->style->border_color.right;
                    style = rtl ? entry.box->style->border_style.left
                                : entry.box->style->border_style.right;
                    members.emplace_back(i, side);
                } else if (entry.col == b) {
                    const int side = rtl ? 1 : 3;
                    width = rtl ? entry.box->style->border_width.right
                                : entry.box->style->border_width.left;
                    color = rtl ? entry.box->style->border_color.right
                                : entry.box->style->border_color.left;
                    style = rtl ? entry.box->style->border_style.right
                                : entry.box->style->border_style.left;
                    members.emplace_back(i, side);
                } else {
                    continue;
                }
                if (beats(width, style, kOriginCell, winner, winning_style, winning_origin)) {
                    winner = width;
                    winner_color = color;
                    winning_style = style;
                    winning_origin = kOriginCell;
                    winner_index = i;
                }
            }
            // A column's own edge on this boundary participates below the
            // cells (p3/p5/p11/p14: the col's border is the full-height band
            // Chromium paints where no cell edge covers the line, and the
            // winner's colour the cells take over their own halves). A
            // column-group ranks under its columns.
            const auto consider_span_edge = [&](const std::vector<ColumnSpan>& spans,
                                               int origin) {
                for (std::size_t si = 0; si < spans.size(); ++si) {
                    const auto& span = spans[si];
                    if (!span.box) continue;
                    const ComputedStyle& cs = *span.box->style;
                    if (span.first_col + span.span == b) {
                        const float width = rtl ? cs.border_width.left
                                                : cs.border_width.right;
                        const BorderStyle st = rtl ? cs.border_style.left
                                                   : cs.border_style.right;
                        if (beats(width, st, origin, winner, winning_style, winning_origin)) {
                            winner = width;
                            winner_color = rtl ? cs.border_color.left
                                               : cs.border_color.right;
                            winning_style = st;
                            winning_origin = origin;
                            winner_index = si;
                        }
                    }
                    if (span.first_col == b) {
                        const float width = rtl ? cs.border_width.right
                                                : cs.border_width.left;
                        const BorderStyle st = rtl ? cs.border_style.right
                                                   : cs.border_style.left;
                        if (beats(width, st, origin, winner, winning_style, winning_origin)) {
                            winner = width;
                            winner_color = rtl ? cs.border_color.right
                                               : cs.border_color.left;
                            winning_style = st;
                            winning_origin = origin;
                            winner_index = si;
                        }
                    }
                }
            };
            consider_span_edge(cols, kOriginColumn);
            consider_span_edge(col_groups, kOriginColGroup);
            for (const auto& [i, side] : members) relax(i, side, winner, winner_color, winning_style);
            if (band_draws(winning_style, winner)) {
                bands.push_back(ResolvedBand{true, b, r, winning_origin,
                                                                                          collapsed_border_width(winner),
                                             winner_color, winning_style,
                                             winner_index});
            }
        }
    }

    // Horizontal boundaries between row b - 1 and b, one segment per column band.
    for (std::size_t b = 1; b < row_count; ++b) {
        for (std::size_t c = 0; c < column_count; ++c) {
            float winner = 0.0f;
            Color winner_color = Color::black();
            BorderStyle winning_style = BorderStyle::None;
            int winning_origin = -1;
            std::size_t winner_index = 0;
            std::vector<std::pair<std::size_t, int>> members;
            for (std::size_t i = 0; i < n; ++i) {
                const auto& entry = placed[i];
                if (c < entry.col || c >= entry.col + entry.colspan) continue;
                float width = -1.0f;
                Color color = Color::black();
                BorderStyle style = BorderStyle::None;
                if (entry.row + entry.rowspan == b) {
                    width = entry.box->style->border_width.bottom;
                    color = entry.box->style->border_color.bottom;
                    style = entry.box->style->border_style.bottom;
                    members.emplace_back(i, 2);
                } else if (entry.row == b) {
                    width = entry.box->style->border_width.top;
                    color = entry.box->style->border_color.top;
                    style = entry.box->style->border_style.top;
                    members.emplace_back(i, 0);
                } else {
                    continue;
                }
                if (beats(width, style, kOriginCell, winner, winning_style, winning_origin)) {
                    winner = width;
                    winner_color = color;
                    winning_style = style;
                    winning_origin = kOriginCell;
                    winner_index = i;
                }
            }
            const auto consider_box_edge = [&](const std::shared_ptr<LayoutBox>& box,
                                               int side, int origin,
                                               std::size_t index) {
                if (!box) return;
                const auto& border = box->style->border_width;
                const float width = side == 2 ? border.bottom : border.top;
                const BorderStyle style = side == 2
                    ? box->style->border_style.bottom : box->style->border_style.top;
                if (beats(width, style, origin, winner, winning_style, winning_origin)) {
                    winner = width;
                    winner_color = side == 2 ? box->style->border_color.bottom
                                             : box->style->border_color.top;
                    winning_style = style;
                    winning_origin = origin;
                    winner_index = index;
                }
            };
            // A row's bottom/top edge participates below the cell origin. A
            // row-group contributes only at the top or bottom of its span and
            // ranks below both cells and rows. Container edges are suppressed
            // after resolution, so only touching cell edges paint the winner.
            if (b - 1 < row_boxes.size()) {
                consider_box_edge(row_boxes[b - 1], 2, kOriginRow, b - 1);
            }
            if (b < row_boxes.size()) {
                consider_box_edge(row_boxes[b], 0, kOriginRow, b);
            }
            for (std::size_t gi = 0; gi < row_groups.size(); ++gi) {
                const auto& group = row_groups[gi];
                if (group.first_row < group.last_row && group.first_row == b) {
                    consider_box_edge(group.box, 0, kOriginRowGroup, gi);
                }
                if (group.first_row < group.last_row && group.last_row == b) {
                    consider_box_edge(group.box, 2, kOriginRowGroup, gi);
                }
            }
            for (const auto& [i, side] : members) relax(i, side, winner, winner_color, winning_style);
            if (band_draws(winning_style, winner)) {
                bands.push_back(ResolvedBand{false, b, c, winning_origin,
                                                                                          collapsed_border_width(winner),
                                             winner_color, winning_style,
                                             winner_index});
            }
        }
    }

    // A table border participates on every segment of the perimeter, alongside
    // the cells, the rows, the row-groups, the columns at the vertical sides
    // and the column-groups. There is no coverage gate: an uncovered segment
    // resolves to whatever candidate stands there — usually the table itself —
    // and the container bands painted below carry it across. Chromium paints
    // the table's band over the empty column (p5), not a gap where no cell
    // touches the side.
    auto edge_width = [](const EdgeSizes& edges, int side) {
        return (side == 0) ? edges.top
             : (side == 1) ? edges.right
             : (side == 2) ? edges.bottom
                           : edges.left;
    };
    auto edge_style = [](const EdgeStyles& edges, int side) {
        return (side == 0) ? edges.top
             : (side == 1) ? edges.right
             : (side == 2) ? edges.bottom
                           : edges.left;
    };
    auto edge_color = [](const EdgeColors& edges, int side) {
        return (side == 0) ? edges.top
             : (side == 1) ? edges.right
             : (side == 2) ? edges.bottom
                           : edges.left;
    };
    auto touches_perimeter = [&](const PlacedCell& entry, int side, std::size_t segment) {
        switch (side) {
            case 0: // top
                return entry.row == 0 && segment >= entry.col &&
                       segment < entry.col + entry.colspan;
            case 1: // right
                return (rtl ? entry.col == 0
                            : entry.col + entry.colspan == column_count) &&
                       segment >= entry.row && segment < entry.row + entry.rowspan;
            case 2: // bottom
                return entry.row + entry.rowspan == row_count &&
                       segment >= entry.col && segment < entry.col + entry.colspan;
            default: // left
                return (rtl ? entry.col + entry.colspan == column_count
                            : entry.col == 0) &&
                       segment >= entry.row && segment < entry.row + entry.rowspan;
        }
    };
    EdgeSizes outer_widths{};
    std::array<bool, 4> outer_edges_resolved{};
    for (int side = 0; side < 4; ++side) {
        const std::size_t segment_count =
            (side == 0 || side == 2) ? column_count : row_count;
        if (segment_count == 0) continue;
        outer_edges_resolved[side] = true;

        float max_width = 0.0f;
        for (std::size_t segment = 0; segment < segment_count; ++segment) {
            float winner = edge_width(table_style.border_width, side);
            Color winner_color = edge_color(table_style.border_color, side);
            BorderStyle winning_style = edge_style(table_style.border_style, side);
            int winning_origin = kOriginTable;
            std::size_t winner_index = 0;
            std::vector<std::pair<std::size_t, int>> members;
            for (std::size_t i = 0; i < n; ++i) {
                const auto& entry = placed[i];
                if (!touches_perimeter(entry, side, segment)) continue;
                const auto& style = *entry.box->style;
                const float width = edge_width(style.border_width, side);
                const BorderStyle candidate_style = edge_style(style.border_style, side);
                members.emplace_back(i, side);
                if (beats(width, candidate_style, kOriginCell, winner,
                          winning_style, winning_origin)) {
                    winner = width;
                    winner_color = edge_color(style.border_color, side);
                    winning_style = candidate_style;
                    winning_origin = kOriginCell;
                    winner_index = i;
                }
            }
            // Rows on the perimeter: the top line is row 0's top edge, the
            // bottom line the last row's bottom, and each vertical side every
            // row's own left/right edge for its segment (p4: the first row's
            // red top is the whole band; p16: a tr's red left over the
            // table's black).
            const auto consider_box_edge = [&](const std::shared_ptr<LayoutBox>& box,
                                               int edge_side, int origin,
                                               std::size_t index) {
                if (!box) return;
                const float width = edge_width(box->style->border_width, edge_side);
                const BorderStyle style = edge_style(box->style->border_style, edge_side);
                if (beats(width, style, origin, winner, winning_style, winning_origin)) {
                    winner = width;
                    winner_color = edge_color(box->style->border_color, edge_side);
                    winning_style = style;
                    winning_origin = origin;
                    winner_index = index;
                }
            };
            if (side == 0) {
                if (!row_boxes.empty()) {
                    consider_box_edge(row_boxes[0], 0, kOriginRow, 0);
                }
                for (std::size_t gi = 0; gi < row_groups.size(); ++gi) {
                    const auto& group = row_groups[gi];
                    if (group.first_row < group.last_row && group.first_row == 0) {
                        consider_box_edge(group.box, 0, kOriginRowGroup, gi);
                    }
                }
            } else if (side == 2) {
                if (row_count > 0 && row_count - 1 < row_boxes.size()) {
                    consider_box_edge(row_boxes[row_count - 1], 2, kOriginRow,
                                      row_count - 1);
                }
                for (std::size_t gi = 0; gi < row_groups.size(); ++gi) {
                    const auto& group = row_groups[gi];
                    if (group.first_row < group.last_row && group.last_row == row_count) {
                        consider_box_edge(group.box, 2, kOriginRowGroup, gi);
                    }
                }
            } else {
                const std::size_t r = segment;
                if (r < row_boxes.size()) {
                    consider_box_edge(row_boxes[r], side, kOriginRow, r);
                }
                for (std::size_t gi = 0; gi < row_groups.size(); ++gi) {
                    const auto& group = row_groups[gi];
                    if (group.first_row <= r && r < group.last_row) {
                        consider_box_edge(group.box, side, kOriginRowGroup, gi);
                    }
                }
                // The column standing on this physical line: its own border is
                // a full-height band that ranks under rows and row-groups.
                const auto consider_span = [&](const std::vector<ColumnSpan>& spans,
                                               int origin) {
                    for (std::size_t si = 0; si < spans.size(); ++si) {
                        const auto& span = spans[si];
                        if (!span.box) continue;
                        const bool on_line = (side == 3)
                            ? (rtl ? span.first_col + span.span == column_count
                                   : span.first_col == 0)
                            : (rtl ? span.first_col == 0
                                   : span.first_col + span.span == column_count);
                        if (!on_line) continue;
                        const ComputedStyle& cs = *span.box->style;
                        const float width = edge_width(cs.border_width, side);
                        const BorderStyle style = edge_style(cs.border_style, side);
                        if (beats(width, style, origin, winner, winning_style, winning_origin)) {
                            winner = width;
                            winner_color = edge_color(cs.border_color, side);
                            winning_style = style;
                            winning_origin = origin;
                            winner_index = si;
                        }
                    }
                };
                consider_span(cols, kOriginColumn);
                consider_span(col_groups, kOriginColGroup);
            }
            // `hidden` wins precedence but is not a painted border and does
            // not reserve an outer half. Other resolved widths keep their
            // existing collapsed-grid rounding.
            const float outer_width = winning_style == BorderStyle::Hidden
                ? 0.0f : collapsed_border_width(winner);
            max_width = std::max(max_width, outer_width);
            // Keep the established internal `border_override` contract, but
            // do not hand a hidden outer winner's declared width to the cell's
            // layout geometry. Its hidden paint style still suppresses paint.
            const float member_width = winning_style == BorderStyle::Hidden ? 0.0f : winner;
            for (const auto& [i, member_side] : members) {
                relax(i, member_side, member_width, winner_color, winning_style);
            }
            if (band_draws(winning_style, winner)) {
                if (side == 0 || side == 2) {
                    bands.push_back(ResolvedBand{false, side == 0 ? 0 : row_count,
                                                 segment, winning_origin,
                                                                                                  collapsed_border_width(winner),
                                                 winner_color, winning_style,
                                                 winner_index});
                } else {
                    // The physical left is source boundary 0 in LTR and
                    // column_count in RTL; the physical right is the other end.
                    const std::size_t line = (side == 3)
                        ? (rtl ? column_count : 0)
                        : (rtl ? 0 : column_count);
                    bands.push_back(ResolvedBand{true, line, segment, winning_origin,
                                                                                                  collapsed_border_width(winner),
                                                 winner_color, winning_style,
                                                 winner_index});
                }
            }
        }
        if (side == 0) outer_widths.top = max_width;
        else if (side == 1) outer_widths.right = max_width;
        else if (side == 2) outer_widths.bottom = max_width;
        else outer_widths.left = max_width;
    }

    // Paint order is the edge grid's own order, the order Chromium walks in
    // TablePainter::PaintCollapsedBorders: for each table row line, the
    // vertical edges in column order interleaved with the horizontal
    // segments on that line — a vertical edge paints after the segment to
    // its left and before the segment to its right. Which band keeps a
    // joint square is settled at the joint when the rectangles are cut
    // (the layout below): a band that wins its joint reaches over the
    // square, one that loses stops at its edge, and where both sides of a
    // tie cover it this order decides — the vertical band at an interior
    // crossing, the horizontal at the table's leading corner, and at the
    // trailing corner the vertical again, because there the grid puts it
    // last. That is the side/direction tie Phase 1407 measures.
    std::stable_sort(bands.begin(), bands.end(),
                     [](const ResolvedBand& a, const ResolvedBand& b) {
                         const auto key = [](const ResolvedBand& x) {
                             if (x.vertical) return std::make_pair(x.segment, 2 * x.line);
                             return std::make_pair(x.line, 2 * x.segment + 1);
                         };
                         return key(a) < key(b);
                     });

    return {used, used_colors, used_styles, outer_widths, outer_edges_resolved, bands};
}

bool LayoutBox::establishes_bfc() const {
    // CSS 2.1 9.4.1: floats, out-of-flow positioned boxes, non-visible
    // overflow, flow-root, flex/grid containers, table cells and the root
    // establish a new block formatting context.
    if (!parent.lock()) return true;  // the root
    const ComputedStyle& s = *style;
    if (s.is_floated()) return true;
    // An out-of-flow box is one whatever its computed `float`, which CSS 2.1
    // §9.7 makes `none`: it establishes a block formatting context as a float
    // does, so it holds the floats inside it. Only a box that was floated and
    // positioned had one before, through its float; the check was missing.
    if (s.is_out_of_flow()) return true;
    if (s.overflow != Overflow::Visible) return true;
    // `flow-root` establishes an independent formatting context too; auto
    // height contains the floats inside that context.
    if (s.display == Display::FlowRoot) return true;
    if (s.is_flex() || s.is_grid()) return true;
    if (s.is_table() || s.is_table_cell() || s.is_inline_block()) return true;
    // An in-flow child of a flex container lays its contents out in an
    // independent formatting context (CSS Flexbox 1 §4), so a float inside a
    // flex item is contained by the item: its auto height grows to the lowest
    // one, as an `overflow` box's does. Chromium 158 gives an item holding a
    // 25px float 25px high where the item's own line is 20. A grid item is
    // the same rule, and `layout_block` already blocks margin collapse across
    // a flex or grid item for it; the row this was measured on is the flex
    // one, so only a flex item is answered here.
    if (auto p = parent.lock()) {
        if (p->box_type == BoxType::FlexNode) return true;
    }
    return false;
}

void LayoutBox::band_at(const std::vector<FloatBand>& bands, float y, float& left, float& right) {
    left = 0.0f;
    right = 0.0f;
    for (const auto& band : bands) {
        if (y >= band.top && y < band.bottom) {
            left = std::max(left, band.left);
            right = std::max(right, band.right);
        }
    }
}

// Whether `box` stacks its items in one column, so that its intrinsic inline
// size is the widest item's: a grid container (CSS Grid 1 §11.1) and a column
// flex container (CSS Flexbox 1 §9.9.1).
static bool items_in_column(const LayoutBox& box) {
    if (box.box_type == BoxType::GridNode) return true;
    if (box.box_type != BoxType::FlexNode) return false;
    const ComputedStyle& s = *box.style;
    return s.flex_direction != FlexDirection::Row && s.flex_direction != FlexDirection::RowReverse;
}

float LayoutBox::min_content_width(const LayoutBox& box, float fallback, bool ignore_width) {
    if (stack_is_exhausted()) return fallback;
    const ComputedStyle& bs = *box.style;
    if (box.box_type == BoxType::TextNode) {
        // A run with no opportunity at its spaces is one word as long as its
        // line: Chromium 158 gives `width: min-content; white-space: pre` and
        // the same with `nowrap` 125.23px for "one two three" in 16px
        // monospace, the whole line, where a wrapping value answers 48.17.
        if (!wraps_at_spaces(bs)) return max_content_width(box, fallback);
        return longest_word_width(box.text, bs);
    }

    if (box.is_iframe_node()) {
        const float edges = horizontal_spacing(box);
        float content = (!ignore_width && definite_width(bs))
                            ? ((bs.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, bs.width - edges) : bs.width)
                            : box.iframe_intrinsic_width();
        if (bs.max_width_percent < 0.0f && bs.max_width >= 0.0f) {
            const float max_w = (bs.box_sizing == BoxSizing::BorderBox)
                                    ? std::max(0.0f, bs.max_width - edges)
                                    : bs.max_width;
            content = std::min(content, max_w);
        }
        if (bs.min_width_percent < 0.0f && bs.min_width >= 0.0f) {
            const float min_w = (bs.box_sizing == BoxSizing::BorderBox)
                                    ? std::max(0.0f, bs.min_width - edges)
                                    : bs.min_width;
            content = std::max(content, min_w);
        }
        return content + edges + box.dimensions.margin.left + box.dimensions.margin.right;
    }

    // A definite maximum clamps the contribution of this box to its
    // parent's intrinsic size, not just the width it uses later in layout.
    // Descendants may overflow the box without demanding a wider column.
    const float edges = horizontal_spacing(box);
    const float adjustment = bs.box_sizing == BoxSizing::BorderBox ? 0.0f : edges;
    auto constrained_outer_width = [&](float outer) {
        if (bs.max_width >= 0) outer = std::min(outer, bs.max_width + adjustment);
        if (bs.min_width >= 0) outer = std::max(outer, bs.min_width + adjustment);
        return std::max(edges, outer);
    };
    if (!ignore_width && definite_width(bs)) {
        return constrained_outer_width(bs.width + adjustment) +
               box.dimensions.margin.left + box.dimensions.margin.right;
    }

    // A horizontal flex container puts its items side by side rather than
    // stacking them like block children (CSS Flexbox §9.9.1): an unwrapped row
    // cannot be narrower than the sum of its items' floors plus column gaps;
    // a wrapping row's floor is its widest item. Fixed-width items go through
    // `max_content_width`, which never reads `dimensions.margin`, so a second
    // layout pass over an already-laid-out tree adds margins once.
    if (box.box_type == BoxType::FlexNode &&
        (bs.flex_direction == FlexDirection::Row || bs.flex_direction == FlexDirection::RowReverse)) {
        const bool wraps = bs.flex_wrap == FlexWrap::Wrap || bs.flex_wrap == FlexWrap::WrapReverse;
        const float gap = bs.grid_column_gap > 0.0f ? bs.grid_column_gap : bs.gap;
        float total = 0.0f;
        float largest = 0.0f;
        std::size_t count = 0;
        for (const auto& child : box.children) {
            // A marker box stands outside its principal box (CSS Lists 3):
            // it is no part of anything's intrinsic width, and the space for
            // it is the list's padding, not the item's content. Chromium 158
            // reads the same: a `li`'s widths exclude the bullet.
            if (!child || child->is_marker || child->style->is_out_of_flow()) continue;
            const float base = definite_width(*child->style) ? max_content_width(*child, 0.0f)
                                                             : min_content_width(*child, 0.0f);
            const float item = base + child->style->margin.left + child->style->margin.right;
            total += item;
            largest = std::max(largest, item);
            ++count;
        }
        if (count > 1) total += gap * static_cast<float>(count - 1);
        return constrained_outer_width((wraps ? largest : total) + edges);
    }

    // A grid container and a column flex container put each item in a cell of
    // its own: the floor is the widest item's, where the walk below would add
    // inline-level items up as a line (CSS Grid 1 §11.1, CSS Flexbox 1
    // §9.9.1). `float` has no effect on a grid item or on a flex item (CSS
    // Grid 1 §4, CSS Flexbox 1 §4), so a floated child is an item as well and
    // not a float on a line.
    if (items_in_column(box)) {
        float widest = 0.0f;
        for (const auto& child : box.children) {
            if (!child || child->is_marker || child->style->is_out_of_flow()) continue;
            const float base = definite_width(*child->style) ? max_content_width(*child, 0.0f)
                                                             : min_content_width(*child, 0.0f);
            widest = std::max(widest, base + child->style->margin.left + child->style->margin.right);
        }
        return constrained_outer_width(widest + edges);
    }

    float widest = 0.0f;
    float pending_inline_edges = 0.0f;
    float last_word_width = 0.0f;
    float inline_float_floor = 0.0f;   // the widest float inside an inline box of this box
    bool has_inline_text = false;

    // A float of a set width is read from its style, for `min_content_width`
    // adds the margins of its laid-out dimensions and a second pass over a
    // laid-out tree would count them twice.
    auto float_floor = [](const LayoutBox& floated) {
        const ComputedStyle& fs = *floated.style;
        const float margins = fs.margin.left + fs.margin.right;
        if (!definite_width(fs)) return min_content_width(floated, 0.0f) + margins;
        const float edges = horizontal_spacing(floated);
        const float adjustment = fs.box_sizing == BoxSizing::BorderBox ? 0.0f : edges;
        float outer = fs.width + adjustment;
        if (fs.max_width >= 0) outer = std::min(outer, fs.max_width + adjustment);
        if (fs.min_width >= 0) outer = std::max(outer, fs.min_width + adjustment);
        return std::max(edges, outer) + margins;
    };

    // Inline content wraps at word boundaries, so the floor is the widest word.
    // Out-of-flow children contribute nothing to intrinsic sizes; an atomic
    // inline (inline-block, inline flex, inline grid or image) can wrap beside
    // the next atomic inline, so it raises the floor by `max`, not by `+` the
    // way an unspaced inline run does. An empty inline box has no text word of
    // its own, but its horizontal edges join the adjacent word: a generated
    // `::before` with `margin: 0 5px` before `host` adds 10px to that line's
    // min-content width.
    for (const auto& child : box.children) {
        if (!child || child->is_marker || child->style->is_out_of_flow()) continue;
        if (child->box_type == BoxType::TextNode) {
            has_inline_text = true;
            if (!wraps_at_spaces(*child->style)) {
                // One line, however long (see the text node above): the edges
                // of an empty inline before it join the line, as they join a
                // word.
                widest = std::max(widest, pending_inline_edges + max_content_width(*child, 0.0f));
                pending_inline_edges = 0.0f;
                last_word_width = 0.0f;
                continue;
            }
            const WordWidthSummary words = summarize_words(child->text, *child->style);
            if (words.first > 0.0f) {
                if (words.starts_with_space) {
                    widest = std::max(widest, pending_inline_edges);
                    widest = std::max(widest, words.widest);
                    last_word_width = words.ends_with_space ? 0.0f : words.last;
                } else {
                    widest = std::max(widest, pending_inline_edges + words.first);
                    widest = std::max(widest, words.widest);
                    last_word_width = words.one_word ? words.last + pending_inline_edges
                                                     : (words.ends_with_space ? 0.0f : words.last);
                }
                pending_inline_edges = 0.0f;
            }
        } else if (child->style->is_atomic_inline() || child->box_type == BoxType::ImageNode) {
            has_inline_text = true;
            const float base = definite_width(*child->style) ? max_content_width(*child, 0.0f)
                                                             : min_content_width(*child, 0.0f);
            widest = std::max(widest, base + child->style->margin.left + child->style->margin.right);
            pending_inline_edges = 0.0f;
            last_word_width = 0.0f;
        } else if (child->box_type == BoxType::InlineNode && child->children.empty() &&
                   !(child->node && child->node->is_element() &&
                     child->node->as_element()->tag_name() == "br")) {
            has_inline_text = true;
            const float margin = child->style->margin.left + child->style->margin.right;
            const float inline_edges = min_content_width(*child, 0.0f) + margin;
            if (last_word_width > 0.0f) {
                last_word_width += inline_edges;
                widest = std::max(widest, last_word_width);
            } else {
                pending_inline_edges += inline_edges;
            }
        } else if (child->style->is_floated() && box.box_type == BoxType::InlineNode) {
            // A float inside an inline box is a floor of its own and not an
            // addition to the words beside it: Chromium 158 gives `<div
            // style="display:inline-block"><span>one<i style="float:left;
            // width:20px"></i>two</span></div>` in a 40px box 57.81px, the
            // word `onetwo` beside the float, and the same box with a 60px
            // float 60px. A float of the box that has the lines is left to
            // the pass below, which adds it to the line it is on.
            inline_float_floor = std::max(inline_float_floor, float_floor(*child));
        } else if (!child->style->is_block_level()) {
            has_inline_text = true;
            widest += min_content_width(*child, 0.0f);
            pending_inline_edges = 0.0f;
            last_word_width = 0.0f;
        }
    }

    widest = std::max(widest, pending_inline_edges);
    // The floor of the floats inside inline boxes is a maximum beside the
    // words, not a part of their sum.
    widest = std::max(widest, inline_float_floor);

    if (!has_inline_text) {
        // A float is on the line box that is current when it comes (CSS 2.1
        // §9.5.1), so it raises the floor of that line: the last line of the
        // run of inline content before it, or the next line this box makes.
        // Chromium 158 gives `<div style="float:left">host<i style="float:
        // left;width:40px;margin-left:7px"></i></div>` in a 30px box a width
        // of 85.53px, the float beside the word, where the word alone is
        // 38.53px.
        float pending_floats = 0.0f;   // on the next line this box makes
        float run_line = 0.0f;         // the line of the content before, with the floats on it
        bool after_run = false;        // a run of inline content precedes
        for (const auto& child : box.children) {
            if (!child || child->is_marker || child->style->is_out_of_flow()) continue;
            if (child->style->is_floated()) {
                const float width = float_floor(*child);
                if (after_run) {
                    run_line += width;
                    widest = std::max(widest, run_line);
                } else {
                    pending_floats += width;
                }
                continue;
            }
            run_line = pending_floats + min_content_width(*child, 0.0f);
            widest = std::max(widest, run_line);
            pending_floats = 0.0f;
            after_run = (child->box_type == BoxType::AnonymousBlock);
        }
        widest = std::max(widest, pending_floats);
    }

    if (widest <= 0.0f) widest = fallback;
    return constrained_outer_width(widest + edges);
}

float LayoutBox::max_content_width(const LayoutBox& box, float fallback, float containing,
                                   bool ignore_width) {
    (void)containing;
    if (stack_is_exhausted()) return fallback;
    const ComputedStyle& bs = *box.style;
    // A replaced element's max-content width is the size it will be laid out
    // at, which comes from the picture and the declaration rather than from
    // any child: a 40 by 20 picture with `height: 60px` is 120 wide, and a
    // float holding one is 140 with its markers where this asked the box's
    // *previous* width and got 40, 60, and wrapped the picture onto a line of
    // its own. `layout_image` has not run when a float asks.
    if (box.is_iframe_node()) {
        const float h_edges = horizontal_spacing(box);
        float w = definite_width(bs)
                      ? ((bs.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, bs.width - h_edges) : bs.width)
                      : box.iframe_intrinsic_width();
        if (bs.max_width_percent < 0.0f && bs.max_width >= 0.0f) {
            const float max_w = (bs.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, bs.max_width - h_edges) : bs.max_width;
            w = std::min(w, max_w);
        }
        if (bs.min_width_percent < 0.0f && bs.min_width >= 0.0f) {
            const float min_w = (bs.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, bs.min_width - h_edges) : bs.min_width;
            w = std::max(w, min_w);
        }
        return w + h_edges;
    }
    if (box.box_type == BoxType::ImageNode) {
        const float intrinsic_w = box.image ? static_cast<float>(box.image->width) : 0.0f;
        const float intrinsic_h = box.image ? static_cast<float>(box.image->height) : 0.0f;
        const bool width_from_style = bs.width >= 0.0f || bs.width_percent >= 0.0f;
        const bool height_from_style = bs.height >= 0.0f || bs.height_percent >= 0.0f;
        // Only a **length** can be answered here: a percentage (and a
        // `min-width`/`max-width` share) needs the containing block, which
        // `layout_image` has and `max_content_width` does not — answering one
        // here made an inline-block holding such a picture 220 by 100 where
        // the browser makes it 30 by 20.
        float w = intrinsic_w;
        // A **share** is not a width this measure can read: `bs.width` here is
        // the number `resolve_percentages` took against the enclosing block,
        // not against the width this box will settle on. Reading it made an
        // inline-block around a 40 by 20 picture with `width: 50%` 150 wide
        // where Chromium 158 shrinks it to the picture's own 40 and then makes
        // the picture 20. A **length** is a width the page asked for and is
        // read as before.
        const bool width_is_share = bs.width_percent >= 0.0f;
        if (width_from_style && bs.width >= 0.0f && !width_is_share) {
            w = bs.width;
        } else if (height_from_style && bs.height >= 0.0f && intrinsic_h > 0.0f) {
            // §10.4: one declared dimension gives the other from the ratio.
            w = bs.height * intrinsic_w / intrinsic_h;
        }
        // A length `min-width` widens the box before the ratio is asked, so
        // `min-width: 100px` on a 40 by 20 picture is 100 by 50 in Chromium —
        // 100 as the width, and the ratio of 100 as the height. The maximum is
        // asked **first** and the minimum last, because when the minimum is
        // the larger of the two the minimum wins (the same order
        // `layout_image` uses): `min-width: 80px; max-width: 40px` is 80 wide
        // and the float holding it is 100, not 60.
        // The share was resolved against the **containing block** by
        // `resolve_percentages`, so `bs.min_width` is not the page's share but
        // that foreign basis's answer — 200 for `50%` inside a 400px block —
        // and letting it stand here made an inline-block holding such a
        // picture 220 wide where Chromium makes it 30. A share needs the width
        // this box settles on, which is the pass this is measuring, so it is
        // not answered here; a length is.
        if (bs.max_width_percent < 0.0f && bs.max_width >= 0.0f && w > bs.max_width)
            w = bs.max_width;
        if (bs.min_width_percent < 0.0f && bs.min_width >= 0.0f && w < bs.min_width)
            w = bs.min_width;

        // The edges are part of the box a float measures, and `bs.padding` is
        // the **resolved** one: `resolve_percentages` writes its answer back
        // into the style, and `layout_float` has already run it (finding 940).
        // Reading `dimensions.padding` got the pre-resolution copy, 0, and a
        // floated 40 by 20 picture with `padding: 10%` came out 40 wide where
        // Chromium makes it 80.
        const float padding_edges = bs.padding.left + bs.padding.right;
        return w + padding_edges +
               bs.border_width.left + bs.border_width.right;
    }

    float line_width = 0.0f;
    float widest_line = 0.0f;
    bool line_has_content = false;
    bool pending_collapsed_space = false;
    float pending_space_width = 0.0f;
    uint32_t active_strong_script = 0u;

    auto finish_line = [&] {
        widest_line = std::max(widest_line, line_width);
        line_width = 0.0f;
        line_has_content = false;
        pending_collapsed_space = false;
        pending_space_width = 0.0f;
    };
    auto add_atomic_width = [&](float width) {
        if (width == 0.0f) return;
        if (pending_collapsed_space && line_has_content) line_width += pending_space_width;
        pending_collapsed_space = false;
        pending_space_width = 0.0f;
        line_width += width;
        line_has_content = true;
    };
    auto add_text = [&](std::string_view text, const ComputedStyle& style) {
        FontRenderer& font = FontRenderer::instance();
        const bool italic = style.font_style != FontStyle::Normal;
        const bool kerning = style.kerning_enabled();
        const float space_width = font.measure_text(
            " ", style.font_size, style.font_weight, style.font_family, italic, kerning,
            style.font_width_class(), true, false, style.ligature_flags(), 0u,
            /*script_context_danda=*/0u,
            style.letter_spacing_px, style.word_spacing_px, style.caps_flags());
        const WhiteSpace white_space = style.white_space;
        const bool preserve_newlines = white_space == WhiteSpace::Pre ||
                                       white_space == WhiteSpace::PreWrap ||
                                       white_space == WhiteSpace::PreLine ||
                                       white_space == WhiteSpace::BreakSpaces;
        const bool preserve_spaces = white_space == WhiteSpace::Pre ||
                                     white_space == WhiteSpace::PreWrap ||
                                     white_space == WhiteSpace::BreakSpaces;
        // The danda plan of each word (Phase 1650) needs the strong script on
        // either side of the word in the paragraph: `active_strong_script` is
        // the one before, and the one after is precomputed once for the whole
        // text, with the codepoint index of every byte so a word's end finds
        // its neighbour.
        std::vector<uint32_t> text_cps;
        for (std::size_t i = 0; i < text.size();) {
            const unsigned char b0 = static_cast<unsigned char>(text[i]);
            uint32_t cp = b0;
            std::size_t len = 1;
            if (b0 >= 0x80u) {
                if ((b0 & 0xe0u) == 0xc0u) { len = 2; cp = b0 & 0x1fu; }
                else if ((b0 & 0xf0u) == 0xe0u) { len = 3; cp = b0 & 0x0fu; }
                else if ((b0 & 0xf8u) == 0xf0u) { len = 4; cp = b0 & 0x07u; }
                for (std::size_t k = 1; k < len && i + k < text.size(); ++k) {
                    cp = (cp << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3fu);
                }
            }
            text_cps.push_back(cp);
            i += len;
        }
        std::vector<std::size_t> cp_before(text.size() + 1, 0);
        for (std::size_t b = 0; b < text.size(); ++b) {
            const unsigned char c = static_cast<unsigned char>(text[b]);
            cp_before[b + 1] = cp_before[b] + ((c & 0xC0u) != 0x80u ? 1u : 0u);
        }
        std::vector<uint32_t> next_strong(text_cps.size() + 1, 0u);
        {
            uint32_t following = 0u;
            for (std::size_t i = text_cps.size(); i-- > 0;) {
                next_strong[i] = following;
                const uint32_t sc = FontRenderer::classify_codepoint_script(text_cps[i]);
                if (FontRenderer::is_strong_script_tag(sc)) following = sc;
            }
        }
        std::string word;
        std::size_t word_end = text.size();
        auto finish_word = [&] {
            if (word.empty()) return;
            if (pending_collapsed_space && line_has_content) line_width += pending_space_width;
            pending_collapsed_space = false;
            pending_space_width = 0.0f;
            const auto [first_s, last_s] = FontRenderer::strong_script_endpoints(word);
            const uint32_t ctx = active_strong_script != 0u
                ? active_strong_script
                : (first_s != 0u ? 0u : FontRenderer::kDfltScriptTag);
            const uint32_t danda_plan = FontRenderer::danda_context_plan(
                active_strong_script, next_strong[cp_before[word_end]]);
            line_width += font.measure_text(word, style.font_size, style.font_weight,
                                            style.font_family, italic, kerning,
                                            style.font_width_class(), true, false,
                                            style.ligature_flags(), ctx, danda_plan,
                                            style.letter_spacing_px, style.word_spacing_px,
                                            style.caps_flags(), style.lang);
            if (last_s != 0u) active_strong_script = last_s;
            line_has_content = true;
            word.clear();
        };

        for (std::size_t i = 0; i < text.size();) {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            if (preserve_newlines && (c == '\n' || c == '\r')) {
                word_end = i;
                finish_word();
                if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') i += 2;
                else ++i;
                finish_line();
                continue;
            }
            if (std::isspace(c)) {
                word_end = i;
                finish_word();
                if (preserve_spaces) {
                    if (pending_collapsed_space && line_has_content) line_width += pending_space_width;
                    pending_collapsed_space = false;
                    pending_space_width = 0.0f;
                    std::size_t count = 0;
                    while (i < text.size() &&
                           std::isspace(static_cast<unsigned char>(text[i])) &&
                           text[i] != '\n' && text[i] != '\r') {
                        ++count;
                        ++i;
                    }
                    line_width += space_width * static_cast<float>(count);
                    line_has_content = line_has_content || count != 0;
                } else {
                    ++i;
                    if (line_has_content) {
                        pending_collapsed_space = true;
                        pending_space_width = space_width;
                    }
                }
                continue;
            }
            word.push_back(static_cast<char>(c));
            ++i;
        }
        finish_word();
    };

    if (box.box_type == BoxType::TextNode) {
        add_text(box.text, bs);
        finish_line();
        return widest_line;
    }

    const float edges = horizontal_spacing(box);
    const float adjustment = bs.box_sizing == BoxSizing::BorderBox ? 0.0f : edges;
    auto constrained_outer_width = [&](float outer) {
        if (bs.min_width >= 0.0f) {
            outer = std::max(outer, bs.min_width + adjustment);
        }
        if (bs.max_width >= 0.0f) {
            outer = std::min(outer, bs.max_width + adjustment);
        }
        return std::max(edges, outer);
    };

    if (box.box_type == BoxType::ImageNode) {
        float content = box.image ? static_cast<float>(box.image->width)
                                  : box.dimensions.content.width;
        if (definite_width(bs)) {
            content = (bs.box_sizing == BoxSizing::BorderBox)
                          ? std::max(0.0f, bs.width - edges)
                          : bs.width;
        }
        return constrained_outer_width(content + edges);
    }

    // `ignore_width` measures the content where the box's own definite width
    // would be read back as the size — the keyword constraints of the sizing
    // phase ask what the content needs, not what `width` says.
    if (definite_width(bs) && !ignore_width) {
        return constrained_outer_width(bs.width + adjustment);
    }

    // Preferred width of a horizontal flex row is the single-line sum of its
    // items' preferred widths plus column gaps, even when the row may wrap.
    if (box.box_type == BoxType::FlexNode &&
        (bs.flex_direction == FlexDirection::Row || bs.flex_direction == FlexDirection::RowReverse)) {
        const float gap = bs.grid_column_gap > 0.0f ? bs.grid_column_gap : bs.gap;
        float total = 0.0f;
        std::size_t count = 0;
        for (const auto& child : box.children) {
            // A marker box is no part of anything's intrinsic width (see
            // `min_content_width`).
            if (!child || child->is_marker || child->style->is_out_of_flow()) continue;
            total += max_content_width(*child, 0.0f) +
                     child->style->margin.left + child->style->margin.right;
            ++count;
        }
        if (count > 1) total += gap * static_cast<float>(count - 1);
        return constrained_outer_width(total + edges);
    }

    // A grid container and a column flex container put each item in a cell of
    // its own: the preferred width is the widest item's, where the walk below
    // would add inline-level items up as a line (CSS Grid 1 §11.1, CSS Flexbox
    // 1 §9.9.1). `float` has no effect on a grid item or on a flex item (CSS
    // Grid 1 §4, CSS Flexbox 1 §4), so a floated child is an item as well and
    // not a float on a line. Chromium 158 gives a `display: grid` host with a
    // `::before` of `display: block; float: left; width: 40px` in a flex
    // container a width of 46px, the item and the host's padding and border,
    // where the float beside the first item made it 55.63px; and one with an
    // `inline-block` `::before` of `width: 18px; margin: 3px` 30px, where the
    // item beside the first item made it 40px.
    if (items_in_column(box)) {
        float widest = 0.0f;
        for (const auto& child : box.children) {
            if (!child || child->is_marker || child->style->is_out_of_flow()) continue;
            widest = std::max(widest, max_content_width(*child, 0.0f) +
                                       child->style->margin.left + child->style->margin.right);
        }
        return constrained_outer_width(widest + edges);
    }

    std::function<void(const LayoutBox&)> append_inline;
    std::function<void(const LayoutBox&)> measure_children;

    // A float is on the line box that is current when it comes (CSS 2.1
    // §9.5.1), and the preferred width of that line counts it. Chromium 158
    // lays `<div style="display:inline-block">host<i style="float:left;
    // width:40px;margin-left:7px"></i></div>` out 85.53px wide, the text
    // beside the float. The tree has a float beside the run of inline content
    // and not inside it, so the line it is on is the last line of a run that
    // precedes it, the line being measured when this box's own inline content
    // is, and the next line this box makes otherwise. A float inside an inline
    // box is on the line being measured when the walk reaches it, and counts
    // there like an atomic inline does: Chromium 158 gives `<div style=
    // "display:inline-block"><span>one<i style="float:left;width:20px"></i>
    // two</span></div>` 77.81px, the 57.81px of text beside the 20px float,
    // where the text alone is 57.81px.
    float leading_floats = 0.0f;   // on the next line this box makes
    float run_line = 0.0f;         // the last line of the run before, with the floats on it
    bool after_run = false;        // a run of inline content precedes
    auto float_width = [](const LayoutBox& floated) {
        return max_content_width(floated, 0.0f) +
               floated.style->margin.left + floated.style->margin.right;
    };

    append_inline = [&](const LayoutBox& child) {
        if (child.style->is_out_of_flow() || child.style->is_floated()) return;
        if (child.box_type == BoxType::TextNode) {
            add_text(child.text, *child.style);
            return;
        }
        if (child.box_type == BoxType::InlineNode && child.node &&
            child.node->is_element() && child.node->as_element()->tag_name() == "br") {
            finish_line();
            return;
        }
        if (child.box_type == BoxType::ImageNode || child.style->is_atomic_inline()) {
            add_atomic_width(max_content_width(child, 0.0f) +
                             child.style->margin.left + child.style->margin.right);
            return;
        }

        const ComputedStyle& child_style = *child.style;
        const EdgeSizes& border = child.border_override
                                      ? *child.border_override
                                      : child_style.border_width;
        const float border_left = scaled_border(border.left, child.border_scale);
        const float border_right = scaled_border(border.right, child.border_scale);
        add_atomic_width(child_style.margin.left + child_style.padding.left + border_left);
        // The line a float of this box is on is not changed by what an inline
        // box holds, so the place of the floats is kept across the walk.
        const bool kept_after_run = after_run;
        const float kept_run_line = run_line;
        const float kept_leading_floats = leading_floats;
        measure_children(child);
        after_run = kept_after_run;
        run_line = kept_run_line;
        leading_floats = kept_leading_floats;
        add_atomic_width(child_style.padding.right + border_right + child_style.margin.right);
    };
    measure_children = [&](const LayoutBox& container) {
        const bool inline_box = container.box_type == BoxType::InlineNode;
        for (const auto& child : container.children) {
            if (!child || child->is_marker || child->style->is_out_of_flow()) continue;
            if (child->style->is_floated()) {
                if (inline_box) {
                    // Inside an inline box the float is on the line being
                    // measured, wherever in it the walk stands.
                    add_atomic_width(float_width(*child));
                    continue;
                }
                const float width = float_width(*child);
                if (line_has_content) {
                    line_width += width;
                } else if (after_run) {
                    run_line += width;
                    widest_line = std::max(widest_line, run_line);
                } else {
                    leading_floats += width;
                }
                continue;
            }
            if (child->style->is_block_level() && !child->style->is_inline_block()) {
                finish_line();
                active_strong_script = 0u;
                run_line = leading_floats + max_content_width(*child, 0.0f) +
                           child->style->margin.left + child->style->margin.right;
                widest_line = std::max(widest_line, run_line);
                leading_floats = 0.0f;
                after_run = (child->box_type == BoxType::AnonymousBlock);
                continue;
            }
            if (leading_floats > 0.0f) {
                line_width += leading_floats;
                leading_floats = 0.0f;
            }
            after_run = false;
            append_inline(*child);
        }
    };

    measure_children(box);
    finish_line();
    widest_line = std::max(widest_line, leading_floats);
    return constrained_outer_width(widest_line + edges);
}

void LayoutBox::layout_float(float containing_width, float containing_height) {
    // Floats bypass layout() -- every floated box reaches this function
    // instead, whether it blockified here from an inline span or was a block
    // to begin with (finding 940) -- so percentages and the style edges have
    // to be resolved here instead.
    // The caller's containing height is the basis a percentage height on the
    // float resolves against. It was `0.0f` here whatever the caller knew,
    // which made a `height: 0` (a definite zero) and "no height known" the
    // same thing: a 40 by 20 picture with `height: 10%` floated into a
    // `height: 0` block came out 20 high where Chromium 158, `main` and the
    // page's own computed height all say 0.
    resolve_percentages(containing_width, containing_height);
    apply_style_edges();
    if (box_type == BoxType::ImageNode && is_iframe_node()) {
        layout_image(containing_width);
        return;
    }
    const ComputedStyle& s = *style;
    const float h_pb = horizontal_spacing(*this);
    const float available = std::max(0.0f, containing_width - dimensions.margin.left - dimensions.margin.right);

    // A floated replaced element is sized by §10.3.2 and §10.4, not by the
    // block equations: `layout_block` sizes a block from its `width` and its
    // children, and an image has neither — its height is the picture's. The
    // float path took every box with a `width` down `layout_block`, which left
    // `float: left` on an image of 40 by 20 at 40 by **0**: the intrinsic
    // height was never asked for. Inline, block and inline-block images get
    // here through `layout()`, which dispatches on the box type; a float never
    // touches `layout()` at all (finding 940).
    if (box_type == BoxType::ImageNode) {
        // `layout_image` reads `dimensions.border` and `dimensions.padding` to
        // work out a `box-sizing: border-box` width, and `layout_float` is
        // reached *before* `layout()` copies the style's edges into the
        // dimensions (finding 940: a float never calls `layout()`), so the
        // edges are applied here first. Everything else — the ratio, the
        // constraints, `box-sizing` — is `layout_image`'s, and repeating any of
        // it here took the edges out twice.
        // `resolve_percentages` first, so `apply_style_edges` copies the
        // **resolved** padding: it writes its answer into the style, and
        // `layout_image` runs it again internally where a second pass finds
        // the share already spent. Without this a floated picture with
        // `padding: 10%` was 40 by 20 where Chromium makes it 80 by 60.
        resolve_percentages(containing_width, -1.0f);
        apply_style_edges();
        layout_image(containing_width);
        // `min-width` and `max-width` are asked of the **outer** box when
        // `box-sizing: border-box`, and `layout_image` clamps the content
        // against the border-box number — so `max-width: 20px` with 5px of
        // padding and a border each side left 10 where Chromium 158 and main
        // both say 20. Clamped once more, in border-box terms, for the outer
        // box a float is measured by.
        if (s.box_sizing == BoxSizing::BorderBox) {
            float outer = dimensions.content.width + h_pb;
            if (s.max_width >= 0.0f) outer = std::min(outer, s.max_width);
            if (s.min_width >= 0.0f) outer = std::max(outer, s.min_width);
            dimensions.content.width = std::max(0.0f, outer - h_pb);
        }
        return;
    }

    if (s.width >= 0.0f) {
        layout_block(containing_width);
        return;
    }

    // CSS 2.1 §10.3.5 shrink-to-fit is the same clamp used by `fit-content`:
    // min(max-content, max(min-content, available)). A float with nothing in
    // it is as wide as nothing: Chromium 158 lays `<i style="float:left;
    // height:10px"></i>` out 0px wide, where this gave it up to 120px of the
    // containing block and so covered the line it was on.
    const float horizontal = s.margin.left + s.margin.right + h_pb;
    const float min_content = std::max(
        0.0f, min_content_width(*this, 0.0f) - h_pb);
    const float max_content = std::max(
        min_content, max_content_width(*this, 0.0f) - h_pb);
    // A keyword width is the size itself, not a shrink-to-fit against the
    // available width (CSS Sizing 3 §5.1): a floated `max-content` box is one
    // line wide however narrow its containing block — measured: `float:left;
    // width:max-content` holding "one two three four five six seven" in a
    // 100px parent is 319.89 wide in Chromium 158, overflowing it, where the
    // shrink formula would clamp it to 100 — and `min-content` is the widest
    // word.
    if (s.width_keyword != SizeKeyword::None) {
        layout_block((s.width_keyword == SizeKeyword::MinContent
                          ? min_content
                          : max_content) +
                     horizontal);
        return;
    }
    const float available_content = std::max(0.0f, available - h_pb);
    const float content_width =
        std::min(max_content, std::max(min_content, available_content));
    layout_block(content_width + horizontal);
}

// ---------------------------------------------------------------------------
// Tables
// ---------------------------------------------------------------------------

void LayoutBox::layout_table(float containing_width) {
    const ComputedStyle& s = *style;
    const bool rtl = s.direction == Direction::Rtl;
    const bool collapsed = (s.border_collapse == BorderCollapse::Collapse);
    const bool legacy_rules = node && node->is_element() && table_rules_hint(*node->as_element()).has_value();

    // Chromium runs the fixed algorithm only for a definite table width: with
    // `width: auto` the table lays out automatically, later rows and all —
    // `table-layout: fixed` over an `x`/`yy` first row and a 45-`w` second
    // reads 628.9px in Chromium with its first column 606.0px (the later
    // row's word), where the fixed branch divided the containing block:
    // 800.0px, columns 64.0/736.0. A length and a percentage are definite
    // and keep the fixed branch (`width: 80%` + fixed reads 640.0 in both).
    // A width keyword is not definite on this path — Chromium resolves it
    // and stays fixed (`width: min-content` + fixed reads 64.0 there) while
    // the automatic algorithm answers 628.9; `min-content` and
    // `max-content` do not parse here at all (the keyword rows, PR
    // comment).
    const bool fixed_layout = s.table_layout == TableLayout::Fixed &&
                              (s.width >= 0.0f || s.width_percent >= 0.0f);

    // The outer-edge resolver writes a table-local border override. Clear the
    // previous pass first so relayout starts from the computed table border.
    const EdgeSizes previous_table_border = dimensions.border;
    border_override.reset();
    border_scale = 1.0f;
    dimensions.border = used_border(s.border_width, s.border_style);
    shift_position(dimensions.border.left - previous_table_border.left,
                   dimensions.border.top - previous_table_border.top);
    float h_pb = horizontal_spacing(*this);
    float v_pb = vertical_spacing(*this);

    // A collapsed table has no spacing at all: its cells share borders.
    const float spacing_x = collapsed ? 0.0f : s.border_spacing_x;
    const float spacing_y = collapsed ? 0.0f : s.border_spacing_y;

    // Captions are block-level boxes of their own: full grid width, stacked
    // above or below the grid (CSS 2.1 17.4.1, `caption-side`). They are not
    // rows, cells or groups, so the grid gather skips them.
    std::vector<std::shared_ptr<LayoutBox>> top_captions;
    std::vector<std::shared_ptr<LayoutBox>> bottom_captions;
    for (const auto& child : children) {
        if (child->style->is_table_caption()) {
            (child->style->caption_side == CaptionSide::Bottom ? bottom_captions : top_captions)
                .push_back(child);
        }
    }

    // 1. Gather the row grid, flattening row groups and synthesising rows for
    //    cells that are direct children of the table, plus table columns and
    //    column groups (CSS 2.1 §17.2 / §17.5.1).
    auto numeric_attribute = [](const std::shared_ptr<LayoutBox>& box, const char* name, int fallback) -> int {
        if (!box->node || !box->node->is_element()) return fallback;
        const std::string value = box->node->as_element()->get_attribute(name);
        if (value.empty()) return fallback;
        long long parsed = 0;
        bool any = false;
        for (char c : value) {
            if (c < '0' || c > '9') break;
            any = true;
            parsed = std::min<long long>(parsed * 10 + (c - '0'), 1000);
        }
        return any ? static_cast<int>(parsed) : fallback;
    };

    std::vector<std::vector<std::shared_ptr<LayoutBox>>> grid;
    std::vector<std::shared_ptr<LayoutBox>> row_boxes;
    std::vector<RowGroupSpan> row_groups;
    std::vector<ColumnSpan> col_groups;
    std::vector<ColumnSpan> cols;
    std::size_t col_cursor = 0;

    for (const auto& child : children) {
        if (child->style->is_table_caption()) continue;
        if (child->style->is_table_column_group()) {
            const std::size_t group_start = col_cursor;
            bool has_col_children = false;
            for (const auto& col : child->children) {
                if (!col->style->is_table_column()) continue;
                has_col_children = true;
                const auto span = static_cast<std::size_t>(std::max(1, numeric_attribute(col, "span", 1)));
                cols.push_back(ColumnSpan{col, col_cursor, span});
                col_cursor += span;
            }
            if (!has_col_children) {
                const auto span = static_cast<std::size_t>(std::max(1, numeric_attribute(child, "span", 1)));
                cols.push_back(ColumnSpan{child, group_start, span});
                col_cursor += span;
            }
            col_groups.push_back(ColumnSpan{child, group_start, col_cursor - group_start});
            continue;
        }
        if (child->style->is_table_column()) {
            const auto span = static_cast<std::size_t>(std::max(1, numeric_attribute(child, "span", 1)));
            cols.push_back(ColumnSpan{child, col_cursor, span});
            col_cursor += span;
            continue;
        }
        if (child->box_type == BoxType::TableRowNode) {
            std::vector<std::shared_ptr<LayoutBox>> cells;
            for (const auto& cell : child->children) {
                if (cell->box_type == BoxType::TableCellNode) cells.push_back(cell);
            }
            grid.push_back(std::move(cells));
            row_boxes.push_back(child);
        } else if (child->style->is_table_row_group()) {
            const std::size_t group_first = grid.size();
            for (const auto& row : child->children) {
                std::vector<std::shared_ptr<LayoutBox>> cells;
                if (row->box_type == BoxType::TableRowNode) {
                    for (const auto& cell : row->children) {
                        if (cell->box_type == BoxType::TableCellNode) cells.push_back(cell);
                    }
                    grid.push_back(std::move(cells));
                    row_boxes.push_back(row);
                } else if (row->box_type == BoxType::TableCellNode) {
                    grid.push_back({row});
                    row_boxes.push_back(nullptr);
                }
            }
            row_groups.push_back(RowGroupSpan{child, group_first, grid.size()});
        } else if (child->box_type == BoxType::TableCellNode) {
            // Consecutive cells directly in the table form one anonymous row.
            if (grid.empty() || (!row_boxes.empty() && row_boxes.back() == nullptr)) {
                grid.push_back({});
                row_boxes.push_back(nullptr);
            }
            grid.back().push_back(child);
        }
    }

    if (grid.empty()) {
        if (collapsed && legacy_rules) {
            const EdgeSizes old_border = dimensions.border;
            border_override = EdgeSizes(0.0f);
            dimensions.border = *border_override;
            shift_position(-old_border.left, -old_border.top);
            h_pb = horizontal_spacing(*this);
            v_pb = vertical_spacing(*this);
        }
        const bool has_captions = !top_captions.empty() || !bottom_captions.empty();
        float empty_w = (s.width >= 0.0f)
                            ? ((s.box_sizing == BoxSizing::BorderBox)
                                   ? std::max(0.0f, s.width - h_pb)
                                   : s.width)
                            : (has_captions ? std::max(0.0f, containing_width - h_pb) : 0.0f);
        float top_cap_h = 0.0f;
        for (auto& cap : top_captions) {
            cap->width_basis_override = empty_w;
            cap->layout(empty_w);
            cap->shift_position(dimensions.content.x - cap->dimensions.content.x,
                                dimensions.content.y + top_cap_h - cap->dimensions.content.y);
            top_cap_h += cap->dimensions.margin_box().height;
        }
        float cap_h = top_cap_h;
        for (auto& cap : bottom_captions) {
            cap->width_basis_override = empty_w;
            cap->layout(empty_w);
            cap->shift_position(dimensions.content.x - cap->dimensions.content.x,
                                dimensions.content.y + cap_h - cap->dimensions.content.y);
            cap_h += cap->dimensions.margin_box().height;
        }
        for (const auto& group : row_groups) {
            auto& gb = group.box;
            gb->dimensions.margin = gb->style->margin;
            gb->dimensions.padding = gb->style->padding;
            gb->dimensions.border = used_border(gb->style->border_width, gb->style->border_style);
            gb->dimensions.content = Rect(dimensions.content.x, dimensions.content.y + top_cap_h,
                                          empty_w, 0.0f);
        }
        dimensions.content.width = empty_w;
        float explicit_height = 0.0f;
        if (s.height >= 0.0f) {
            explicit_height = (s.box_sizing == BoxSizing::BorderBox)
                                  ? std::max(0.0f, s.height - v_pb)
                                  : s.height;
        }
        dimensions.content.height = std::max(cap_h, explicit_height);
        return;
    }

    // 2. Spans: place every cell into an occupancy grid so rowspan/colspan
    //    cells reserve the slots they cover (CSS 2.1 17.5).
    std::vector<PlacedCell> placed;

    const std::size_t row_count = grid.size();
    std::vector<std::vector<bool>> occupied(row_count);
    std::size_t column_count = 0;

    for (std::size_t r = 0; r < row_count; ++r) {
        std::size_t c = 0;
        for (const auto& cell : grid[r]) {
            while (c < occupied[r].size() && occupied[r][c]) ++c;

            const auto colspan = static_cast<std::size_t>(std::max(1, numeric_attribute(cell, "colspan", 1)));
            const int rowspan_attribute = numeric_attribute(cell, "rowspan", 1);
            // rowspan="0" means "to the end of the row group".
            std::size_t rowspan = (rowspan_attribute == 0)
                                      ? (row_count - r)
                                      : static_cast<std::size_t>(std::max(1, rowspan_attribute));
            rowspan = std::min(rowspan, row_count - r);

            for (std::size_t rr = r; rr < r + rowspan; ++rr) {
                if (occupied[rr].size() < c + colspan) occupied[rr].resize(c + colspan, false);
                for (std::size_t cc = c; cc < c + colspan; ++cc) occupied[rr][cc] = true;
            }
            placed.push_back(PlacedCell{cell, r, c, rowspan, colspan});
            c += colspan;
        }
        column_count = std::max(column_count, occupied[r].size());
    }
    if (collapsed && legacy_rules && placed.empty()) {
        const EdgeSizes old_border = dimensions.border;
        border_override = EdgeSizes(0.0f);
        dimensions.border = *border_override;
        shift_position(-old_border.left, -old_border.top);
        h_pb = horizontal_spacing(*this);
        v_pb = vertical_spacing(*this);
    }
    auto has_positive_width_attribute = [](const std::shared_ptr<LayoutBox>& box) {
        if (!box || !box->node || !box->node->is_element()) return false;
        const std::string raw = box->node->as_element()->get_attribute("width");
        std::size_t i = 0;
        while (i < raw.size() && std::isspace(static_cast<unsigned char>(raw[i]))) ++i;
        if (i < raw.size() && raw[i] == '+') ++i;
        bool saw_digit = false;
        bool saw_nonzero = false;
        bool saw_dot = false;
        for (; i < raw.size(); ++i) {
            const char ch = raw[i];
            if (ch >= '0' && ch <= '9') {
                saw_digit = true;
                if (ch != '0') saw_nonzero = true;
            } else if (ch == '.' && !saw_dot) {
                saw_dot = true;
            } else {
                break;
            }
        }
        return saw_digit && saw_nonzero;
    };
    const bool fixed_definite_width = s.table_layout == TableLayout::Fixed && s.width >= 0.0f;
    for (const auto& col_entry : cols) {
        const ComputedStyle& cs = *col_entry.box->style;
        if (fixed_definite_width || cs.width > 0.0f || cs.width_percent > 0.0f ||
            has_positive_width_attribute(col_entry.box)) {
            column_count = std::max(column_count, col_entry.first_col + col_entry.span);
        }
    }
    const float grid_spacing_x = column_count > 0 ? spacing_x : 0.0f;
    const float grid_spacing_y = column_count > 0 ? spacing_y : 0.0f;

    // Collapsed tables: resolve the shared edges first (widest wins), handing
    // the winner to each touching cell. Internal borders paint as two halves;
    // on a covered table perimeter the edge cell paints the whole centred edge.
    ResolvedBorders resolved;
    if (collapsed) {
        resolved = resolve_collapsed_borders(s, placed, row_boxes, row_groups,
                                             cols, col_groups, row_count, column_count);
        for (std::size_t i = 0; i < placed.size(); ++i) {
            placed[i].box->border_override = resolved.widths[i];
            // The bands paint every collapsed edge; the cell keeps its
            // resolved widths and styles (tests/suites/543 reads them) for
            // layout — spacing, content position, the perimeter box growth —
            // while `collapsed_border_owned` skips its own DrawBorder, so a
            // corner falls to the crossing bands and their origin order.
            placed[i].box->border_paint_override = LayoutBox::BorderPaintOverride{
                resolved.colors[i], resolved.styles[i]};
            placed[i].box->collapsed_border_owned = true;
        }

        // Start from the border in force now: the legacy rules path above
        // zeroed it, and re-reading the declared widths here would resurrect
        // the sides no reserve touches (suite 1112: `rules="all" border="2"`
        // came back 2px tall on the top and bottom and the table grew 4px).
        EdgeSizes table_border =
            border_override ? *border_override : s.border_width;
        EdgeStyles table_border_styles =
            border_override ? border_paint_override.styles : s.border_style;
        const auto reserve_outer_half = [&](int side, float width) {
            const float half = scaled_border(width, 0.5f);
            if (side == 0) { table_border.top = half; table_border_styles.top = BorderStyle::None; }
            else if (side == 1) { table_border.right = half; table_border_styles.right = BorderStyle::None; }
            else if (side == 2) { table_border.bottom = half; table_border_styles.bottom = BorderStyle::None; }
            else { table_border.left = half; table_border_styles.left = BorderStyle::None; }
        };
        bool has_resolved_outer_edge = false;
        for (int side = 0; side < 4; ++side) {
            if (!resolved.outer_edges_resolved[side]) {
                // A legacy rules grid may end in an empty row. Its exposed
                // table border is still centred on the grid edge, even when
                // no cell covers that edge and paints it on the table's behalf.
                if (legacy_rules && !placed.empty()) {
                    if (side == 0) table_border.top = collapsed_border_width(s.border_width.top) * 0.5f;
                    else if (side == 1) table_border.right = collapsed_border_width(s.border_width.right) * 0.5f;
                    else if (side == 2) table_border.bottom = collapsed_border_width(s.border_width.bottom) * 0.5f;
                    else table_border.left = collapsed_border_width(s.border_width.left) * 0.5f;
                    has_resolved_outer_edge = true;
                }
                continue;
            }
            const float width = side == 0 ? resolved.outer_widths.top
                              : side == 1 ? resolved.outer_widths.right
                              : side == 2 ? resolved.outer_widths.bottom
                                          : resolved.outer_widths.left;
            reserve_outer_half(side, width);
            has_resolved_outer_edge = true;
        }
        if (has_resolved_outer_edge) {
            const EdgeSizes old_border = dimensions.border;
            border_override = table_border;
            border_paint_override = LayoutBox::BorderPaintOverride{
                s.border_color, table_border_styles};
            dimensions.border = table_border;
            shift_position(dimensions.border.left - old_border.left,
                           dimensions.border.top - old_border.top);
            h_pb = horizontal_spacing(*this);
            v_pb = vertical_spacing(*this);
        }

        // Rows and row-groups keep their widths and styles (geometry and
        // getComputedStyle) but their own DrawBorder is skipped: the bands
        // carry every collapsed edge, and a row's own top border would
        // otherwise paint over the cell's corner band (p17: the row's box
        // band ate the red corner square).
        const auto prepare_container_border = [](const std::shared_ptr<LayoutBox>& box) {
            if (!box) return;
            box->border_override = box->style->border_width;
            box->border_paint_override = LayoutBox::BorderPaintOverride{
                box->style->border_color, box->style->border_style};
            box->collapsed_border_owned = true;
        };
        for (const auto& row : row_boxes) prepare_container_border(row);
        for (const auto& group : row_groups) prepare_container_border(group.box);

        const auto suppress_container_edge = [](const std::shared_ptr<LayoutBox>& box, bool top) {
            if (!box) return;
            if (top) {
                box->border_override->top = 0.0f;
                box->border_paint_override.styles.top = BorderStyle::None;
            } else {
                box->border_override->bottom = 0.0f;
                box->border_paint_override.styles.bottom = BorderStyle::None;
            }
        };
        for (std::size_t boundary = 1; boundary < row_count; ++boundary) {
            if (boundary - 1 < row_boxes.size()) {
                suppress_container_edge(row_boxes[boundary - 1], false);
            }
            if (boundary < row_boxes.size()) {
                suppress_container_edge(row_boxes[boundary], true);
            }
            for (const auto& group : row_groups) {
                if (group.first_row < group.last_row && group.first_row == boundary) {
                    suppress_container_edge(group.box, true);
                }
                if (group.first_row < group.last_row && group.last_row == boundary) {
                    suppress_container_edge(group.box, false);
                }
            }
        }
    }
    for (auto& entry : placed) entry.box->border_scale = collapsed ? 0.5f : 1.0f;

    // 3. Column widths. A spanning cell distributes its requirement over the
    //    columns it covers instead of demanding one wide column. In the fixed
    //    algorithm (CSS 2.1 17.5.2.1) the first row decides: a cell or column
    //    with a specified width sets its column, and the rest of the table's
    //    width is divided equally between the remaining columns. Later rows
    //    never widen a column, and `auto` table width shares the containing
    //    width equally (there is no shrink-wrap in fixed layout here).
    std::vector<float> column_widths;
    // The outside half-bands a collapsed table reserves are part of its
    // border-box (Chromium: box 200 with a 6px collapsed border and a 200px
    // width, p12 — the grid gets 194). A border-box target already paid for
    // them through `h_pb`; a content-box target has to lose them here.
    const float outer_halves = collapsed
        ? (resolved.outer_widths.left + resolved.outer_widths.right) * 0.5f
        : 0.0f;
    std::vector<bool> col_has_fixed(column_count, false);
    std::vector<bool> col_has_percent(column_count, false);
    if (fixed_layout) {
        const float explicit_w = (s.width >= 0.0f)
            ? ((s.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, s.width - h_pb)
                                                      : std::max(0.0f, s.width - outer_halves))
            : -1.0f;
        const float basis_w = (explicit_w >= 0.0f)
            ? explicit_w
            : std::max(0.0f, containing_width - h_pb);
        std::vector<float> widths(column_count, -1.0f);
        for (const auto& col_entry : cols) {
            const ComputedStyle& cs = *col_entry.box->style;
            float col_w = -1.0f;
            if (cs.width >= 0.0f) col_w = cs.width;
            else if (cs.width_percent >= 0.0f && explicit_w >= 0.0f) {
                col_w = explicit_w * cs.width_percent / 100.0f;
            }
            if (col_w < 0.0f) continue;
            for (std::size_t c = col_entry.first_col;
                 c < col_entry.first_col + col_entry.span && c < column_count; ++c) {
                widths[c] = std::max(widths[c], col_w);
            }
        }
        for (const auto& entry : placed) {
            if (entry.row != 0) continue;
            const ComputedStyle& es = *entry.box->style;
            const float spacing = horizontal_spacing(*entry.box) + es.margin.left + es.margin.right;
            float required = -1.0f;
            const float width_extra = es.box_sizing == BoxSizing::BorderBox
                ? es.margin.left + es.margin.right : spacing;
            if (es.width >= 0.0f) required = es.width + width_extra;
            else if (es.width_percent >= 0.0f && explicit_w >= 0.0f) {
                required = explicit_w * es.width_percent / 100.0f + width_extra;
            }
            if (required < 0.0f) continue;
            if (entry.colspan == 1) {
                widths[entry.col] = std::max(widths[entry.col], required);
            } else {
                // A spanning cell with a width divides its share evenly; an
                // already-specified column keeps the larger of the two.
                const float share = required / static_cast<float>(entry.colspan);
                for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                    widths[c] = std::max(widths[c], share);
                }
            }
        }
        float used_sum = 0.0f;
        std::size_t unspecified = 0;
        for (const float w : widths) {
            if (w >= 0.0f) used_sum += w;
            else ++unspecified;
        }
        const float available = std::max(0.0f, basis_w - grid_spacing_x * static_cast<float>(column_count + 1));
        if (unspecified > 0) {
            const float share = std::max(0.0f, available - used_sum) / static_cast<float>(unspecified);
            for (float& w : widths) {
                if (w < 0.0f) w = share;
            }
        } else if (explicit_w >= 0.0f && column_count > 0 && available > used_sum) {
            if (used_sum > 0.0f) {
                const float scale = available / used_sum;
                for (float& w : widths) w *= scale;
            } else {
                const float share = available / static_cast<float>(column_count);
                for (float& w : widths) w = share;
            }
        }
        column_widths = std::move(widths);
    } else {
    column_widths.assign(column_count, 0.0f);
    for (const auto& col_entry : cols) {
        const ComputedStyle& cs = *col_entry.box->style;
        for (std::size_t c = col_entry.first_col;
             c < col_entry.first_col + col_entry.span && c < column_count; ++c) {
            if (cs.width >= 0.0f) {
                col_has_fixed[c] = true;
                if (s.width < 0.0f) column_widths[c] = std::max(column_widths[c], cs.width);
            }
            if (cs.width_percent >= 0.0f) col_has_percent[c] = true;
        }
    }
    for (const auto& entry : placed) {
        const auto& cell = entry.box;
        const ComputedStyle& cs = *cell->style;
        const float cell_spacing = horizontal_spacing(*cell) + cs.margin.left + cs.margin.right;
        const float width_extra = cs.box_sizing == BoxSizing::BorderBox
            ? cs.margin.left + cs.margin.right : cell_spacing;
        const float content_floor = min_content_width(*cell, 0.0f, true) +
                                    cs.margin.left + cs.margin.right;
        const float requirement = (cs.width >= 0.0f)
                                      ? std::max(cs.width + width_extra, content_floor)
                                      : min_content_width(*cell, 0.0f) +
                                            cs.margin.left + cs.margin.right;
        if (entry.colspan == 1) {
            column_widths[entry.col] = std::max(column_widths[entry.col], requirement);
            if (cs.width >= 0.0f) col_has_fixed[entry.col] = true;
            if (cs.width_percent >= 0.0f) col_has_percent[entry.col] = true;
        } else {
            float span_have = 0.0f;
            for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                span_have += column_widths[c];
            }
            span_have += spacing_x * static_cast<float>(entry.colspan - 1);
            if (requirement > span_have) {
                const float extra = (requirement - span_have) / static_cast<float>(entry.colspan);
                for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                    column_widths[c] += extra;
                }
            }
        }
    }
    if (s.width >= 0.0f && column_count > 0 && !cols.empty()) {
        std::vector<float> col_pref = column_widths;
        for (const auto& col_entry : cols) {
            const ComputedStyle& cs = *col_entry.box->style;
            if (cs.width >= 0.0f) {
                for (std::size_t c = col_entry.first_col;
                     c < col_entry.first_col + col_entry.span && c < column_count; ++c) {
                    col_pref[c] = std::max(col_pref[c], cs.width);
                }
            }
        }
        float min_total = grid_spacing_x * static_cast<float>(column_count + 1);
        float growth = 0.0f;
        for (std::size_t c = 0; c < column_count; ++c) {
            min_total += column_widths[c];
            growth += col_pref[c] - column_widths[c];
        }
        if (growth > 0.0f) {
            const float target = std::max(0.0f, (s.box_sizing == BoxSizing::BorderBox)
                                                     ? s.width - h_pb
                                                     : s.width - outer_halves);
            const float extra = std::max(0.0f, std::min(min_total + growth, target) - min_total);
            for (std::size_t c = 0; c < column_count; ++c) {
                column_widths[c] += extra * (col_pref[c] - column_widths[c]) / growth;
            }
        }
    }

    }

    // 3b. CSS 2.1 §17.5.2.2: compute max-content column widths for automatic
    //     table layout. An `auto`-width table expands toward them within the
    //     containing block; a definite-width table uses them when distributing
    //     surplus space across auto columns in step 4.
    std::vector<float> column_max;
    if (!fixed_layout && column_count > 0) {
        column_max.assign(column_count, 0.0f);
        for (const auto& entry : placed) {
            const auto& cell = entry.box;
            const ComputedStyle& cs = *cell->style;
            const float cell_spacing = horizontal_spacing(*cell) + cs.margin.left + cs.margin.right;
            const float width_extra = cs.box_sizing == BoxSizing::BorderBox
                ? cs.margin.left + cs.margin.right : cell_spacing;
            const float requirement = (cs.width >= 0.0f)
                                          ? cs.width + width_extra
                                          : max_content_width(*cell, 0.0f) +
                                                cs.margin.left + cs.margin.right;
            if (entry.colspan == 1) {
                column_max[entry.col] = std::max(column_max[entry.col], requirement);
            } else {
                float span_have = 0.0f;
                for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                    span_have += column_max[c];
                }
                span_have += spacing_x * static_cast<float>(entry.colspan - 1);
                if (requirement > span_have) {
                    const float extra = (requirement - span_have) / static_cast<float>(entry.colspan);
                    for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                        column_max[c] += extra;
                    }
                }
            }
        }
        for (std::size_t c = 0; c < column_count; ++c) {
            column_max[c] = std::max(column_max[c], column_widths[c]);
        }
        if (s.width < 0.0f) {
            float min_total = spacing_x * static_cast<float>(column_count + 1);
            float growth = 0.0f;
            for (std::size_t c = 0; c < column_count; ++c) {
                min_total += column_widths[c];
                growth += column_max[c] - column_widths[c];
            }
            if (growth > 0.0f) {
                const float available = std::max(0.0f, containing_width - h_pb);
                const float extra = std::max(0.0f, std::min(min_total + growth, available) - min_total);
                for (std::size_t c = 0; c < column_count; ++c) {
                    column_widths[c] += extra * (column_max[c] - column_widths[c]) / growth;
                }
            }
        }
    }

    auto grid_width = [&]() {
        if (column_count == 0) return 0.0f;
        float total = grid_spacing_x * static_cast<float>(column_count + 1);
        for (float width : column_widths) total += width;
        return total;
    };

    float total = grid_width();

    // 4. An explicit table width settles percentage widths first and then
    //    distributes any remaining surplus: to `auto` columns first (growing
    //    to `max-content` then proportionally, or equally if empty), otherwise
    //    proportionally across fixed columns (or percent columns if only percent
    //    columns exist).
    if (s.width >= 0.0f) {
        const float target = std::max(0.0f, (s.box_sizing == BoxSizing::BorderBox)
                                                 ? s.width - h_pb
                                                 : s.width - outer_halves);
        if (!fixed_layout && column_count > 0) {
            const float col_target = std::max(0.0f, target - grid_spacing_x * static_cast<float>(column_count + 1));
            for (const auto& col_entry : cols) {
                const ComputedStyle& cs = *col_entry.box->style;
                if (cs.width_percent < 0.0f) continue;
                const float required = col_target * cs.width_percent / 100.0f;
                for (std::size_t c = col_entry.first_col;
                     c < col_entry.first_col + col_entry.span && c < column_count; ++c) {
                    column_widths[c] = std::max(column_widths[c], required);
                }
            }
            for (auto& entry : placed) {
                if (entry.box->style->width_percent < 0.0f) continue;
                const float required = col_target * entry.box->style->width_percent / 100.0f;
                float span_have = 0.0f;
                for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                    span_have += column_widths[c];
                }
                if (required > span_have) {
                    const float extra = (required - span_have) / static_cast<float>(entry.colspan);
                    for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                        column_widths[c] += extra;
                    }
                }
            }
            total = grid_width();
            if (target > total) {
                float surplus = target - total;
                std::vector<std::size_t> auto_cols;
                std::vector<std::size_t> fixed_cols;
                std::vector<std::size_t> all_cols;
                for (std::size_t c = 0; c < column_count; ++c) {
                    all_cols.push_back(c);
                    if (!col_has_fixed[c] && !col_has_percent[c]) auto_cols.push_back(c);
                    else if (col_has_fixed[c] && !col_has_percent[c]) fixed_cols.push_back(c);
                }
                if (!auto_cols.empty()) {
                    float auto_growth = 0.0f;
                    for (std::size_t c : auto_cols) {
                        auto_growth += std::max(0.0f, column_max[c] - column_widths[c]);
                    }
                    if (auto_growth > 0.0f) {
                        const float step = std::min(surplus, auto_growth);
                        for (std::size_t c : auto_cols) {
                            column_widths[c] += step * std::max(0.0f, column_max[c] - column_widths[c]) / auto_growth;
                        }
                        surplus -= step;
                    }
                    if (surplus > 0.0f) {
                        float auto_max_sum = 0.0f;
                        for (std::size_t c : auto_cols) auto_max_sum += column_max[c];
                        if (auto_max_sum > 0.0f) {
                            for (std::size_t c : auto_cols) {
                                column_widths[c] += surplus * (column_max[c] / auto_max_sum);
                            }
                        } else {
                            const float share = surplus / static_cast<float>(auto_cols.size());
                            for (std::size_t c : auto_cols) column_widths[c] += share;
                        }
                    }
                } else {
                    const auto& expand = !fixed_cols.empty() ? fixed_cols : all_cols;
                    float cur_sum = 0.0f;
                    for (std::size_t c : expand) cur_sum += column_widths[c];
                    if (cur_sum > 0.0f) {
                        for (std::size_t c : expand) {
                            column_widths[c] += surplus * (column_widths[c] / cur_sum);
                        }
                    } else {
                        const float share = surplus / static_cast<float>(expand.size());
                        for (std::size_t c : expand) column_widths[c] += share;
                    }
                }
                total = target;
            }
        } else if (column_count == 0) {
            total = std::max(total, target);
        }
    } else if (!fixed_layout) {
        // 4b. For `width: auto` tables, percentage cell widths resolve against
        //     the table's measured width (CSS 2.1 §17.5.2).
        float percent_total = total;
        for (auto& entry : placed) {
            if (entry.box->style->width_percent < 0.0f) continue;
            const float required = percent_total * entry.box->style->width_percent / 100.0f;
            float span_have = 0.0f;
            for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                span_have += column_widths[c];
            }
            if (required > span_have) {
                const float extra = (required - span_have) / static_cast<float>(entry.colspan);
                for (std::size_t c = entry.col; c < entry.col + entry.colspan && c < column_count; ++c) {
                    column_widths[c] += extra;
                }
                percent_total += required - span_have;
            }
        }
        total = grid_width();
    }

    // 4c. Captions are block-level children stacked above or below the grid
    //     (CSS 2.1 §17.4). In automatic layout, an explicitly sized caption
    //     wider than the grid grows the columns proportionally, as Chromium
    //     does. CSS 2.1 leaves automatic table layout to the user agent; using
    //     existing column widths as weights keeps their relative sizing and
    //     lets the usual span and direction logic place the grid.
    float caption_extent = total;
    for (const auto* caps_ptr : {&top_captions, &bottom_captions}) {
        for (const auto& cap : *caps_ptr) {
            const ComputedStyle& cs = *cap->style;
            if (cs.width < 0.0f) continue;
            const float cap_w = cs.width + horizontal_spacing(*cap) +
                                cs.margin.left + cs.margin.right;
            caption_extent = std::max(caption_extent, cap_w);
        }
    }
    const float grid_extent_before_caption = grid_width();
    const bool automatic_caption_widens_grid =
        !fixed_layout &&
        caption_extent > grid_extent_before_caption;
    if (automatic_caption_widens_grid) {
        const float spacing_extent = grid_spacing_x * static_cast<float>(column_count + 1);
        const float target_columns_extent = std::max(0.0f, caption_extent - spacing_extent);
        float columns_extent = 0.0f;
        for (const float width : column_widths) columns_extent += width;
        if (columns_extent > 0.0f) {
            const float scale = target_columns_extent / columns_extent;
            for (float& width : column_widths) width *= scale;
        } else if (!column_widths.empty()) {
            const float share = target_columns_extent /
                                static_cast<float>(column_widths.size());
            std::fill(column_widths.begin(), column_widths.end(), share);
        }
    }
    total = caption_extent;
    // The caption spans the table's border box: under collapsed borders the
    // outside halves are part of it (Chromium: a 300px table with a 2px
    // collapsed border gives its caption 300.0 where the grid alone is
    // 298.0). A separate-bordered table reaches the same number the other
    // way round -- its content box here is Chromium's border box, which is
    // the table-width row, not this one.
    const float caption_basis = total + outer_halves;
    float caption_top = 0.0f;
    float caption_bottom = 0.0f;
    for (auto& cap : top_captions) {
        cap->width_basis_override = caption_basis;
        cap->layout(caption_basis);
        caption_top += cap->dimensions.margin_box().height;
    }
    for (auto& cap : bottom_captions) {
        cap->width_basis_override = caption_basis;
        cap->layout(caption_basis);
        caption_bottom += cap->dimensions.margin_box().height;
    }

    dimensions.content.width = total;
    const float grid_origin_x = dimensions.content.x;

    // 5. Lay the cells out with the width of the columns they span. Every cell
    //    fills its assigned column span rather than clamping back to its own
    //    declared width (CSS 2.1 §17.5.2).
    for (const auto& entry : placed) {
        entry.box->ignore_own_width = true;
    }
    //
    //    through layout() rather than layout_table_cell(): only layout()
    //    copies margin/padding/border from the computed style onto the box.
    //    Percentage lengths inside a cell are relative to the table, so give
    //    the cell that basis before it resolves them.
    auto column_left = [&](std::size_t c) {
        float x = spacing_x;
        for (std::size_t i = 0; i < c && i < column_count; ++i) {
            x += column_widths[i] + spacing_x;
        }
        if (!rtl || c >= column_count) return x;
        // Column indices follow source order, so in an RTL table their visual
        // left edges are the mirrored positions within the grid.
        return grid_width() - x - column_widths[c];
    };
    auto span_width = [&](std::size_t c, std::size_t span) {
        float width = 0.0f;
        for (std::size_t i = c; i < c + span && i < column_count; ++i) width += column_widths[i];
        if (span > 1) width += spacing_x * static_cast<float>(span - 1);
        return width;
    };

    for (auto& entry : placed) {
        entry.box->width_basis_override = total;
        entry.box->layout(span_width(entry.col, entry.colspan));
    }

    // 6. Row heights: single-row cells first, then rowspan cells grow the last
    //    row they cover if they need more room than the rows already provide.
    std::vector<float> row_heights(row_count, 0.0f);
    for (const auto& entry : placed) {
        if (entry.rowspan == 1) {
            row_heights[entry.row] =
                std::max(row_heights[entry.row], entry.box->dimensions.margin_box().height);
        }
    }
    for (const auto& entry : placed) {
        if (entry.rowspan <= 1) continue;
        float available = spacing_y * static_cast<float>(entry.rowspan - 1);
        for (std::size_t r = entry.row; r < entry.row + entry.rowspan && r < row_count; ++r) {
            available += row_heights[r];
        }
        const float needed = entry.box->dimensions.margin_box().height;
        if (needed > available) {
            row_heights[entry.row + entry.rowspan - 1] += needed - available;
        }
    }

    std::vector<float> row_top(row_count, 0.0f);
    float y_cursor = caption_top + grid_spacing_y;
    for (std::size_t r = 0; r < row_count; ++r) {
        row_top[r] = y_cursor;
        y_cursor += row_heights[r] + grid_spacing_y;
    }

    // 7. Position the cells. Every cell stretches to cover the full height of
    //    the row (or spanned rows) it occupies (CSS 2.1 §17.5.3).
    for (auto& entry : placed) {
        const auto& cell = entry.box;
        const std::size_t visual_start_col = rtl
            ? entry.col + entry.colspan - 1
            : entry.col;
        const float new_x = grid_origin_x + column_left(visual_start_col) +
                            cell->dimensions.margin.left + cell->dimensions.border.left +
                            cell->dimensions.padding.left;
        const float new_y = dimensions.content.y + row_top[entry.row] +
                            cell->dimensions.margin.top + cell->dimensions.border.top +
                            cell->dimensions.padding.top;
        cell->shift_position(new_x - cell->dimensions.content.x, new_y - cell->dimensions.content.y);

        float spanned = spacing_y * static_cast<float>(entry.rowspan - 1);
        for (std::size_t r = entry.row; r < entry.row + entry.rowspan && r < row_count; ++r) {
            spanned += row_heights[r];
        }
        const float current = cell->dimensions.margin_box().height;
        if (spanned > current) cell->dimensions.content.height += spanned - current;
    }

    // Internal cell borders use half of the resolved width on each adjacent
    // cell. A perimeter edge has only one cell, so let it paint the full
    // winning width around the grid line; the table box reserves its outside
    // half above without painting a second copy.
    if (collapsed) {
        for (std::size_t i = 0; i < placed.size(); ++i) {
            const auto& entry = placed[i];
            auto& border = entry.box->dimensions.border;
            if (resolved.outer_edges_resolved[0] && entry.row == 0) {
                border.top = resolved.widths[i].top;
            }
            if (resolved.outer_edges_resolved[1] &&
                (rtl ? entry.col == 0 : entry.col + entry.colspan == column_count)) {
                border.right = resolved.widths[i].right;
            }
            if (resolved.outer_edges_resolved[2] && entry.row + entry.rowspan == row_count) {
                border.bottom = resolved.widths[i].bottom;
            }
            if (resolved.outer_edges_resolved[3] &&
                (rtl ? entry.col + entry.colspan == column_count : entry.col == 0)) {
                border.left = resolved.widths[i].left;
            }
        }
    }

    // The bands get their rectangles here, where the table's final box —
    // grid plus the reserved outside halves — is known. Each band is centred
    // on its line across the cross axis and spans its segment along the line,
    // extended at each end by half the perpendicular band that crosses there:
    // both bands then cover the corner square, and the origin order decides
    // who keeps it (Chromium: p4's red top over the table's black left, p10's
    // red cell left over the table's black top, p17's red cell left over the
    // row's green top).
    std::vector<LayoutBox::CollapsedBand> collapsed_bands;
    LayoutBox::set_collapsed_bands(this, {});
    if (collapsed) {
        const float grid_bottom_offset = row_top.empty()
            ? 0.0f
            : row_top.back() + row_heights.back() + grid_spacing_y;
        auto h_line_y = [&](std::size_t r) {
            return dimensions.content.y +
                   (r < row_count ? row_top[r] : grid_bottom_offset);
        };
        auto v_line_x = [&](std::size_t c) {
            float offset = 0.0f;
            for (std::size_t i = 0; i < c && i < column_widths.size(); ++i) {
                offset += column_widths[i];
            }
            return grid_origin_x + (rtl ? grid_width() - offset : offset);
        };
        // Which band keeps a joint square is Chromium's TableCollapsedEdge
        // question, asked at each end of each band: the two bands along the
        // line and the two across it are compared — width first, then
        // style, then the source's box order (origin, then tree index
        // within it) — and the band keeps the joint when its own side is
        // not beaten. A keeper reaches over the square by half the winning
        // crossing band's width; a loser stops at the square's edge. Where
        // both sides of a tie reach (equal width, style and box), the grid
        // order sorted above decides who is seen: the vertical band at an
        // interior crossing, the horizontal at the leading corner, the
        // vertical at the trailing corner. The crossing band measured is
        // the one standing at that end of the segment, not the widest
        // anywhere on the line (p2row, p5).
        std::map<std::pair<std::size_t, std::size_t>, std::size_t> h_at, v_at;
        for (std::size_t bi = 0; bi < resolved.bands.size(); ++bi) {
            const auto& band = resolved.bands[bi];
            if (band.vertical) v_at[{band.line, band.segment}] = bi;
            else h_at[{band.line, band.segment}] = bi;
        }
        auto style_rank = [](BorderStyle style) {
            switch (style) {
                case BorderStyle::Double: return 8;
                case BorderStyle::Solid: return 7;
                case BorderStyle::Dashed: return 6;
                case BorderStyle::Dotted: return 5;
                case BorderStyle::Ridge: return 4;
                case BorderStyle::Outset: return 3;
                case BorderStyle::Groove: return 2;
                case BorderStyle::Inset: return 1;
                case BorderStyle::Hidden: return 9;
                case BorderStyle::None: return 0;
            }
            return 0;
        };
        auto paints = [](const ResolvedBand* x) {
            return x && x->style != BorderStyle::None &&
                   x->style != BorderStyle::Hidden &&
                   collapsed_border_width(x->width) > 0.0f;
        };
        // Chromium's TableCollapsedEdge::CompareForPaint: 1 when `a` takes
        // the joint, -1 when `b` does, 0 on a tie; a band that does not
        // paint never takes it.
        auto compare = [&](const ResolvedBand* a, const ResolvedBand* b) -> int {
            if (a == b) return 0;
            const bool pa = paints(a), pb = paints(b);
            if (!pa && !pb) return 0;
            if (!pa) return -1;
            if (!pb) return 1;
            const float wa = collapsed_border_width(a->width);
            const float wb = collapsed_border_width(b->width);
            if (wa != wb) return wa > wb ? 1 : -1;
            const int sa = style_rank(a->style), sb = style_rank(b->style);
            if (sa != sb) return sa > sb ? 1 : -1;
            if (a->origin != b->origin) return a->origin > b->origin ? 1 : -1;
            if (a->box_index != b->box_index) {
                return a->box_index < b->box_index ? 1 : -1;
            }
            return 0;
        };
        auto h_find = [&](std::size_t line, std::size_t seg) -> const ResolvedBand* {
            const auto it = h_at.find({line, seg});
            return it == h_at.end() ? nullptr : &resolved.bands[it->second];
        };
        auto v_find = [&](std::size_t boundary, std::size_t span) -> const ResolvedBand* {
            const auto it = v_at.find({boundary, span});
            return it == v_at.end() ? nullptr : &resolved.bands[it->second];
        };
        // One joint of one band: the flanks along the line (i1, i2) and
        // across it (b1, b2), with this band itself in its own slot. True
        // when the band keeps the joint; the float is the half-width it
        // reaches over it.
        auto joint = [&](const ResolvedBand* i1, const ResolvedBand* i2,
                         const ResolvedBand* b1, const ResolvedBand* b2,
                         bool vertical_edge, bool is_start) -> std::pair<bool, float> {
            const int ic = compare(i1, i2);
            const int bc = compare(b1, b2);
            const ResolvedBand* iw = ic == 1 ? i1 : i2;
            const ResolvedBand* bw = bc == 1 ? b1 : b2;
            const int ivb = compare(iw, bw);
            bool win;
            float reach;
            if (vertical_edge) {
                win = is_start ? (ivb != 1 && bc != 1) : (ivb != 1 && bc != -1);
                reach = paints(iw) ? collapsed_border_width(iw->width) * 0.5f : 0.0f;
            } else {
                win = is_start ? (ivb != -1 && ic != 1) : (ivb != -1 && ic != -1);
                reach = paints(bw) ? collapsed_border_width(bw->width) * 0.5f : 0.0f;
            }
            return {win, reach};
        };
        const float dir = rtl ? -1.0f : 1.0f;
        for (const auto& band : resolved.bands) {
            Rect rect;
            if (!band.vertical) {
                const ResolvedBand* self = &band;
                const std::size_t line = band.line;
                const std::size_t seg = band.segment;
                const auto start = joint(seg > 0 ? h_find(line, seg - 1) : nullptr,
                                         self,
                                         line > 0 ? v_find(seg, line - 1) : nullptr,
                                         v_find(seg, line), false, true);
                const auto end = joint(self, h_find(line, seg + 1),
                                       line > 0 ? v_find(seg + 1, line - 1) : nullptr,
                                       v_find(seg + 1, line), false, false);
                const float start_line = v_line_x(seg);
                const float end_line = v_line_x(seg + 1);
                const float start_edge = start.first ? start_line - dir * start.second
                                                     : start_line + dir * start.second;
                const float end_edge = end.first ? end_line + dir * end.second
                                                 : end_line - dir * end.second;
                const float lo = std::min(start_edge, end_edge);
                const float hi = std::max(start_edge, end_edge);
                const bool inverted = dir > 0 ? start_edge > end_edge
                                              : start_edge < end_edge;
                const float y = h_line_y(line) - band.width * 0.5f;
                const float length = inverted ? 0.0f
                                              : std::max(band.width, hi - lo);
                rect = Rect{lo, y, length, band.width};
            } else {
                const ResolvedBand* self = &band;
                const std::size_t boundary = band.line;
                const std::size_t span = band.segment;
                const auto start = joint(boundary > 0 ? h_find(span, boundary - 1) : nullptr,
                                         h_find(span, boundary),
                                         span > 0 ? v_find(boundary, span - 1) : nullptr,
                                         self, true, true);
                const auto end = joint(boundary > 0 ? h_find(span + 1, boundary - 1) : nullptr,
                                       h_find(span + 1, boundary),
                                       self, v_find(boundary, span + 1), true, false);
                const float start_line = h_line_y(span);
                const float end_line = h_line_y(span + 1);
                const float start_edge = start.first ? start_line - start.second
                                                     : start_line + start.second;
                const float end_edge = end.first ? end_line + end.second
                                                 : end_line - end.second;
                const float lo = std::min(start_edge, end_edge);
                const float hi = std::max(start_edge, end_edge);
                const bool inverted = start_edge > end_edge;
                const float x = v_line_x(boundary) - band.width * 0.5f;
                const float length = inverted ? 0.0f
                                              : std::max(band.width, hi - lo);
                rect = Rect{x, lo, band.width, length};
            }
            collapsed_bands.push_back(LayoutBox::CollapsedBand{
                rect, band.color, band.style, band.width, band.vertical});
        }
        // Chromium runs the wider of two crossing borders continuously
        // through the junction: a strictly narrower band is clipped where a
        // wider perpendicular band crosses it (the 6px table side stays
        // whole through a 2px interior row border at a T-junction — the 24
        // pixels the landing session sent back). The joint logic above
        // already stops a loser at the square's edge, so this pass finds
        // nothing on the ties; it stays for the bands whose bodies overlap
        // without a joint between them, which p4, p10 and p17 hold.
        const auto bands_overlap = [](const Rect& a, const Rect& b) {
            return a.x < b.x + b.width && b.x < a.x + a.width &&
                   a.y < b.y + b.height && b.y < a.y + a.height;
        };
        const std::vector<LayoutBox::CollapsedBand> original = collapsed_bands;
        std::vector<LayoutBox::CollapsedBand> uncut;
        uncut.reserve(original.size());
        for (std::size_t i = 0; i < original.size(); ++i) {
            const auto& band = original[i];
            // The spans along the band's long axis that a strictly wider
            // perpendicular band takes out of it.
            std::vector<std::pair<float, float>> cuts;
            for (std::size_t j = 0; j < original.size(); ++j) {
                if (i == j) continue;
                const auto& other = original[j];
                if (band.vertical == other.vertical) continue;
                if (other.width <= band.width) continue;
                if (!bands_overlap(band.rect, other.rect)) continue;
                if (!band.vertical) {
                    cuts.push_back({other.rect.x,
                                    other.rect.x + other.rect.width});
                } else {
                    cuts.push_back({other.rect.y,
                                    other.rect.y + other.rect.height});
                }
            }
            if (cuts.empty()) {
                uncut.push_back(band);
                continue;
            }
            std::sort(cuts.begin(), cuts.end());
            float pos = band.vertical ? band.rect.y : band.rect.x;
            const float end = band.vertical
                ? band.rect.y + band.rect.height
                : band.rect.x + band.rect.width;
            std::vector<std::pair<float, float>> pieces;
            for (const auto& cut : cuts) {
                if (cut.first > pos) {
                    pieces.push_back({pos, std::min(cut.first, end)});
                }
                pos = std::max(pos, cut.second);
                if (pos >= end) break;
            }
            if (pos < end) pieces.push_back({pos, end});
            for (const auto& piece : pieces) {
                const float length = piece.second - piece.first;
                if (length <= 0.0f) continue;
                Rect rect = band.rect;
                if (!band.vertical) {
                    rect.x = piece.first;
                    rect.width = length;
                } else {
                    rect.y = piece.first;
                    rect.height = length;
                }
                uncut.push_back(LayoutBox::CollapsedBand{
                    rect, band.color, band.style, band.width, band.vertical});
            }
        }
        collapsed_bands = std::move(uncut);
        LayoutBox::set_collapsed_bands(this, std::move(collapsed_bands));
    }

    // Row and row-group boxes cover the grid, but not the outside border
    // spacing at the table's left and right edges.
    const float row_grid_x = grid_origin_x + grid_spacing_x;
    const float row_grid_width = column_count > 0
        ? std::max(0.0f, grid_width() - 2.0f * grid_spacing_x)
        : total;
    for (std::size_t r = 0; r < row_count; ++r) {
        if (!row_boxes[r]) continue;
        auto& row = row_boxes[r];
        row->dimensions.content.x = row_grid_x;
        row->dimensions.content.y = dimensions.content.y + row_top[r];
        row->dimensions.content.width = row_grid_width;
        row->dimensions.content.height = row_heights[r];
        row->dimensions.margin = row->style->margin;
        row->dimensions.padding = row->style->padding;
        row->dimensions.border = used_border(row->style->border_width, row->style->border_style);
    }

    for (const auto& group : row_groups) {
        auto& gb = group.box;
        gb->dimensions.margin = gb->style->margin;
        gb->dimensions.padding = gb->style->padding;
        gb->dimensions.border = used_border(gb->style->border_width, gb->style->border_style);
        gb->dimensions.content.x = row_grid_x;
        gb->dimensions.content.width = row_grid_width;
        if (group.last_row > group.first_row) {
            const float top = row_top[group.first_row];
            const float bottom = row_top[group.last_row - 1] + row_heights[group.last_row - 1];
            gb->dimensions.content.y = dimensions.content.y + top;
            gb->dimensions.content.height = std::max(0.0f, bottom - top);
        } else {
            const float top = group.first_row > 0
                ? (row_top[group.first_row - 1] + row_heights[group.first_row - 1])
                : caption_top;
            gb->dimensions.content.y = dimensions.content.y + top;
            gb->dimensions.content.height = 0.0f;
        }
    }

    // CSS 2.1 §17.5.1: column groups and columns span the vertical rows region
    // across their assigned columns so transparent cells/rows expose their
    // backgrounds above the table background.
    const float grid_top = row_count > 0 ? row_top.front() : caption_top;
    const float grid_bottom = row_count > 0 ? (row_top.back() + row_heights.back()) : caption_top;
    const float grid_height = std::max(0.0f, grid_bottom - grid_top);
    auto place_column_box = [&](const ColumnSpan& entry) {
        auto& cb = entry.box;
        cb->dimensions.margin = EdgeSizes(0.0f);
        cb->dimensions.padding = EdgeSizes(0.0f);
        cb->dimensions.border = EdgeSizes(0.0f);
        const std::size_t start = entry.first_col;
        const std::size_t end = std::min(entry.first_col + entry.span, column_count);
        if (start < end && grid_height > 0.0f) {
            const std::size_t visual_start_col = rtl ? end - 1 : start;
            cb->dimensions.content.x = grid_origin_x + column_left(visual_start_col);
            cb->dimensions.content.y = dimensions.content.y + grid_top;
            cb->dimensions.content.width = span_width(start, end - start);
            cb->dimensions.content.height = grid_height;
        } else {
            cb->dimensions.content = Rect(dimensions.content.x, dimensions.content.y, 0.0f, 0.0f);
        }
    };
    for (const auto& cg : col_groups) place_column_box(cg);
    for (const auto& col : cols) place_column_box(col);

    // 8. Height: explicit, or the grid's own height, plus the bottom
    //    captions. The rows region stays whatever it was; the captions sit
    //    outside it (CSS 2.1 17.4.1).
    // CSS 2.1 §17.5.3: the table's height is the greater of the specified
    // height and the minimum its rows need, so a specified height never
    // compresses the rows region (and a `height: 0` table still measures its
    // rows).
    float content_height = y_cursor;
    if (s.height >= 0.0f) {
        const float explicit_height = (s.box_sizing == BoxSizing::BorderBox)
                                           ? std::max(0.0f, s.height - v_pb)
                                           : s.height;
        content_height = std::max(content_height, explicit_height);
    }
    dimensions.content.height = content_height + caption_bottom;

    // Position the captions as the block boxes they are: the margin box
    // starts where the flow puts it, and the border box follows by exactly
    // the margin, border and padding it holds (Chromium: a `border: 1px`
    // caption below a 300px table reads x 0.0, y 23.0 where anchoring the
    // content box read -1.0, 22.0; `margin: 5px 7px; padding: 2px 3px`
    // reads 7.0, 133.0 against -4.0, 125.0; a top caption on a 1px-bordered
    // table starts at the table's border-box top, 0.0, not its content
    // top, 1.0). The left and the top edge are the table's border box --
    // the content edge inset by the border, or by the outside half of a
    // collapsed one -- and a bottom caption's margin box starts at the
    // rows region's bottom, where the flow leaves it.
    const float table_edge_x = dimensions.content.x -
        (collapsed ? resolved.outer_widths.left * 0.5f : dimensions.border.left);
    const float table_edge_y = dimensions.content.y -
        (collapsed ? resolved.outer_widths.top * 0.5f : dimensions.border.top);
    float top_y = table_edge_y;
    for (auto& cap : top_captions) {
        const ComputedStyle& cs = *cap->style;
        cap->shift_position(
            table_edge_x + cs.margin.left + cs.border_width.left + cs.padding.left -
                cap->dimensions.content.x,
            top_y + cs.margin.top + cs.border_width.top + cs.padding.top -
                cap->dimensions.content.y);
        top_y += cap->dimensions.margin_box().height;
    }
    // Captions sit outside the table grid, and their stack ends at the
    // table's border-box bottom -- the content edge plus the border, or
    // the outside half of a collapsed one (Chromium: a bottom caption on
    // a 1px-bordered table reads y 25.0, its box flush with the table's
    // 46.0, where the grid's bottom alone read 24.0; a 2px collapsed
    // border reads 88.0 against 109.0's edge). `caption_bottom` is the
    // stack's margin-box height; the captions fill it top down.
    const float table_edge_bottom = dimensions.content.y + dimensions.content.height +
        (collapsed ? resolved.outer_widths.bottom * 0.5f : dimensions.border.bottom);
    float bottom_y = table_edge_bottom - caption_bottom;
    for (auto& cap : bottom_captions) {
        const ComputedStyle& cs = *cap->style;
        cap->shift_position(
            table_edge_x + cs.margin.left + cs.border_width.left + cs.padding.left -
                cap->dimensions.content.x,
            bottom_y + cs.margin.top + cs.border_width.top + cs.padding.top -
                cap->dimensions.content.y);
        bottom_y += cap->dimensions.margin_box().height;
    }
}

void LayoutBox::layout_table_row(float containing_width) {
    // A row laid out outside a table behaves like a block.
    layout_block(containing_width);
}

void LayoutBox::layout_table_cell(float containing_width) {
    // A cell is a block that establishes a formatting context of its own.
    layout_block(containing_width);
}

} // namespace litebird
