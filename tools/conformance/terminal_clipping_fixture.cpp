// Tiny terminal-only driver for verify_terminal_clipping.py. The expected cell
// grids and ANSI decoder live on the Python side, not in the renderer.
#include "litebird/render/TerminalRenderer.hpp"
#include <iostream>
#include <limits>
#include <string>

using namespace litebird;

static DrawBorderCommand border(Rect rect, EdgeSizes widths = EdgeSizes(1.0f)) {
    DrawBorderCommand cmd;
    cmd.rect = rect;
    cmd.width = widths;
    cmd.edge_colors = EdgeColors(Color::red(), Color(0, 255, 0), Color::blue(), Color(255, 255, 0));
    return cmd;
}

static DrawTextCommand text(float x, float y, std::string s, Color color = Color::black()) {
    DrawTextCommand cmd;
    cmd.position = Point(x, y);
    cmd.text = std::move(s);
    cmd.color = color;
    return cmd;
}

static DrawShadowCommand shadow(Rect rect, float dx, float dy, Color color) {
    DrawShadowCommand cmd;
    cmd.rect = rect;
    cmd.x_offset = dx;
    cmd.y_offset = dy;
    cmd.color = color;
    return cmd;
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string test = argv[1];
    if (test == "empty_viewport") {
        TerminalRenderer empty(0, 0, 10, 20);
        DisplayList commands;
        commands.add(DrawCanvasCommand{Color::white()});
        commands.add(border(Rect(0, 0, 20, 40)));
        commands.add(text(0, 0, "abc"));
        commands.add(shadow(Rect(0, 0, 20, 40), 0, 0, Color::red()));
        empty.draw_focus_ring(Rect(0, 0, 20, 40));
        std::cout << empty.to_ansi_string(commands);
        return 0;
    }

    TerminalRenderer terminal(5, 4, 10, 20);
    DisplayList commands;
    commands.add(DrawCanvasCommand{Color::white()});

    if (test == "border_exact") {
        commands.add(border(Rect(0, 0, 30, 60)));
    } else if (test == "border_partial") {
        commands.add(border(Rect(-10, -20, 40, 60)));
    } else if (test == "border_offscreen") {
        commands.add(border(Rect(0, -80, 50, 20)));
    } else if (test == "border_encloses_viewport") {
        commands.add(border(Rect(-1000000, -1000000, 2000000, 2000000)));
    } else if (test == "border_clipped") {
        commands.add(PushClipCommand{Rect(10, 20, 30, 40)});
        commands.add(border(Rect(0, 0, 50, 80)));
        commands.add(PopClipCommand{});
    } else if (test == "border_sides") {
        commands.add(border(Rect(0, 0, 30, 60), EdgeSizes(1, 0, 1, 0)));
    } else if (test == "border_clip_visible") {
        commands.add(PushClipCommand{Rect(10, 0, 20, 60)});
        commands.add(border(Rect(0, 0, 40, 60)));
        commands.add(PopClipCommand{});
    } else if (test == "border_transparent") {
        auto cmd = border(Rect(0, 0, 30, 60));
        cmd.edge_colors->top = Color::transparent();
        commands.add(cmd);
    } else if (test == "border_scrolled") {
        terminal.set_scroll(10, 20);
        commands.add(border(Rect(10, 20, 30, 60)));
    } else if (test == "text_clipped") {
        commands.add(PushClipCommand{Rect(10, 20, 20, 20)});
        commands.add(text(0, 20, "ABCDE"));
        commands.add(PopClipCommand{});
    } else if (test == "nested_text_clips") {
        commands.add(PushClipCommand{Rect(0, 0, 40, 80)});
        commands.add(PushClipCommand{Rect(20, 0, 20, 80)});
        commands.add(text(0, 20, "ABCDE"));
        commands.add(PopClipCommand{});
        commands.add(text(0, 40, "12345"));
        commands.add(PopClipCommand{});
    } else if (test == "transformed_clip") {
        commands.add(PushTransformCommand{TransformMatrix2D::translation(10, 20)});
        commands.add(PushClipCommand{Rect(0, 0, 20, 20)});
        commands.add(text(0, 0, "ABCD"));
        commands.add(PopClipCommand{});
        commands.add(PopTransformCommand{});
        commands.add(text(0, 0, "XY"));
    } else if (test == "empty_clip") {
        commands.add(PushClipCommand{Rect(30, 0, -20, 80)});
        commands.add(text(0, 20, "ABCDE"));
        commands.add(border(Rect(0, 0, 50, 80)));
        commands.add(shadow(Rect(0, 0, 50, 80), 0, 0, Color::red()));
        commands.add(PopClipCommand{});
        commands.add(text(0, 0, "OK"));
    } else if (test == "text_negative") {
        commands.add(text(-5, 0, "ABCDE"));
        commands.add(text(0, -5, "WRONG"));
    } else if (test == "text_scrolled") {
        terminal.set_scroll(15, 20);
        commands.add(text(0, 20, "ABCDE"));
    } else if (test == "transparent_text") {
        commands.add(text(0, 0, "GHOST", Color::transparent()));
        commands.add(text(0, 20, "RED", Color(255, 0, 0, 128)));
    } else if (test == "shadow_offset") {
        commands.add(shadow(Rect(10, 20, 20, 20), 10, 0, Color(255, 0, 0, 128)));
    } else if (test == "shadow_clipped") {
        commands.add(PushClipCommand{Rect(30, 20, 10, 20)});
        commands.add(shadow(Rect(10, 20, 20, 20), 10, 0, Color(255, 0, 0, 128)));
        commands.add(PopClipCommand{});
    } else if (test == "shadow_offscreen") {
        commands.add(shadow(Rect(-50, -40, 20, 20), 0, 0, Color::red()));
    } else if (test == "rect_clipped_control") {
        commands.add(PushClipCommand{Rect(10, 20, 20, 20)});
        commands.add(DrawRectCommand{Rect(0, 0, 50, 80), Color::red()});
        commands.add(PopClipCommand{});
    } else if (test == "rounded_clip_corners") {
        // An `overflow: hidden` box with a corner radius, on the scale a
        // terminal needs to show one: a 200x200 box with an 80px radius.
        // A cell is painted when any of its pixels survives the clip (the
        // bitmap renderer keeps a pixel or not, and a cell cannot show a
        // fraction), so the three cells nearest the corner -- the corner
        // cell, the two beside it -- keep no pixel at all and stay blank.
        // Against the renderer before Phase 903, which clipped the bounding
        // rectangle, the whole corner was painted (finding 903).
        commands.add(PushClipCommand{Rect(0, 0, 200, 200), 80.0f});
        commands.add(DrawRectCommand{Rect(0, 0, 50, 80), Color::red()});
        commands.add(PopClipCommand{});
    } else if (test == "rounded_clip_straight_edges") {
        // The same box with no radius: every cell it covers is painted,
        // corners included. That is the answer every case clipped to a
        // rectangle had before Phase 903 -- the control that says the curve
        // is the difference, and not the clipping itself.
        commands.add(PushClipCommand{Rect(0, 0, 200, 200), 0.0f});
        commands.add(DrawRectCommand{Rect(0, 0, 50, 80), Color::red()});
        commands.add(PopClipCommand{});
    } else if (test == "image_scroll_control") {
        terminal.set_scroll(10, 0);
        auto image = std::make_shared<ImageData>();
        image->width = 20;
        image->height = 20;
        for (int y = 0; y < 20; ++y) {
            for (int x = 0; x < 20; ++x) {
                image->pixels.push_back((x < 10 ? Color::red() : Color(0, 255, 0)).to_argb());
            }
        }
        commands.add(DrawImageCommand{Rect(0, 0, 20, 20), image});
    } else if (test == "focus_exact") {
        terminal.draw_focus_ring(Rect(0, 0, 20, 40));
    } else if (test == "focus_partial") {
        terminal.draw_focus_ring(Rect(-10, -20, 40, 60));
    } else if (test == "focus_offscreen") {
        terminal.draw_focus_ring(Rect(0, -80, 50, 20));
    } else if (test == "invalid_geometry") {
        const float inf = std::numeric_limits<float>::infinity();
        const float nan = std::numeric_limits<float>::quiet_NaN();
        commands.add(border(Rect(inf, 0, 20, 20)));
        commands.add(border(Rect(0, 0, 0, 20)));
        commands.add(border(Rect(20, 0, -20, 20)));
        commands.add(shadow(Rect(nan, 0, 20, 20), 0, 0, Color::red()));
        commands.add(shadow(Rect(20, 0, -20, 20), 0, 0, Color::red()));
        commands.add(text(inf, 0, "WRONG"));
        commands.add(text(0, nan, "WRONG"));
        auto invalid_transform = TransformMatrix2D::identity();
        invalid_transform.a = nan;
        commands.add(PushTransformCommand{invalid_transform});
        commands.add(border(Rect(0, 0, 30, 60)));
        commands.add(shadow(Rect(0, 0, 30, 60), 0, 0, Color::red()));
        commands.add(text(0, 0, "Z"));
        commands.add(PushClipCommand{Rect(0, 0, 50, 80)});
        commands.add(PopTransformCommand{});
        commands.add(text(0, 0, "NO")); // the invalid clip stays empty after pop
        commands.add(PopClipCommand{});
        terminal.draw_focus_ring(Rect(0, 0, 0, 20));
    } else if (test == "unicode_latin") {
        // "café résumé": every é is one character in one cell, not two bytes
        // in two cells.
        DisplayList commands;
        commands.add(text(0, 0, "caf\xC3\xA9 r\xC3\xA9sum\xC3\xA9"));
        TerminalRenderer terminal(11, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_wide") {
        // 日本語 is three characters taking two columns each, so only two of
        // them fit in a five-column viewport and both take two cells.
        DisplayList commands;
        commands.add(text(0, 0, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"));
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_combining") {
        // "e" + U+0301 is one grapheme cluster and one cell (UAX #29).
        DisplayList commands;
        commands.add(text(0, 0, "e\xCC\x81" "X"));  // two literals: \x81X would be one escape
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_flags") {
        // Each adjacent pair of Regional_Indicator characters is one flag
        // grapheme and occupies two columns. The letters around the two flags
        // make every boundary and column observable in the decoded grid.
        DisplayList commands;
        commands.add(text(0, 0, "A\xF0\x9F\x87\xAC\xF0\x9F\x87\xAD"
                                "B\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8" "C"));
        TerminalRenderer terminal(7, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_flag_run") {
        // GB12/GB13 pair a run by parity: RI RI / RI RI. In three columns the
        // first flag fits and the second is dropped whole, leaving one blank.
        DisplayList commands;
        commands.add(text(0, 0, "\xF0\x9F\x87\xAC\xF0\x9F\x87\xAD"
                                "\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8"));
        TerminalRenderer terminal(3, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_flag_clipped") {
        // A two-column flag beginning in the final column is not split: both
        // indicators and the following X remain outside the five-column row.
        DisplayList commands;
        commands.add(text(0, 0, "ABCD\xF0\x9F\x87\xAC\xF0\x9F\x87\xADX"));
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_control") {
        // ESC, DEL and the C1 CSI become U+FFFD: they are never written to the
        // stream, but a cell still appears where the page asked for one.
        DisplayList commands;
        commands.add(text(0, 0, "A\x1b" "B\x7f" "C\xC2\x9b" "D"));
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_malformed") {
        // A stray continuation byte and a truncated sequence are each one
        // replacement character, and the walk does not run past either.
        DisplayList commands;
        commands.add(text(0, 0, "A\x80" "B\xE6\x97"));  // the last two bytes are truncated
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_zwj_family") {
        // A ZWJ emoji sequence is one grapheme cluster (GB8/GB10) and two
        // columns, like the pictograph that starts it.
        DisplayList commands;
        commands.add(text(0, 0, "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9"
                                "\xE2\x80\x8D\xF0\x9F\x91\xA7"));
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_zwj_letter") {
        // A ZWJ joins what precedes it; a plain letter after the joiner is a
        // new cell, because GB10 lets only an ExtPict follow a joiner.
        DisplayList commands;
        commands.add(text(0, 0, "a\xE2\x80\x8D" "b"));  // two literals: \x8Db would be one escape
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_hangul") {
        // GB11: U+1100 U+1161 U+11A8 is one cluster; U+1100 after U+11A8 is
        // not. The Hangul jamo are wide, so each cluster takes two columns.
        DisplayList commands;
        commands.add(text(0, 0, "\xE1\x84\x80\xE1\x85\xA1\xE1\x86\xA8\xE1\x84\x80"));
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_prepend") {
        // GB9: U+0600 never breaks before what follows, so it joins the B.
        DisplayList commands;
        commands.add(text(0, 0, "a\xD8\x80" "b"));  // two literals: \x80b would be one escape
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_control_cf") {
        // U+2060 is a Control (GB6): it breaks on both sides, and being a
        // mark it takes no column of its own.
        DisplayList commands;
        commands.add(text(0, 0, "\xE2\x81\xA0" "ab"));  // two literals: \xA0a would be one escape
        TerminalRenderer terminal(5, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_ambiguous") {
        // U+00B1 is East_Asian_Width ambiguous: one column, like the default,
        // and now listed in the width table as the ambiguous class.
        DisplayList commands;
        commands.add(text(0, 0, "\xC2\xB1\xE6\x97\xA5"));
        TerminalRenderer terminal(4, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else if (test == "unicode_ambiguous_wide") {
        // Phase 889: the same row with the terminal in the CJK ambiguous
        // mode (LITEBIRD_TERMINAL_AMBIGUOUS=wide): U+00B1 takes two
        // columns like 日, so the four-column row is exactly the two of
        // them with no blank at the end. The renderer gets the mode from
        // the environment, so this case is the same display list as
        // unicode_ambiguous and a different setting around it.
        DisplayList commands;
        commands.add(text(0, 0, "\xC2\xB1\xE6\x97\xA5"));
        TerminalRenderer terminal(4, 4);
        std::cout << terminal.to_ansi_string(commands);
        return 0;
    } else {
        std::cerr << "unknown case: " << test << '\n';
        return 2;
    }
    std::cout << terminal.to_ansi_string(commands);
}
