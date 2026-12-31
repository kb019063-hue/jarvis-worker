#pragma once

#include "litebird/common/Color.hpp"
#include "litebird/common/Geometry.hpp"
#include "litebird/css/StyleResolver.hpp"
#include "litebird/layout/LayoutBox.hpp"
#include <optional>
#include <string>
#include <vector>
#include <variant>
#include <memory>

namespace litebird {

/// The matrix a box is painted with: its transform about its `transform-origin`
/// (CSS Transforms 1 s6), the reference box being its border box, and the
/// default origin the centre. A box with no transform answers the identity.
TransformMatrix2D box_transform_matrix(const LayoutBox& box);

/// Paint the current document's solid canvas across the target viewport.
/// Unlike a box, the canvas does not move with the document scroll transform.
/// Embedded documents render to their own target, so their canvas cannot spill
/// outside the iframe. An enclosing clip, if any, still applies.
struct DrawCanvasCommand {
    Color color;
    std::optional<LinearGradient> gradient{std::nullopt};
    /// A radial-gradient background (Phase 797): the spec is computed
    /// against this command's rectangle at paint time.
    std::optional<RadialGradient> radial_gradient{std::nullopt};
    /// A conic-gradient background (Phase 798): the sweep is computed
    /// against this command's rectangle at paint time.
    std::optional<ConicGradient> conic_gradient{std::nullopt};
};

/// `::backdrop`: a colour over the whole viewport, painted behind an element
/// in the top layer and in front of everything the document drew. The colour
/// is the pseudo-element's computed `background-color` with its `opacity`
/// folded into the alpha; with no style given it is the UA's own
/// `rgba(0, 0, 0, 0.1)` (HTML §15.3.3).
struct DrawBackdropCommand {
    Color color;
};

struct DrawRectCommand {
    Rect rect;
    Color color;
    float border_radius{0.0f};
    std::optional<LinearGradient> gradient{std::nullopt};
    /// A radial-gradient background (Phase 797): the spec is computed
    /// against this command's rectangle at paint time.
    std::optional<RadialGradient> radial_gradient{std::nullopt};
    /// A conic-gradient background (Phase 798): the sweep is computed
    /// against this command's rectangle at paint time.
    std::optional<ConicGradient> conic_gradient{std::nullopt};
};

struct DrawShadowCommand {
    Rect rect;
    float x_offset{0.0f};
    float y_offset{0.0f};
    float blur{0.0f};
    float border_radius{0.0f};
    Color color;
};

/// One `text-decoration-style: wavy` line, as the curve it is. A wave is not a
/// column of rectangles: at a thickness of 1px the amplitude is half a pixel,
/// so a one-pixel sampling staircase collapses to two positions and the line
/// reads as flat, which is what it did until Phase 729. The rasterizer strokes
/// the sine directly, with coverage, so the crests are round at any thickness.
struct DrawWaveCommand {
    /// The line runs from `x` to `x + width`; the wave centre is at `y`, which
    /// is the top edge the flat styles use plus half a thickness.
    float x{0.0f};
    float width{0.0f};
    float y{0.0f};
    /// Peak displacement either side of `y`.
    float amplitude{0.0f};
    /// The distance between crests.
    float period{0.0f};
    float thickness{0.0f};
    Color color;
};

struct DrawBorderCommand {
    Rect rect;
    EdgeSizes width;
    Color color;
    float border_radius{0.0f};
    /// Per-edge `border-style`. Initial value `solid`, so a command built
    /// without it paints as it always did; the outline ring sets all four
    /// edges to `outline-style`.
    EdgeStyles styles{BorderStyle::Solid};
    /// When set, each edge is drawn in its own colour (collapsed tables: the
    /// shared edge belongs to the winning border, colour included).
    std::optional<EdgeColors> edge_colors;
};

struct DrawTextCommand {
    Point position;
    /// A run of a box in a vertical writing mode (Phase 1761): the pen advances
    /// down the page from `position.y`, each glyph is drawn a quarter turn
    /// clockwise, and `position.x` is the line's ascent edge — the side the
    /// baseline is measured back from — rather than its start edge. False for
    /// every run of the horizontal mode.
    bool runs_down{false};
    std::string text;
    Color color;
    float font_size{16.0f};
    int font_weight{400};
    /// The `font-family` list the text was laid out in. Carried through from
    /// the style rather than resolved here, so that painting measures and
    /// draws with exactly the face layout measured with.
    std::string font_family;
    /// `font-style: italic` or `oblique`, carried the same way and for the same
    /// reason: the painter has to draw the face layout measured with, and a
    /// synthesised oblique is a different bitmap of the same glyph.
    bool font_italic{false};
    /// How far a synthesised oblique leans, px of run per px of height above
    /// the baseline -- `tan` of the angle `font-style: oblique <angle>` names,
    /// and `tan(14deg)` for a bare `oblique` (CSS Fonts 4 §2.3). Carried
    /// beside `font_italic` for the same reason: the drawn glyph has to lean by
    /// the angle the style asked for, and the cache holds one bitmap per skew
    /// because the skew changes the ink (Phase 1329).
    float font_oblique_skew{0.25f};
    /// `font-kerning` reduced to the question the painter asks: whether the
    /// face's pair adjustments are applied to this run. Carried rather than
    /// re-resolved for the same reason as the family and the slant — the
    /// painter must draw the text layout measured, and `font-kerning: none`
    /// changes the width of a run, not only its appearance.
    bool font_kerning{true};
    /// `font-stretch` reduced to the `OS/2.usWidthClass` rung (1..9, 5 normal)
    /// the face was chosen by. Carried for the same reason as the family, the
    /// slant and the kerning: layout measured the run with the face this width
    /// class selects, so a painter that chose its own would draw a different
    /// face into the box layout made for this one.
    int font_width_class{5};
    /// Active OpenType ligature flags (`TrueTypeFont::LigatureFlags` /
    /// `FontVariantLigatures` bits: `Common | Contextual` = `normal`).
    uint8_t font_ligatures{0x03u};
    /// `letter-spacing` and `word-spacing` in px, carried for the same reason
    /// as the family, the slant and the kerning flag: layout measured the run
    /// with them, so the painter must move the pen with them, or the last
    /// glyph of a spaced line lands somewhere the box was not sized for.
    float letter_spacing{0.0f};
    float word_spacing{0.0f};
    /// The active caps features (`TrueTypeFont::CapsFlags` bits), which CSS
    /// `font-variant-caps` set. Carried for the same reason as the ligature
    /// flags and the width class: the shaper paints what layout measured, and a
    /// run painted without `smcp` would be a different width than the box.
    uint8_t font_caps{0u};
    /// True when UAX #9 bidi already wrote this run's characters in visual
    /// left-to-right order (mirrored and reversed); `FontRenderer` restores
    /// logical order for OpenType shaping before reordering clusters visually.
    bool is_rtl_visual{false};
    /// Where the face's baseline sits below `position.y`, as CSS 2.1 section
    /// 10.8.1 places it: `ascent + (line-height - (ascent + descent)) / 2`,
    /// with the inline box's own used line-height. Negative leaves the
    /// painter's `1.25 * font_size` ink-box convention in place, which is
    /// what a run without layout's line box behind it uses.
    float baseline_offset{-1.0f};
    /// Inherited OpenType script context propagated from the inline formatting
    /// context (`0` = none, `DFLT`, or a strong OpenType script tag).
    uint32_t script_context{0};
    /// The danda context plan of the paragraph around this word (Phase 1650):
    /// the plan an unbounded danda takes when the word is shaped on its own.
    /// Carried for the same reason as the script context: layout measured the
    /// run with it, so the painter has to draw the plan layout measured with.
    uint32_t script_context_danda{0};
    /// The run's BCP-47 language, carried for the same reason as the family,
    /// the slant and the kerning: layout measured the run under the OpenType
    /// language system this names (`sr` shapes under `SRB ` where `ru` shapes
    /// under the script default), and a painter that shaped it as another
    /// language would draw different glyphs into the box layout made for
    /// these (Phase 1350). Empty is "no language": the script default.
    std::string language;
};

struct DrawImageCommand {
    Rect rect{};
    std::shared_ptr<ImageData> image{nullptr};
    float border_radius{0.0f};

    DrawImageCommand() : rect{}, image{nullptr}, border_radius{0.0f} {}
    DrawImageCommand(const Rect& r, std::shared_ptr<ImageData> img, float br = 0.0f)
        : rect(r), image(std::move(img)), border_radius(br) {}
};

struct PushTransformCommand {
    TransformMatrix2D matrix;
};

struct PopTransformCommand {};

/// Clips every following command to `rect` until the matching PopClipCommand.
/// Emitted for `overflow: hidden|auto|scroll` (CSS 2.1 11.1.1) and for
/// `contain: paint`; before Phase 18 `overflow` only established a block
/// formatting context and content still painted outside the box.
/// With `ellipse` set (Phase 1684, `clip-path: circle()`/`ellipse()`) `rect`
/// is the ellipse's bounding box and the clip is the ellipse inscribed in it;
/// `border_radius` is then unused.
struct PushClipCommand {
    Rect rect;
    float border_radius{0.0f};
    bool ellipse{false};
};

struct PopClipCommand {};

/// Begins an isolated compositing group whose contents are blended onto the
/// parent target multiplied by `opacity` (CSS Color 4 §3.2).
struct PushOpacityCommand {
    float opacity{1.0f};
};

struct PopOpacityCommand {};

/// Begins a `background-clip: text` group (CSS Backgrounds 4 §2.2): the
/// commands until the matching pop paint into an isolated layer, which is
/// composited only through the alpha of `runs` — the glyphs of the element
/// and its in-flow descendants, rasterized exactly the way DrawTextCommand
/// draws them. The terminal renderer ignores the pair and paints the group's
/// commands as they are: a cell grid has no glyph mask, so the padding box
/// stays the fallback there.
struct PushTextClipCommand {
    std::vector<DrawTextCommand> runs;
};

struct PopTextClipCommand {};

using PaintCommand = std::variant<DrawCanvasCommand, DrawBackdropCommand, DrawRectCommand, DrawShadowCommand, DrawWaveCommand, DrawBorderCommand, DrawTextCommand, DrawImageCommand, PushTransformCommand, PopTransformCommand, PushClipCommand, PopClipCommand, PushOpacityCommand, PopOpacityCommand, PushTextClipCommand, PopTextClipCommand>;

class DisplayList {
public:
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
    void add(PaintCommand cmd) {
        m_commands.push_back(std::move(cmd));
    }
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

    const std::vector<PaintCommand>& commands() const { return m_commands; }

    /// `top_layer` is the element a modal dialog puts above everything else —
    /// its box is left out of the document walk and painted last, behind a
    /// backdrop. Null when no modal dialog is open.
    ///
    /// `backdrop_style` is that element's `::backdrop` computed style
    /// (`StyleResolver::resolve_backdrop`), whose `background-color` and
    /// `opacity` are what the backdrop paints. Null paints the UA's own
    /// colour, for a caller that has no resolver to ask.
    static DisplayList build(const std::shared_ptr<LayoutBox>& root_box, const Node* top_layer = nullptr,
                             const ComputedStyle* backdrop_style = nullptr);

    /// The viewport the list was built against (Phase 832): the root box's
    /// border box, which is the initial containing block. `background-attachment:
    /// fixed` positions its layers against this instead of the box's origin.
    Rect viewport{0.0f, 0.0f, 0.0f, 0.0f};

private:
    std::vector<PaintCommand> m_commands;
};

} // namespace litebird
