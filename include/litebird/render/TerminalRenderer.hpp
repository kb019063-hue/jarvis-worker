#pragma once

#include "litebird/render/PaintCommand.hpp"
#include <iostream>
#include <vector>
#include <string>

namespace litebird {

/// One character cell.
///
/// A cell used to be a `char`, so the terminal view could only ever show ASCII:
/// every byte of a UTF-8 sequence was one cell, and every byte outside
/// `0x20..0x7e` was replaced by `?`. A cell is now one *character* — a code
/// point and everything joined to it — and it carries its own width, because an
/// East Asian character, a paired regional-indicator flag, or a combining
/// sequence does not occupy the same space as an `a`.
struct TerminalCell {
    /// The grapheme cluster this cell draws: one base character and everything
    /// UAX #29's Grapheme_Cluster_Break classes join to it — the marks, the
    /// zero-width joiner's emoji sequences, the Hangul jamo. Empty for a cell
    /// that only carries colour — the second half of a double-width
    /// character, or blank.
    std::string cluster;
    /// The first code point of `cluster`, for a cell that must answer "what
    /// character is this" without parsing the cluster again.
    uint32_t codepoint{0};
    /// How many columns the cluster occupies: 0 for a combining mark that has
    /// joined a neighbour, 1 for an ordinary character, 2 for a wide character
    /// or a paired regional-indicator flag.
    int width{1};
    /// True for the second column of a wide character: the cell holds a space
    /// and exists so the cells after it keep their columns.
    bool continuation{false};
    Color fg{Color::black()};
    Color bg{Color::white()};
    bool bold{false};
};

class TerminalRenderer {
public:
    /// Whether the terminal is in the CJK ambiguous-width mode, read from
    /// the environment (Phase 889): `LITEBIRD_TERMINAL_AMBIGUOUS=wide` says
    /// the terminal gives East_Asian_Width `A` two columns, which is a
    /// terminal setting rather than a page property (Phase 241). Any other
    /// value, or none, is the default most terminals use: one column.
    static bool ambiguous_wide_from_env();

    /// `ambiguous_wide` selects the CJK ambiguous-width mode for this
    /// renderer; it defaults to what the environment says, so the shell
    /// picks the setting up without being told. Phase 241 called the mode
    /// "a terminal setting ... this renderer does not model"; Phase 889
    /// models it here.
    TerminalRenderer(int cols = 80, int rows = 30, float cell_w = 10.0f, float cell_h = 20.0f,
                     bool ambiguous_wide = ambiguous_wide_from_env());

    void set_scroll(float x, float y) { m_scroll_x = x; m_scroll_y = y; }
    float scroll_x() const { return m_scroll_x; }
    float scroll_y() const { return m_scroll_y; }

    void draw_focus_ring(const Rect& rect, Color color = Color(245, 158, 11));

    void render(const DisplayList& display_list, std::ostream& os = std::cout);
    std::string to_ansi_string(const DisplayList& display_list);
    /// Runs the display list's commands into the grid without serializing,
    /// resetting the opacity walk first -- the first half of what
    /// `to_ansi_string(display_list)` does, so marks that belong on top of
    /// the page's ink (the focus ring) can be painted between the two
    /// halves instead of under it (Phase 866).
    void execute(const DisplayList& display_list);
    /// Serializes the grid as it stands -- the second half, with no commands
    /// of its own.
    std::string to_ansi_string();

    /// The terminal width of one grapheme cluster, in columns (0, 1 or 2).
    /// A paired regional-indicator flag is two columns even though either
    /// indicator alone is narrow. With `ambiguous_wide` the terminal is in
    /// the CJK ambiguous mode and East_Asian_Width `A` takes two columns
    /// (Phase 889). Exposed because a page's text is the caller's business
    /// and this is the rule the renderer applies to it.
    static int cluster_width(const std::string& cluster, bool ambiguous_wide = false);

private:
    void execute_command(const PaintCommand& cmd);
    TransformMatrix2D current_transform() const {
        return m_transform_stack.empty() ? TransformMatrix2D::identity() : m_transform_stack.back();
    }

    /// Writes one decoded cluster into the grid at `row`, starting at `col`,
    /// and answers the next free column. The second cell of a wide cluster is
    /// left carrying its colour with no cluster of its own, so the cell to its
    /// right is not overwritten by half a character.
    int place_cluster(int col, int row, const std::string& cluster, Color fg, bool bold);

    int m_cols;
    int m_rows;
    float m_cell_w;
    float m_cell_h;
    /// The terminal's CJK ambiguous-width mode for this renderer (Phase 889),
    /// passed to `cluster_width` wherever the grid is written.
    bool m_ambiguous_wide{false};
    float m_scroll_x{0.0f};
    float m_scroll_y{0.0f};
    std::vector<TerminalCell> m_grid;
    std::vector<TransformMatrix2D> m_transform_stack;
    /// One clip, as `PushClipCommand` named it (Phase 903). The bitmap
    /// renderer has shaped a clip by its `border_radius` since finding 156;
    /// this renderer read the rectangle alone, so an `overflow: hidden` box
    /// with rounded corners admitted the corner cells the pixels clip away.
    /// A zero radius is the plain rectangle every earlier phase clipped to.
    struct ClipRegion {
        Rect rect;
        float radius{0.0f};
    };
    std::vector<ClipRegion> m_clip_stack;
    std::vector<bool> m_opacity_skip_stack;
    int m_skip_depth{0};

    /// True when the terminal cell's centre survives clipping: inside the
    /// rectangle of every enclosing clip and, where one carries a radius,
    /// inside the curve -- the same signed-distance answer the bitmap
    /// renderer's `clip_coverage` gives, asked at a point rather than a
    /// fraction of coverage (a terminal cell is whole or absent).
    bool inside_clip(int col, int row) const;
};

} // namespace litebird
