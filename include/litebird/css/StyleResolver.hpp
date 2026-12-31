#pragma once

#include "litebird/common/Color.hpp"
#include "litebird/common/Geometry.hpp"
#include "litebird/dom/Node.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/css/StyleSheet.hpp"
#include "litebird/render/ImageFilter.hpp"
#include "litebird/render/FontRenderer.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace litebird {

enum class Containment : uint8_t {
    None = 0,
    Layout = 1 << 0,
    Paint = 1 << 1,
    Size = 1 << 2,
    Style = 1 << 3,
    /// CSS Containment 3's `inline-size`: the element's inline size does not
    /// depend on its contents, a narrower form of `size`. Chromium 158 takes
    /// it beside `layout`, `style` and `paint` and refuses it beside `size`,
    /// which already covers the inline axis. It is a containment of its own
    /// for the canvas question -- `contain: inline-size` on the root or the
    /// body keeps the body's background off the canvas -- and implies none of
    /// the four above.
    InlineSize = 1 << 4,
    Strict = Layout | Paint | Size,
    Content = Layout | Paint | Style
};

enum class ContainerType : uint8_t {
    Normal = 0,
    InlineSize,
    Size
};

/// A sizing keyword a declaration may leave on a `width`, `height`,
/// `min-width` or `max-width` (CSS Sizing 3 §5.1): a size the cascade cannot
/// compute, recorded here for layout to measure — `fit-content` is its own
/// boolean below, from the dialog UA rule that needed it first.
enum class SizeKeyword : uint8_t {
    None,
    MinContent,
    MaxContent
};

enum class Display : uint8_t {
    Inline,
    Block,
    Flex,
    Grid,
    None,
    InlineBlock,
    /// CSS Display 3 §2.1: `inline flex` -- an inline-level flex container.
    /// It participates in its parent's line as an atomic inline-level box
    /// (like `inline-block`), while its children lay out as a flex
    /// formatting context.
    InlineFlex,
    /// CSS Display 3 §2.1: `inline grid` -- the inline-level grid
    /// container, the same atomic participation with a grid formatting
    /// context inside.
    InlineGrid,
    Table,
    /// CSS Display 3 §2.1: `inline table` -- an inline-level table container
    /// that participates in its parent's line as an atomic inline-level box
    /// while laying out its children as a table formatting context.
    InlineTable,
    TableRow,
    TableCell,
    TableRowGroup,
    TableColumn,
    TableColumnGroup,
    TableCaption,
    /// CSS Display 3 §2.7: the element generates no box of its own and its
    /// children take part in its parent's formatting context, as if the
    /// element had been replaced by them. It is not `None` -- `None` throws the
    /// children away too -- and it is not `Block`, which is what the engine used
    /// to fall back to because the value was never parsed.
    Contents,
    /// CSS Display 3: `list-item` -- a block-level principal box that also
    /// generates a marker box outside it (CSS Lists 3). Layout keeps the value
    /// distinct from `Block` so the marker is made where layout builds the box,
    /// and the principal box itself lays out as a block.
    ListItem,
    /// CSS Display 3 §2.2: `flow-root` is a block-level box whose contents
    /// form an independent block formatting context. It lays out as a block,
    /// but keeps its identity so float containment can be answered.
    FlowRoot
};

/// CSS UI appearance. The native checkbox/radio painter is used for every
/// value except `none`; the legacy keywords keep their computed spelling.
enum class Appearance : uint8_t {
    None, Auto, Button, Textfield, Menulist, Checkbox, Radio, Searchfield, Textarea, Listbox
};

/// CSS `overflow` values (only "does this establish a BFC" matters to layout).
enum class Overflow : uint8_t {
    Visible,
    Hidden,
    Auto,
    Scroll
};

/// `border-collapse` (CSS 2.1 17.6). Collapsed tables share borders between
/// adjacent cells instead of giving each cell its own.
enum class BorderCollapse : uint8_t {
    Separate,
    Collapse
};

/// CSS `table-layout` (CSS 2.1 17.5.2).
enum class TableLayout : uint8_t {
    Auto,
    Fixed
};

/// CSS `empty-cells` (CSS 2.1 17.5.1.2).
enum class EmptyCells : uint8_t {
    Show,
    Hide
};

/// CSS `border-style` / `outline-style` values (CSS 2.1 8.5.3). `none` and
/// `hidden` both paint nothing. `hidden`'s table-model suppression is not
/// implemented (see phase 512).
enum class BorderStyle : uint8_t {
    None,
    Hidden,
    Dotted,
    Dashed,
    Solid,
    Double,
    Groove,
    Ridge,
    Inset,
    Outset
};

/// One style per edge, parallel to EdgeSizes. Initial value `none` on every
/// edge (CSS 2.1 8.5.3).
struct EdgeStyles {
    BorderStyle top{BorderStyle::None};
    BorderStyle right{BorderStyle::None};
    BorderStyle bottom{BorderStyle::None};
    BorderStyle left{BorderStyle::None};

    constexpr EdgeStyles() = default;
    constexpr EdgeStyles(BorderStyle t, BorderStyle r, BorderStyle b, BorderStyle l)
        : top(t), right(r), bottom(b), left(l) {}
    constexpr explicit EdgeStyles(BorderStyle all) : top(all), right(all), bottom(all), left(all) {}

    bool operator==(const EdgeStyles& other) const = default;
};

/// Whether a style draws anything at all (`none` and `hidden` do not).
constexpr bool border_style_draws(BorderStyle style) {
    return style != BorderStyle::None && style != BorderStyle::Hidden;
}

/// The used border: an edge takes room and paints only when its style draws —
/// `none` (and `hidden`) collapse the width to zero (CSS 2.1 §8.5.3: "the
/// border-style scales the border-width to zero"), so the initial `medium`
/// width (3px here) stays dormant under a styleless edge and a declared
/// width under `none` lays out no ring. A used width above zero but under a
/// pixel rounds up to the hairline the painter keeps.
inline EdgeSizes used_border(const EdgeSizes& width, const EdgeStyles& styles) {
    auto used = [](float v, BorderStyle st) {
        if (!border_style_draws(st)) return 0.0f;
        if (v <= 0.0f) return v;
        const float floored = std::floor(v);
        return floored >= 1.0f ? floored : 1.0f;
    };
    return EdgeSizes(used(width.top, styles.top), used(width.right, styles.right),
                     used(width.bottom, styles.bottom), used(width.left, styles.left));
}

/// CSS `caption-side` (CSS 2.1 17.4.1, `top` and `bottom` only).
enum class CaptionSide : uint8_t {
    Top,
    Bottom
};

/// CSS `float` values.
enum class FloatType : uint8_t {
    None,
    Left,
    Right
};

/// CSS `clear` values.
enum class ClearType : uint8_t {
    None,
    Left,
    Right,
    Both
};

enum class FlexDirection : uint8_t {
    Row,
    Column,
    RowReverse,
    ColumnReverse
};

enum class FlexWrap : uint8_t {
    NoWrap,
    Wrap,
    WrapReverse
};

enum class JustifyContent : uint8_t {
    // `normal` is its own value, apart from `start`/`flex-start`: in a
    // grid, normal stretches auto tracks and start does not (Align 3
    // §10), while flex layout reads normal as flex-start.
    Normal,
    FlexStart,
    FlexEnd,
    Center,
    SpaceBetween,
    SpaceAround,
    SpaceEvenly
};

enum class AlignItems : uint8_t {
    Stretch,
    FlexStart,
    FlexEnd,
    Center
};

enum class AlignContent : uint8_t {
    Stretch,
    FlexStart,
    FlexEnd,
    Center,
    SpaceBetween,
    SpaceAround,
    SpaceEvenly
};

enum class AlignSelf : uint8_t {
    Auto,
    Stretch,
    FlexStart,
    FlexEnd,
    Center
};

enum class Position : uint8_t {
    Static,
    Relative,
    Absolute,
    Fixed,
    /// `position: sticky` (CSS Position 3 §3.4): in flow like `static`, a
    /// containing block and a layer like `relative`, and shifted towards the
    /// scrollport's sticky view rectangle as that scrollport scrolls. The
    /// numbering is the one `Element::layout_position` keeps, so `Sticky` is 4
    /// and nothing before it moved (Phase 1372-shaped work).
    Sticky
};

enum class BoxSizing : uint8_t {
    ContentBox,
    BorderBox
};

/// CSS `background-repeat` (CSS Backgrounds 3 §3.4). The two-token forms that
/// mean one-axis tiling (`repeat no-repeat`, `no-repeat repeat`) fold into the
/// axis keywords. Phase 952 adds the per-axis pair, because `space` and
/// `round` are not one of the four older values and the two axes may differ:
/// `repeat space` is not `repeat-x`. `background_repeat_axes` holds the pair
/// `background-repeat` was written as, and `BackgroundRepeat` is what the four
/// values that fold into one axis collapse to, kept for the readers that ask
/// only "does this axis tile".
enum class BackgroundRepeat : uint8_t {
    Repeat,
    RepeatX,
    RepeatY,
    NoRepeat
};

/// One axis of `background-repeat`: `Repeat` stands tiles side by side,
/// `Space` shares the free space out between them as gaps, `Round` stretches
/// them so that a whole number fits with no gap (CSS Backgrounds 3 §3.4).
enum class BackgroundRepeatAxis : uint8_t {
    Repeat,
    Space,
    Round,
    NoRepeat
};

/// The two axes a layer's `background-repeat` was written as, in CSS order
/// (horizontal first). `repeat` is `{Repeat, Repeat}`, `repeat-x` is
/// `{Repeat, NoRepeat}` — the fold the older enum does — and `space round` is
/// `{Space, Round}`, which no single value of the older enum can say.
struct BackgroundRepeatAxes {
    BackgroundRepeatAxis x{BackgroundRepeatAxis::Repeat};
    BackgroundRepeatAxis y{BackgroundRepeatAxis::Repeat};
    bool operator==(const BackgroundRepeatAxes& other) const = default;
};

/// CSS Backgrounds 3 §3.5: whether a layer's background scrolls with the
/// box (`scroll`), stays put against the viewport (`fixed`), or scrolls with
/// the box's content (`local`). This engine scrolls only the document, and
/// only at shell level, so `local` renders exactly as `scroll` does — its
/// difference needs a scrolled content box, which no element has yet.
enum class BackgroundAttachment : uint8_t {
    Scroll,
    Fixed,
    Local
};

/// CSS `background-clip` (CSS Backgrounds 3 §3.7): the area a background
/// paints in. The initial value is `border-box`. `text` (paint only under the
/// glyphs) is not implemented: it is kept, and paints as the padding box did
/// before this was read, so no page regresses to it.
enum class BackgroundClip : uint8_t {
    BorderBox,
    PaddingBox,
    ContentBox,
    Text
};

/// CSS `background-origin` (CSS Backgrounds 3 §3.8): the box a background
/// image is positioned and sized against. The initial value is `padding-box`.
enum class BackgroundOrigin : uint8_t {
    BorderBox,
    PaddingBox,
    ContentBox
};

/// CSS `background-size` (CSS Backgrounds 3 §3.9): the keywords, or an
/// explicit one- or two-component size.
enum class BackgroundSizeMode : uint8_t {
    Auto,
    Cover,
    Contain,
    Explicit
};

/// CSS `object-fit` (CSS Images 3 §4.4): how a replaced element's picture
/// is sized inside its content box. The initial value is `fill` — the
/// picture stretched to the box, which is all this engine painted before
/// Phase 1418. `scale-down` behaves as `none` or `contain`, whichever
/// scales the picture down less.
enum class ObjectFit : uint8_t {
    Fill,
    Contain,
    Cover,
    None,
    ScaleDown
};

/// One component of `background-position` or the explicit `background-size`:
/// a length in px, a percentage, or (for size alone) the `auto` keyword.
struct BackgroundComponent {
    float value{0.0f};
    bool percent{true};
    bool auto_size{false};
    /// Set by the three- and four-value `background-position` grammar (Phase
    /// 952): the offset is measured *in from* the far edge, so `right 25px`
    /// is `far_edge` with a `25px` value. The near-edge form leaves it false
    /// and the value is the position itself, as it has always been.
    bool far_edge{false};

    /// The style pool interns by value, so the struct must compare.
    bool operator==(const BackgroundComponent&) const = default;
};

/// CSS `font-style`.
///
/// `Oblique` is kept apart from `Italic` even though the renderer treats them
/// alike, because they are different questions to a font: a face declares
/// itself one or the other, and `@font-face { font-style: oblique }` must find
/// the oblique face and not the italic one. They are answered alike by the
/// *fallback* path only -- neither can be had, so both are synthesised by the
/// same shear.
enum class FontStyle : uint8_t {
    Normal,
    Italic,
    Oblique
};

/// How far an `oblique` that names no angle leans: CSS Fonts 4 §2.3 gives
/// `font-style: oblique` (the bare keyword) 14deg, and Phase 1329 made the
/// synthesised shear read the angle instead of a constant `tan(14deg)`.
inline constexpr float kObliqueDefaultDegrees = 14.0f;

/// CSS `font-kerning`: `auto | normal | none`.
///
/// The three values are two behaviours. `auto` lets the user agent decide and
/// `normal` demands kerning; this engine applies the `kern` table in both, which
/// is a decision `auto` explicitly permits. `none` turns it off, and that is the
/// only value with a visible difference — it is why the property is worth
/// carrying down to the pen at all.
///
/// Kept as the specified value rather than a bool because `getComputedStyle`
/// has to answer with the word the author wrote, and because the difference
/// between `auto` and `normal` is one a browser can legitimately resolve either
/// way.
enum class FontKerning : uint8_t {
    Auto,
    Normal,
    None
};

/// CSS `font-variant-caps` (CSS Fonts 4 §6.2): one keyword, not a set, so it is
/// kept as the specified value -- `getComputedStyle` and the `font-variant`
/// shorthand's serialisation both answer the word the author wrote.
enum class FontVariantCaps : uint8_t {
    Normal,
    SmallCaps,
    AllSmallCaps,
    PetiteCaps,
    AllPetiteCaps,
    Unicase,
    TitlingCaps
};

/// The OpenType features `font-variant-caps` asks the font for, §6.2's table,
/// as a bitmask of the same shape the shaper takes. Mirrored by
/// `TrueTypeFont::CapsFlags`, as `FontVariantLigatures` is by its own; the two
/// must agree, which `TrueTypeFont`'s `static_assert`s check.
struct CapsFeature {
    static constexpr uint8_t None = 0u;
    static constexpr uint8_t SmallCaps = 1u << 0;         // `smcp`
    static constexpr uint8_t CapsToSmallCaps = 1u << 1;   // `c2sc`
    static constexpr uint8_t PetiteCaps = 1u << 2;        // `pcap`
    static constexpr uint8_t CapsToPetiteCaps = 1u << 3;  // `c2pc`
    static constexpr uint8_t Unicase = 1u << 4;           // `unic`
    static constexpr uint8_t TitlingCaps = 1u << 5;       // `titl`
};

/// CSS `font-variant-ligatures`: bitmask matching `TrueTypeFont::LigatureFlags`.
struct FontVariantLigatures {
    static constexpr uint8_t None = 0u;
    static constexpr uint8_t Common = 1u << 0;        // `liga`, `clig`
    static constexpr uint8_t Contextual = 1u << 1;    // `calt`
    static constexpr uint8_t Discretionary = 1u << 2; // `dlig`
    static constexpr uint8_t Historical = 1u << 3;    // `hlig`
    static constexpr uint8_t Normal = Common | Contextual;
};

enum class TextAlign : uint8_t {
    Left,
    Center,
    Right,
    Justify,
    Start,
    End
};

/// `direction`: the paragraph direction the bidi pass runs with, instead of
/// the first-strong detection it had to do by itself. Inherited.
enum class Direction : uint8_t {
    Ltr,
    Rtl
};

/// `unicode-bidi`: how an element's text joins the bidirectional algorithm.
/// Not inherited per CSS Writing Modes 2.1 — but `resolve_style` seeds the
/// two override values into a child whose parent has them, so an ancestor's
/// forced direction still reaches the text inside it (and an author
/// declaration on the child wins over that seed, as it would over anything).
enum class UnicodeBidi : uint8_t {
    Normal,
    Embed,
    Isolate,
    BidiOverride,
    IsolateOverride,
    Plaintext
};

enum class WhiteSpace : uint8_t {
    Normal,
    Nowrap,
    Pre,
    PreWrap,
    PreLine,
    BreakSpaces
};

enum class VerticalAlign : uint8_t {
    Baseline,
    Top,
    Bottom,
    Middle,
    TextTop,
    TextBottom,
    Sub,
    Super
};

enum class Visibility : uint8_t {
    Visible,
    Hidden,
    Collapse
};

struct GradientStop {
    Color color{Color::transparent()};
    float position{-1.0f}; // Normalized 0..1 stop position, or -1 if unspecified

    bool operator==(const GradientStop& other) const = default;
};

struct LinearGradient {
    /// CSS gradient angle in degrees: 0deg = to top, 90deg = to right,
    /// 180deg = to bottom (the CSS Images 3 default), 270deg = to left.
    float angle_deg{180.0f};
    std::vector<GradientStop> stops;

    bool operator==(const LinearGradient& other) const = default;
};

/// `radial-gradient()`'s ending shape (CSS Images 3 §3.5). The concrete
/// centre and radii are computed from the painting box at paint time; the
/// style carries the abstract spec, with positions and explicit radii as
/// px-when-not-percent and a fraction of the box when percent.
enum class RadialShape : uint8_t { Ellipse, Circle };
enum class RadialSize : uint8_t {
    FarthestCorner,  // the grammar's default
    ClosestCorner,
    FarthestSide,
    ClosestSide,
    Explicit         // radii given as lengths or percentages of the box
};
/// `conic-gradient()`'s sweep (CSS Images 4 §3.6): the sweep starts at
/// `from_angle_deg` clockwise from 12 o'clock and runs one turn; the centre
/// is the `at` position, px when not percent, a fraction of the box when
/// percent. Stop positions are fractions of the turn.
struct ConicGradient {
    float from_angle_deg{0.0f};
    float pos_x{0.5f};
    float pos_y{0.5f};
    bool pos_x_percent{true};
    bool pos_y_percent{true};
    std::vector<GradientStop> stops;

    bool operator==(const ConicGradient& other) const = default;
};

struct RadialGradient {
    RadialShape shape{RadialShape::Ellipse};
    RadialSize size{RadialSize::FarthestCorner};
    float radius_x{0.0f};
    float radius_y{0.0f};
    bool radius_x_percent{false};
    bool radius_y_percent{false};
    float pos_x{0.5f};
    float pos_y{0.5f};
    bool pos_x_percent{true};
    bool pos_y_percent{true};
    std::vector<GradientStop> stops;

    bool operator==(const RadialGradient& other) const = default;
};

enum class TextDecoration : uint8_t {
    None = 0,
    Underline = 1 << 0,
    LineThrough = 1 << 1,
    Overline = 1 << 2
};

/// `text-decoration-style` (CSS Text Decoration 3 §2.2). All five reach the
/// painter; `wavy` is drawn as a sampled sine, not a curve.
enum class TextDecorationStyle : uint8_t { Solid, Double, Dotted, Dashed, Wavy };

/// `text-decoration-thickness` (CSS Text Decoration 4 §2.3). `auto` and
/// `from-font` take the same UA thickness: the face's own underline size is
/// not read, so `from-font` is not distinguished from `auto` yet.
enum class TextDecorationThickness : uint8_t { Auto, FromFont, Length, FontRelative };

/// `text-underline-position` (CSS Text Decoration 4 §3.1). `auto` and
/// `from-font` put the underline half a descent below the baseline: `from-font`
/// does not read the face's own `post` metrics here, so it is `auto`. `under`
/// puts it at the bottom of the descent, under the descenders. `left` and
/// `right` select a side only in vertical writing modes; in horizontal text they
/// mean `auto`, and are accepted and not stored.
enum class UnderlinePosition : uint8_t { Auto, FromFont, Under };

/// CSS Text Decoration 4 §2.4's `text-decoration-skip-ink`.
enum class SkipInk { Auto, None, All };

/// `text-underline-offset` (CSS Text Decoration 4 §3.3): `auto`, a length, or a
/// percentage of the element's own 1em. `FontRelative` keeps the factor (`20%`
/// is 0.2), multiplied by the element's font size at paint time. Positive moves
/// the underline down, away from the text.
enum class UnderlineOffset : uint8_t { Auto, Length, FontRelative };

inline TextDecoration operator|(TextDecoration a, TextDecoration b) {
    return static_cast<TextDecoration>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

inline TextDecoration& operator|=(TextDecoration& a, TextDecoration b) {
    a = a | b;
    return a;
}

enum class TimingFunction : uint8_t {
    Ease = 0,
    Linear,
    EaseIn,
    EaseOut,
    EaseInOut,
    StepStart,
    StepEnd
};

struct BoxShadow {
    float x_offset{0.0f};
    float y_offset{0.0f};
    float blur{0.0f};
    Color color{Color::transparent()};
    bool has_shadow{false};

    bool operator==(const BoxShadow& other) const = default;
};

struct CounterOp {
    std::string name;
    int value{0};
    bool operator==(const CounterOp& other) const = default;
};

/// One layer's `background-size` entry (CSS Backgrounds 3 §3.9): the
/// cover/contain keywords, or an explicit two-component size where an
/// omitted second component scales to keep the image's ratio.
struct BackgroundSizeLayer {
    BackgroundSizeMode mode{BackgroundSizeMode::Auto};
    BackgroundComponent w{0.0f, false, true};
    BackgroundComponent h{0.0f, false, true};

    bool operator==(const BackgroundSizeLayer& other) const = default;
};

/// One layer of a `background-image` list (CSS Backgrounds 3 §3.3): a comma
/// piece that is either `none` (an empty layer paints nothing), a `url()`
/// bitmap resolved at layout time, or one of the three gradient forms. The
/// layers paint bottom to top — the list's first entry is the topmost.
struct BackgroundImageLayer {
    std::string url;
    std::optional<LinearGradient> linear;
    std::optional<RadialGradient> radial;
    std::optional<ConicGradient> conic;

    bool empty() const { return url.empty() && !linear && !radial && !conic; }
    bool operator==(const BackgroundImageLayer& other) const = default;
};

/// The "no percentage" marker of the box-length `*_percent` fields below. A
/// percentage is a number and a negative one is a real value -- `margin-left:
/// -5%` is -5% of the block -- so the marker cannot be a number any percentage
/// can be. Minus infinity cannot: no parsed percentage is infinite, and
/// `==` and the hash both answer for it.
inline constexpr float kNoPercent = -std::numeric_limits<float>::infinity();

/// The `list-style-type` keywords layout draws (CSS Lists 3 §3): the four the
/// row names plus `none`, which draws no marker at all. Any other keyword
/// leaves the field `Other` -- a marker whose glyph is the keyword's own text
/// (the alphabets, the CJK styles) is not part of this change.
enum class ListStyleType : uint8_t {
    Disc,
    Circle,
    Square,
    Decimal,
    None,
    Other
};

struct ComputedStyle {
    Display display{Display::Inline};
    /// `inline-flex` and `inline-grid`: set together with `Display::InlineFlex`
    /// and `Display::InlineGrid` (Phase 1181) — their outside is inline, so
    /// they are atomic inline boxes in a line (CSS Display 3 §2), and
    /// `is_inline_block()` answers true for them.
    bool inline_outside{false};
    /// The display's outside level was inline before blockification. Only an
    /// out-of-flow box can differ from `is_block_level()` here, and only its
    /// static position reads it: a box that was inline-level takes the pen of
    /// the line it would have been in (CSS 2.1 §10.3.7, §10.6.4), while a
    /// block-level one takes the block-start edge.
    bool out_of_flow_was_inline_level{false};
    /// CSS Generated Content 3 `content`. Only a string value is represented:
    /// empty means `normal`/`none` (no box is generated), which is what the
    /// property computes to when the page says nothing. Phase 215 makes
    /// `::before`/`::after` with a non-empty string generate an inline run.
    std::string content;
    /// Raw `content` value before `counter()` expansion, kept for layout-time
    /// counter evaluation (Phase 379). Empty when `content` was not declared.
    std::string content_raw;
    /// CSS Counter Styles: `counter-reset`, `counter-increment`, `counter-set`
    /// (Phase 379). Each is a list of name+value pairs; `none` is empty.
    std::vector<CounterOp> counter_reset;
    std::vector<CounterOp> counter_increment;
    std::vector<CounterOp> counter_set;
    /// CSS Generated Content 3 `quotes` (Phase 1751): the opening/closing
    /// string pairs `open-quote`/`close-quote` insert, one pair per quote
    /// depth with the last pair reused past the list's end. The initial
    /// value `auto` is the two curly pairs below; `quotes_none` is
    /// `quotes: none`, where the depth still moves but nothing is
    /// inserted. Inherited (both fields travel together).
    std::vector<std::pair<std::string, std::string>> quotes{
        {"\u201C", "\u201D"}, {"\u2018", "\u2019"}};
    bool quotes_none{false};
    Color color{Color::black()};
    Color background_color{Color::transparent()};
    bool has_background_image{false};
    /// The `background-image` layers (Phase 808), CSS order — `front()` is the
    /// topmost. `background_image_layers` counts what the declaration named
    /// (empty `none` layers included), which the clip and origin lists repeat
    /// against; the stack itself holds every layer the declaration parsed.
    std::vector<BackgroundImageLayer> background_layers;
    BackgroundRepeat background_repeat{BackgroundRepeat::Repeat};
    /// `background-clip` as a list, one entry per layer; a shorter list repeats.
    /// The colour paints the bottom-most layer's entry (CSS Backgrounds 3 §3.7),
    /// and `background_image_layers` says which that is.
    std::vector<BackgroundClip> background_clip_layers{BackgroundClip::BorderBox};
    std::size_t background_image_layers{1};
    /// `background-origin` as a list, one entry per layer. The `url()` image is
    /// positioned by the first entry (the topmost layer).
    std::vector<BackgroundOrigin> background_origin_layers{BackgroundOrigin::PaddingBox};
    /// `background-position` as a list, one entry per layer (CSS Backgrounds 3
    /// §3.3, Phase 826): each is a percentage of the free space (the keyword
    /// positions are 0% / 50% / 100%) or a px length. The lists repeat across
    /// the layer count, like the clip and origin lists above; the initial
    /// value is `0% 0%`.
    std::vector<BackgroundComponent> background_position_x_layers{BackgroundComponent{0.0f, true, false}};
    std::vector<BackgroundComponent> background_position_y_layers{BackgroundComponent{0.0f, true, false}};
    /// `background-size` as a list, one entry per layer; `auto` is the initial.
    std::vector<BackgroundSizeLayer> background_size_layers{BackgroundSizeLayer{}};
    /// `background-repeat` as a list, one entry per layer; `repeat` is the
    /// initial.
    std::vector<BackgroundRepeat> background_repeat_layers{BackgroundRepeat::Repeat};    /// the same, per axis, so `space` and `round` have somewhere to go (Phase 952)
    std::vector<BackgroundRepeatAxes> background_repeat_axes_layers{BackgroundRepeatAxes{}};
    /// `background-attachment` as a list, one entry per layer (Phase 832);
    /// `scroll` is the initial. A `fixed` layer positions and sizes its tiles
    /// against the viewport — the display list's viewport rect, the root box's
    /// border box — while its painting area stays the box's own clip.
    std::vector<BackgroundAttachment> background_attachment_layers{BackgroundAttachment::Scroll};
    /// CSS `object-fit` (CSS Images 3 §4.4) and `object-position` (§4.3):
    /// how a replaced element's picture fills its content box and where it
    /// stands when the fit leaves room. Neither is inherited; `fill` and
    /// `50% 50%` are their initial values, and the painter reads them at
    /// the image's two emission sites (Phase 1418, row 118).
    ObjectFit object_fit{ObjectFit::Fill};
    BackgroundComponent object_position_x{50.0f, true, false};
    BackgroundComponent object_position_y{50.0f, true, false};
    bool dark_color_scheme{false};
    /// The element's own `zoom` as a number (CSS Viewport 1 §5.3, Phase 1310):
    /// `normal` is 1, a percentage is its share, and a zoom that is not a
    /// positive finite number lays out as 1. The declaration's text still
    /// answers `getComputedStyle().zoom` as it was written (Phase 1259);
    /// this is the number the layout half scales by.
    float zoom{1.0f};
    /// What this element's subtree lays out at: its own `zoom` times its
    /// ancestor's `effective_zoom`. Every length in this style is stored
    /// multiplied by it, so layout works in the pixels the page paints and
    /// never asks about `zoom` (Phase 1310); the computed-style reader
    /// divides by it again for the values a script asks for in the
    /// element's own units.
    float effective_zoom{1.0f};
    float width{-1.0f};  // -1 indicates auto
    float height{-1.0f}; // -1 indicates auto
    /// `width: fit-content`. CSS Sizing 3 clamps the max-content size between
    /// the min-content size and the available width. This cannot be computed in
    /// the cascade, so `width` itself stays auto and layout measures both
    /// intrinsic bounds. Added for the dialog UA rule (Phase 223), where the
    /// standard uses this sizing keyword.
    bool width_fit_content{false};
    /// `height: fit-content`: the box is as tall as its content, and does not
    /// stretch between `top` and `bottom`. The two together are how the HTML
    /// rendering standard centres a modal dialog.
    bool height_fit_content{false};
    /// The keyword a `width`, `height`, `min-width` or `max-width` was written
    /// with (`min-content`, `max-content`): `width` itself stays auto and
    /// layout measures the keyword's size, the measured-width path's own
    /// bounds. Chromium 158 answers the used size for a keyword `width` and
    /// `height`, and echoes the keyword for `min-width`/`max-width`.
    SizeKeyword width_keyword{SizeKeyword::None};
    SizeKeyword height_keyword{SizeKeyword::None};
    SizeKeyword min_width_keyword{SizeKeyword::None};
    SizeKeyword max_width_keyword{SizeKeyword::None};
    EdgeSizes margin{0.0f};
    EdgeSizes padding{0.0f};
    /// Which cascade origin the winning `margin-top` (or the top of a winning
    /// `margin`) came from: the user-agent sheet's own default, or a page's.
    /// The quirks-mode rule that ignores a leading paragraph's top margin at
    /// the body's top applies only to the *default* one, so the difference has
    /// to survive the cascade: a page that writes `margin-top: 16px` — inline,
    /// in a stylesheet, through a shorthand, in any spelling the parser takes —
    /// gets its 16px, and only a page that says nothing is ignored (Phase
    /// 1070). Only a value that is still the sheet's own reads true; a latter
    /// author declaration that loses on importance still sets it false, because
    /// it is the author's own declaration that the cascade dropped.
    bool margin_top_from_user_agent{false};

    // Percentages cannot be resolved in the cascade -- they need a containing
    // block -- so they are stored here as the raw percentage (0-100) while the
    // pixel field above stays -1 (auto). A value < 0 means "not a percentage".
    // Phase 18: before this, `width: 50%` silently became 50 *pixels*.
    float width_percent{kNoPercent};
    float height_percent{kNoPercent};
    float min_width_percent{kNoPercent};
    float max_width_percent{kNoPercent};
    float min_height_percent{kNoPercent};
    float max_height_percent{kNoPercent};
    EdgeSizes margin_percent{kNoPercent};
    EdgeSizes padding_percent{kNoPercent};
    // The width the box **uses**: 0 until a declaration or a keyword answer
    // sets it (`border-width: initial` stores `medium`, 3px here). CSS 2.1
    // §8.5.4's initial `medium` stays dormant on an undeclared edge, where
    // Chromium also lays out and paints no ring, and `used_border` below
    // collapses a none-drawn edge at every layout and paint consumer.
    EdgeSizes border_width{0.0f};
    /// `border-style`, one per edge, parallel to `border_width`.
    EdgeStyles border_style{};
    /// `border-color`, one per edge, parallel to `border_width` and
    /// `border_style` (Phase 1262): `border-left-color` and `border-top-color`
    /// are different declarations and Chromium keeps their values apart, where
    /// one colour field let the last one written paint all four edges.
    EdgeColors border_color{Color::black()};
    /// Which edges' `border-color` is still the keyword `currentcolor` — one
    /// bit per edge (top, right, bottom, left), which is also the initial
    /// value (CSS Backgrounds 3 §2.1): an edge no declaration coloured is
    /// `currentcolor`, and it resolves against the cascade's *final* `color`,
    /// after every declaration has been read, in any order. A declaration
    /// that colours the edge clears its bit; `currentcolor`, `initial` and
    /// `unset` set it back; the final pass of `resolve_style` paints the
    /// keyword against the final `color` and zeroes the whole mask, so a
    /// style the cascade has finished carries no keyword (finding 1302).
    uint8_t border_color_currentcolor{0x0F};
    /// `outline`, which a box draws around its border box without taking any
    /// room (`outline-offset` moves it out; a negative one pulls it in). It is
    /// not part of the box model, so it is not an `EdgeSizes`: it is one ring
    /// of one width, and `outline_style` is the `outline-style` that decides
    /// whether there is a ring at all (`none` draws nothing, whatever the
    /// width says) and how it is painted.
    float outline_width{0.0f};
    float outline_offset{0.0f};
    BorderStyle outline_style{BorderStyle::None};
    Color outline_color{Color::black()};
    float border_radius{0.0f};
    float border_radius_percent{-1.0f};
    BoxShadow box_shadow;
    float font_size{16.0f};
    int font_weight{400};
    /// `font-style`. Inherited, like every other font property — which is why
    /// leaving it out of `inherited_only_style` would make `<em>` upright for
    /// exactly one line of text and slanted in the next. Ask Phase 74's
    /// `font-family` how that goes.
    FontStyle font_style{FontStyle::Normal};
    /// `font-style: oblique <angle>` (CSS Fonts 4 §2.3): the angle the
    /// synthesised oblique leans by, and whether a page named one at all -- a
    /// bare `oblique` leans [`kObliqueDefaultDegrees`], while an `oblique
    /// 10deg` that fell back to 14 would paint a slant nobody asked for.
    /// Both inherit with `font_style`.
    bool font_style_oblique_stated{false};
    float font_style_oblique_deg{kObliqueDefaultDegrees};
    /// How far the synthetic oblique leans: px of run per px of height above
    /// the baseline. An `oblique` (and an `italic`) that names no angle leans
    /// by `FontRenderer`'s own `tan(14deg)`, which is `0.25` and not the
    /// `tan` of anything: it is the skew every slanted glyph in the engine was
    /// drawn by before Phase 1329, and a page that names no angle still is.
    /// A stated angle leans by its own `tan`. 0 when the text is upright.
    float oblique_skew() const {
        if (font_style == FontStyle::Normal) return 0.0f;
        if (!font_style_oblique_stated) return kSyntheticObliqueSkew;
        return std::tan(font_style_oblique_deg * 3.14159265358979323846f / 180.0f);
    }

    /// CSS `font-stretch`, as the percentage CSS Fonts 4 §2.2 makes its
    /// computed value: `100` is `normal`, `condensed` is `75`, and a page may
    /// write a percentage no keyword names. Inherited, like the rest of the
    /// font group, because a face is chosen per run of text and a `<span>`
    /// inside a condensed `<p>` is condensed too.
    ///
    /// It was a computed value with nothing behind it until Phase 1322: the
    /// keyword parsed, inherited, reset by the `font` shorthand and answered
    /// `getComputedStyle` -- and the face the page asked for was never asked
    /// for, because layout measured every run at the normal width. The
    /// percentage is kept rather than the width class because it is what the
    /// cascade computed and what `font-stretch` inherits; `font_width_class`
    /// turns it into the `OS/2.usWidthClass` rung the font layer matches on.
    float font_stretch{100.0f};

    /// The `OS/2.usWidthClass` rung (1..9, 5 normal) this `font-stretch` asks
    /// for. Nearest rung wins; a value between two rungs that is exactly
    /// halfway goes to the narrower one below 100% and the wider one above,
    /// which is the direction CSS Fonts 4 §5.2 searches in and the direction
    /// `pick_face` searches in.
    int font_width_class() const {
        static constexpr float kRungs[9] = {50.0f,  62.5f, 75.0f,  87.5f, 100.0f,
                                            112.5f, 125.0f, 150.0f, 200.0f};
        // A value between two rungs is a tie only when it is exactly halfway
        // (the keywords never are; `font-stretch: 68.75%` is). Above 100% the
        // wider rung takes it, below 100% the narrower one.
        const bool prefer_wider = font_stretch > 100.0f;
        int best = 5;
        float best_distance = -1.0f;
        for (int i = 0; i < 9; ++i) {
            const float distance = std::fabs(font_stretch - kRungs[i]);
            const bool closer = best_distance < 0.0f || distance < best_distance ||
                                (prefer_wider && distance == best_distance);
            if (closer) {
                best_distance = distance;
                best = i + 1;
            }
        }
        return best;
    }

    /// `font-kerning`. Inherited, like the rest of the font group: `none` on a
    /// `<p>` means its `<span>`s are unkerned too, and a property that stopped
    /// at the element would leave the very children that hold the text kerning.
    FontKerning font_kerning{FontKerning::Auto};

    /// Whether the pair adjustments of the face are applied to this text.
    bool kerning_enabled() const { return font_kerning != FontKerning::None; }

    /// `letter-spacing` (CSS Text 3 §3.1) in px; `normal` is 0. Inherited with
    /// the rest of the font group, and it is space *after* every character --
    /// the last one included, which is how Chromium 158 measures it: `abc` at
    /// `10px` is 30px wider, not 20.
    float letter_spacing_px{0.0f};
    /// `word-spacing` in px, added to a space's own advance on top of
    /// `letter-spacing`; `normal` is 0.
    float word_spacing_px{0.0f};

    /// CSS `font-variant-ligatures` and `font-feature-settings` ligature toggles.
    /// Inherited, matching the rest of the font group (`Normal` = Common | Contextual).
    uint8_t font_variant_ligatures{FontVariantLigatures::Normal};
    uint8_t font_feature_lig_enable{0u};
    uint8_t font_feature_lig_disable{0u};

    uint8_t ligature_flags() const {
        const uint8_t asked = static_cast<uint8_t>(
            (font_variant_ligatures | font_feature_lig_enable) & ~font_feature_lig_disable);
        // CSS Text 3 §3.1: "when the effective spacing between two characters
        // is not zero ... user agents should not apply optional ligatures". A
        // ligature glyph stands for two or more characters and takes one
        // letter space where the browser puts one after each of them, so a
        // non-zero `letter-spacing` drops the optional groups — common,
        // contextual, discretionary and historical, which is what Chromium 158
        // does. Required ligatures (`rlig`) are not in this mask and stay.
        if (letter_spacing_px != 0.0f) {
            return static_cast<uint8_t>(
                asked & ~(TrueTypeFont::kLigCommon | TrueTypeFont::kLigContextual |
                          TrueTypeFont::kLigDiscretionary | TrueTypeFont::kLigHistorical));
        }
        return asked;
    }

    /// CSS `font-variant-caps`. Inherited, like the rest of the font group: a
    /// `<p>` that asks for small caps asks for them in the `<span>`s that hold
    /// its words, and a property that stopped at the element would leave the
    /// very children that hold the text in full size.
    FontVariantCaps font_variant_caps{FontVariantCaps::Normal};

    /// The caps features `font-feature-settings` names, enabled and disabled,
    /// as the same bits: §6.5's low-level declaration reaches the same six
    /// tags as the property, and a page may write `"smcp" 1` where the property
    /// has no value for it -- or `"c2sc" 1` without `small-caps`. Inherited
    /// with the rest of the font group.
    uint8_t font_feature_caps_enable{0u};
    uint8_t font_feature_caps_disable{0u};

    /// The features `font-variant-caps`' own value names (CSS Fonts 4 §6.2),
    /// before the low-level declaration is composed over it.
    uint8_t caps_features_of_property() const {
        switch (font_variant_caps) {
        case FontVariantCaps::SmallCaps:
            return CapsFeature::SmallCaps;
        case FontVariantCaps::AllSmallCaps:
            return static_cast<uint8_t>(CapsFeature::SmallCaps | CapsFeature::CapsToSmallCaps);
        case FontVariantCaps::PetiteCaps:
            return CapsFeature::PetiteCaps;
        case FontVariantCaps::AllPetiteCaps:
            return static_cast<uint8_t>(CapsFeature::PetiteCaps | CapsFeature::CapsToPetiteCaps);
        case FontVariantCaps::Unicase:
            return CapsFeature::Unicase;
        case FontVariantCaps::TitlingCaps:
            return CapsFeature::TitlingCaps;
        case FontVariantCaps::Normal:
            break;
        }
        return CapsFeature::None;
    }

    /// What the shaper is asked for: the property's features, with
    /// `font-feature-settings`' caps tags enabled and disabled over them.
    /// CSS Fonts 4 §6.5 has the low-level declaration applied after the
    /// high-level properties, so `font-variant-caps: small-caps` with
    /// `"smcp" 0` asks for nothing and `"c2sc" 1` alone asks for capitals to
    /// become small ones. The composition is the ligature lane's, in the same
    /// order, for the same reason.
    uint8_t caps_flags() const {
        return static_cast<uint8_t>((caps_features_of_property() | font_feature_caps_enable) &
                                    ~font_feature_caps_disable);
    }

    /// The keyword for `getComputedStyle` and for the two shorthands that carry
    /// it (`font`, `font-variant`).
    const char* font_variant_caps_name() const {
        switch (font_variant_caps) {
        case FontVariantCaps::SmallCaps: return "small-caps";
        case FontVariantCaps::AllSmallCaps: return "all-small-caps";
        case FontVariantCaps::PetiteCaps: return "petite-caps";
        case FontVariantCaps::AllPetiteCaps: return "all-petite-caps";
        case FontVariantCaps::Unicase: return "unicase";
        case FontVariantCaps::TitlingCaps: return "titling-caps";
        case FontVariantCaps::Normal: break;
        }
        return "normal";
    }
    /// The `font-family` list exactly as it was written — quotes, commas and
    /// all. It is not resolved here: which file on the host answers to a name
    /// is the font layer's business, and layout is where it is asked, once per
    /// measured run of text. Empty means "inherit whichever family the parent
    /// got", which for the root is the engine's default face.
    std::string font_family;

    /// The element's language, as HTML §3.2.5: the `lang` attribute (or
    /// `xml:lang` on XML), else the nearest ancestor's, else empty ("no
    /// language"). Not a CSS property — it selects the run's OpenType
    /// language system (`LangSys`, Phase 1350): `sr` shapes Cyrillic under
    /// `SRB ` where `ru` shapes it under the script default. Inherited like
    /// the font group it steers, so a `<span>` inside a `<p lang="sr">` is
    /// Serbian too.
    std::string lang;
    // Line height: a -1 sentinel means "not declared" (normal; layout falls
    // back to 1.25 * font_size). line_height holds a computed px length;
    // line_height_number holds a bare unitless multiplier. Both inherit per
    // CSS: a declared multiplier is inherited as a multiplier, a declared
    // length or percentage is inherited as a length.
    float line_height{-1.0f};
    float line_height_number{-1.0f};
    /// `text-align: start` is the initial value (CSS Text 3 §2.1) and what a
    /// `dir`-aware line resolves: `Start` follows `direction`, `Left` does not.
    TextAlign text_align{TextAlign::Start};
    /// `text-indent` (CSS Text 3 §2.1): the first line of a block starts this
    /// far in from the content edge, and later lines start at the edge again.
    /// Inherited. `text_indent` is the used pixels; a share of the block's
    /// own inline-axis inner size is kept apart in `text_indent_percent`
    /// (`kNoPercent` when there is none — and a negative share is a share,
    /// since `text-indent: -10%` hangs the line out) with `text_indent_calc`
    /// the length a `calc()` carried beside it. The share is resolved where
    /// the lines are broken, `layout_inline_formatting_context`, because
    /// that inner size is not named until then — not in
    /// `resolve_percentages`, whose basis is the containing block's width.
    float text_indent{0.0f};
    float text_indent_percent{kNoPercent};
    float text_indent_calc{0.0f};
    TextDecoration text_decoration{TextDecoration::None};
    TextDecorationStyle text_decoration_style{TextDecorationStyle::Solid};
    /// `text-decoration-color: currentcolor` (the initial value) is "not set":
    /// the line is then drawn in whatever `color` the element has at paint
    /// time, so it is never copied from the cascade's current colour.
    bool text_decoration_color_set{false};
    Color text_decoration_color{};
    TextDecorationThickness text_decoration_thickness_kind{TextDecorationThickness::Auto};
    /// px for `Length`; a multiple of the element's font size for `FontRelative`
    /// (`50%` is 0.5, `0.1em` is 0.1). Unused for `Auto` and `FromFont`.
    float text_decoration_thickness{0.0f};
    /// Inherited (CSS Text Decoration 4 §3.1, §3.3), but not part of the
    /// `text-decoration` shorthand, so the shorthand never resets them.
    UnderlinePosition text_underline_position{UnderlinePosition::Auto};
    /// `text-decoration-skip-ink` (CSS Text Decoration 4 §2.4), inherited:
    /// `auto` skips the ink a glyph crosses, `none` draws through it, `all`
    /// skips whether or not a glyph crosses.
    SkipInk text_decoration_skip_ink{SkipInk::Auto};
    UnderlineOffset text_underline_offset_kind{UnderlineOffset::Auto};
    float text_underline_offset{0.0f};
    Direction direction{Direction::Ltr};
    /// The computed `writing-mode` (CSS Writing Modes 3), lowercased. The
    /// engine lays every mode as horizontal — no layout pass reads this —
    /// but a logical inset is mapped to its physical side from it as the
    /// cascade applies the declaration (finding 917), so it has to be part
    /// of the style the mapping reads.
    std::string writing_mode{"horizontal-tb"};
    UnicodeBidi unicode_bidi{UnicodeBidi::Normal};
    WhiteSpace white_space{WhiteSpace::Normal};
    // Break opportunities used by intrinsic sizing. The line breaker does
    // not yet implement these properties (see finding 1164).
    bool word_break_all{false};
    bool overflow_wrap_anywhere{false};
    /// `overflow-wrap: break-word`: the same emergency break as `anywhere`
    /// (CSS Text 4 §5.5) — a word first on its line that still does not fit
    /// is split — but no part of the min-content sizing, where the word stays
    /// whole. Phase 1462's row kept this value unstored; the breaker's
    /// emergency is the only door it opens.
    bool overflow_wrap_break_word{false};
    VerticalAlign vertical_align{VerticalAlign::Baseline};
    Visibility visibility{Visibility::Visible};

    bool is_visible() const { return visibility == Visibility::Visible; }
    bool preserves_newlines() const {
        return white_space == WhiteSpace::Pre || white_space == WhiteSpace::PreWrap ||
               white_space == WhiteSpace::PreLine || white_space == WhiteSpace::BreakSpaces;
    }
    bool preserves_spaces() const {
        return white_space == WhiteSpace::Pre || white_space == WhiteSpace::PreWrap ||
               white_space == WhiteSpace::BreakSpaces;
    }

    bool has_underline() const {
        return (static_cast<uint8_t>(text_decoration) & static_cast<uint8_t>(TextDecoration::Underline)) != 0;
    }
    bool has_line_through() const {
        return (static_cast<uint8_t>(text_decoration) & static_cast<uint8_t>(TextDecoration::LineThrough)) != 0;
    }
    bool has_overline() const {
        return (static_cast<uint8_t>(text_decoration) & static_cast<uint8_t>(TextDecoration::Overline)) != 0;
    }
    bool has_text_decoration() const {
        return text_decoration != TextDecoration::None;
    }
    /// The colour the decoration lines are drawn in.
    Color decoration_color() const {
        return text_decoration_color_set ? text_decoration_color : color;
    }
    /// Every longhand that decides how a decoration line looks. Two boxes
    /// whose lines look different must not merge into one fragment.
    bool same_text_decoration(const ComputedStyle& o) const {
        return text_decoration == o.text_decoration &&
               text_decoration_style == o.text_decoration_style &&
               text_decoration_color_set == o.text_decoration_color_set &&
               text_decoration_color == o.text_decoration_color &&
               text_decoration_thickness_kind == o.text_decoration_thickness_kind &&
               text_decoration_thickness == o.text_decoration_thickness &&
               text_underline_position == o.text_underline_position &&
               text_decoration_skip_ink == o.text_decoration_skip_ink &&
               text_underline_offset_kind == o.text_underline_offset_kind &&
               text_underline_offset == o.text_underline_offset;
    }
    void copy_text_decoration_from(const ComputedStyle& o) {
        text_decoration = o.text_decoration;
        text_decoration_style = o.text_decoration_style;
        text_decoration_color_set = o.text_decoration_color_set;
        text_decoration_color = o.text_decoration_color;
        text_decoration_thickness_kind = o.text_decoration_thickness_kind;
        text_decoration_thickness = o.text_decoration_thickness;
    }

    // The line height layout should use for this element.
    float effective_line_height() const {
        if (line_height_number >= 0.0f) return line_height_number * font_size;
        if (line_height >= 0.0f) return line_height;
        // `normal` (nothing stated, or the keyword itself) is the face's own
        // metrics — ascent, descent and line gap, each rounded to a whole
        // pixel — not a flat 1.25em of the font size: Chromium draws a 16px
        // DejaVu line 19 high and a 100px one 117, where 1.25em says 20 and
        // 125 (Phase 1198; the row of `docs/tasks/1070-an-open-dialog-…`).
        return FontRenderer::instance().normal_line_height(font_size, font_weight,
                                                           font_family,
                                                           font_style != FontStyle::Normal,
                                                           font_width_class());
    }

    /// The percentage-free part of a `calc()` length that also carries a
    /// percentage. CSS Values 4 §10.1 makes `calc(50% + 2px)` a length and a
    /// percentage at once: the length part is known while the cascade runs and
    /// the share is not, because for these properties the share is of the
    /// containing block and the cascade is not told what that is. Layout adds
    /// the two once it is (CSS 2.1 §10.3.7 and following), so a bare
    /// percentage -- which has always been worth zero of a length -- and
    /// `calc(50% + 0px)` land on the same number.
    ///
    /// Only meaningful where the matching `*_percent` field is set: a
    /// calculation with no percentage in it is a length and is resolved in the
    /// cascade like any other. Finding 199 left this half open, resolving the
    /// share against the viewport instead, where no containing block exists.
    struct CalcParts {
        float width{0.0f};
        float height{0.0f};
        float min_width{0.0f};
        float max_width{0.0f};
        float min_height{0.0f};
        float max_height{0.0f};
        EdgeSizes margin{};
        EdgeSizes padding{};
        EdgeSizes inset{};

        // A `min()`, `max()` or `clamp()` that compares a percentage against a
        // length: the comparison is a magnitude comparison, and a percentage
        // is not a magnitude until it has the containing block to be a share
        // of (CSS Values 4 §10.1). The cascade has no such block, so the
        // expression is kept whole here -- its canonical text -- and
        // `LayoutBox::resolve_percentages` answers it where the block is
        // named. One record for the whole style, empty (and usually null) for
        // a style with no such value, so the common style carries only the
        // pointer and the `calc()` length parts above stay the whole cost of
        // the ordinary case.
        struct Deferred {
            enum Slot : std::size_t {
                kWidth, kHeight, kMinWidth, kMaxWidth, kMinHeight, kMaxHeight,
                kMarginTop, kMarginRight, kMarginBottom, kMarginLeft,
                kPaddingTop, kPaddingRight, kPaddingBottom, kPaddingLeft,
                kInsetTop, kInsetRight, kInsetBottom, kInsetLeft,
                kTextIndent, kCount
            };
            std::array<std::string, kCount> expr{};

            bool empty() const {
                for (const auto& text : expr) {
                    if (!text.empty()) return false;
                }
                return true;
            }
            bool operator==(const Deferred& other) const = default;
        };
        std::shared_ptr<const Deferred> deferred;

        // Copy-on-write: a style is built by one declaration at a time, and
        // the record is shared between the styles that inherit it.
        void set_deferred(Deferred::Slot slot, std::string text) {
            auto record = std::make_shared<Deferred>();
            if (deferred) *record = *deferred;
            record->expr[slot] = std::move(text);
            deferred = record;
        }

        // Part of the style's identity: two boxes whose `calc()` length parts
        // differ must not share one cached style, and the pool compares with
        // this (the hash below is a key, not a proof).
        bool operator==(const CalcParts& other) const {
            if (width != other.width || height != other.height || min_width != other.min_width ||
                max_width != other.max_width || min_height != other.min_height ||
                max_height != other.max_height || margin != other.margin || padding != other.padding ||
                inset != other.inset) {
                return false;
            }
            if (deferred.get() == other.deferred.get()) return true;
            if (!deferred || !other.deferred) return false;
            return *deferred == *other.deferred;
        }
    };
    CalcParts calc_parts{};

    bool has_percent_lengths() const {
        return width_percent != kNoPercent || height_percent != kNoPercent ||
               min_width_percent != kNoPercent || max_width_percent != kNoPercent ||
               min_height_percent != kNoPercent || max_height_percent != kNoPercent ||
               margin_percent.top != kNoPercent || margin_percent.right != kNoPercent ||
               margin_percent.bottom != kNoPercent || margin_percent.left != kNoPercent ||
               padding_percent.top != kNoPercent || padding_percent.right != kNoPercent ||
               padding_percent.bottom != kNoPercent || padding_percent.left != kNoPercent ||
               (calc_parts.deferred && !calc_parts.deferred->empty());
    }

    // Floats and clearance (CSS 2.1, sections 9.5 and 9.5.2)
    FloatType float_type{FloatType::None};
    ClearType clear_type{ClearType::None};
    Overflow overflow{Overflow::Visible};

    // Tables: border model and the space between cells (CSS 2.1 17.6.1-2).
    BorderCollapse border_collapse{BorderCollapse::Separate};
    float border_spacing_x{0.0f};
    float border_spacing_y{0.0f};
    TableLayout table_layout{TableLayout::Auto};
    EmptyCells empty_cells{EmptyCells::Show};
    CaptionSide caption_side{CaptionSide::Top};

    // Positioning properties
    Position position{Position::Static};
    float top{0.0f};
    float right{0.0f};
    float bottom{0.0f};
    float left{0.0f};
    // Keep the signed percentage component until the containing block is known.
    EdgeSizes inset_percent{};
    // The length part of a `calc()` inset is added to its share here, the one
    // place the two are ever combined: `top: calc(10% + 4px)` is 4px plus a
    // tenth of the containing block's height, and both are known by now.
    EdgeSizes used_insets(float width, float height) const {
        return {top + calc_parts.inset.top + height * inset_percent.top / 100,
                right + calc_parts.inset.right + width * inset_percent.right / 100,
                bottom + calc_parts.inset.bottom + height * inset_percent.bottom / 100,
                left + calc_parts.inset.left + width * inset_percent.left / 100};
    }
    bool has_top{false};
    bool has_right{false};
    bool has_bottom{false};
    bool has_left{false};
    int z_index{0};
    bool has_z_index{false};

    // Box Sizing & Constraints
    BoxSizing box_sizing{BoxSizing::ContentBox};
    /// `aspect-ratio` (CSS Sizing 4 §5.1): the box's preferred ratio as the
    /// number written, `aspect_ratio_num / aspect_ratio_den`. A `<ratio>` in
    /// the value sets `aspect_ratio_set`; `auto` beside it sets
    /// `aspect_ratio_auto` (the initial value is `auto` alone). Layout asks
    /// these for a used size (row 155); `getComputedStyle` answers from the
    /// declaration, not from here.
    float aspect_ratio_num{0.0f};
    float aspect_ratio_den{1.0f};
    bool aspect_ratio_set{false};
    bool aspect_ratio_auto{true};
    float min_width{-1.0f};
    float max_width{-1.0f};
    float min_height{-1.0f};
    float max_height{-1.0f};
    bool margin_top_auto{false};
    bool margin_bottom_auto{false};
    bool margin_left_auto{false};
    bool margin_right_auto{false};

    // Flexbox properties
    FlexDirection flex_direction{FlexDirection::Row};
    FlexWrap flex_wrap{FlexWrap::NoWrap};
    JustifyContent justify_content{JustifyContent::Normal};
    AlignItems align_items{AlignItems::Stretch};
    AlignContent align_content{AlignContent::Stretch};
    AlignSelf align_self{AlignSelf::Auto};
    /// `align-self: baseline` or `first baseline` (CSS Align 3 §5.2): an item that
    /// participates in baseline alignment. Layout still places it as `auto`;
    /// the baseline of an `inline-flex` box reads it (Phase 1546).
    bool align_self_baseline{false};
    /// `order` (CSS Flexbox 1 §5.4). Layout places items in document order; the
    /// baseline of an `inline-flex` box reads it (Phase 1546).
    int flex_order{0};
    AlignItems justify_items{AlignItems::Stretch};
    AlignSelf justify_self{AlignSelf::Auto};
    float gap{0.0f};
    // A percentage gap keeps its number here (`kNoPercent` when the value
    // was a length): `parse_length` has no containing block to resolve it
    // against, and the layout stage resolves it against the content box in
    // the gap's own axis (Box Alignment 3 §8.3).
    float gap_percent{kNoPercent};
    float flex_grow{0.0f};
    float flex_shrink{1.0f};
    float flex_basis{-1.0f}; // -1 indicates auto

    // Grid properties
    // CSS Multi-column 1: `column-count` and the `columns` shorthand, as the
    // number of columns, with `column-width` tracked only so that either alone
    // makes a multicol container. The engine lays no columns out -- the box is
    // an ordinary block -- but a multicol container is its own formatting
    // context, so it keeps its first child's top margin, and a *break* at the
    // end of a column truncates the last child's bottom margin, which is
    // measurable (Phase 1070).
    int column_count{0};      // 0: `column-count` is auto or never set
    float column_width{0.0f}; // 0: `column-width` is auto or never set
    std::vector<float> grid_template_columns; // >0: fixed px, <0: fr units (-1.0f = 1fr)
    std::vector<float> grid_template_rows;
    float grid_column_gap{0.0f};
    float grid_row_gap{0.0f};
    float grid_column_gap_percent{kNoPercent};
    float grid_row_gap_percent{kNoPercent};

    // Modern Grid Track definition (minmax, auto-fit/auto-fill, repeat)
    struct GridTrackDef {
        float min_px{0.0f};
        float max_px{0.0f};
        float max_fr{0.0f}; // if > 0, fractional track
        bool is_auto_fit{false};
        bool is_auto_fill{false};

        bool operator==(const GridTrackDef& other) const = default;
    };

    std::vector<GridTrackDef> grid_col_track_defs;
    std::vector<GridTrackDef> grid_row_track_defs;
    bool grid_auto_fit_columns{false};
    GridTrackDef grid_auto_fit_def;

    // The list that sizes the implicit tracks: `grid-auto-rows` on rows and
    // `grid-auto-columns` on columns (CSS Grid §7.6 and §8.5), cycled over them
    // when there are more tracks than entries. `max_px < 0` is `auto`, a track
    // sized by its content and not bounded; `max_px == min_px` is a fixed size.
    // Empty is `auto` for all.
    struct GridAutoRowDef {
        float min_px{0.0f};
        float max_px{-1.0f};

        bool operator==(const GridAutoRowDef& other) const = default;
    };
    std::vector<GridAutoRowDef> grid_auto_rows;
    std::vector<GridAutoRowDef> grid_auto_columns;
    /// `grid-auto-flow` (CSS Grid §7.7): bit 1 is `column` (the auto-placement
    /// fills a column before the next), bit 2 is `dense`. Zero is `row`.
    static constexpr uint8_t kGridFlowColumn = 1;
    static constexpr uint8_t kGridFlowDense = 2;
    uint8_t grid_auto_flow{0};

    // CSS UI appearance is non-inherited; the UA gives checkbox/radio auto.
    Appearance appearance{Appearance::None};

    // Transitions and Animations
    float opacity{1.0f};
    std::string animation_name;
    float animation_duration{0.0f}; // in seconds
    TimingFunction animation_timing_function{TimingFunction::Ease};
    float animation_iteration_count{1.0f}; // -1 for infinite
    std::string transition_property;
    float transition_duration{0.0f};
    TimingFunction transition_timing_function{TimingFunction::Ease};
    float transition_delay{0.0f};

    // 2D Transforms
    bool has_transform{false};
    TransformMatrix2D transform_matrix{TransformMatrix2D::identity()};
    std::string transform_str;
    std::string transform_origin; // empty means default "50% 50%"
    // Individual transform properties (CSS Transforms 2 §3): the declared value,
    // empty for `none`. They compose before `transform`, in that order.
    std::string translate_str;
    std::string rotate_str;
    std::string scale_str;
    // `clip-path` and `clip` as declared (empty for none and auto). Painted by
    // PaintCommand: `clip-path: inset()` and `clip: rect()` only.
    std::string clip_path_str;
    std::string clip_str;

    // CSS Custom Properties (Variables)
    std::unordered_map<std::string, std::string> custom_properties;

    // Filters
    std::vector<FilterFunction> filters;
    std::vector<FilterFunction> backdrop_filters;

    // Grid Template Areas
    struct GridAreaRect {
        int row_start{1};
        int row_end{2};
        int col_start{1};
        int col_end{2};

        bool operator==(const GridAreaRect& other) const = default;
    };
    std::unordered_map<std::string, GridAreaRect> grid_named_areas;
    std::string grid_area_name;
    int grid_row_start{0};
    int grid_row_end{0};
    int grid_column_start{0};
    int grid_column_end{0};
    // `span N` on a side: the count, with the side's line left at 0 (auto).
    int grid_row_start_span{0};
    int grid_row_end_span{0};
    int grid_column_start_span{0};
    int grid_column_end_span{0};

    // Containment
    uint8_t containment{0};
    ContainerType container_type{ContainerType::Normal};
    bool contains_layout() const { return (containment & static_cast<uint8_t>(Containment::Layout)) != 0; }
    bool contains_paint() const { return (containment & static_cast<uint8_t>(Containment::Paint)) != 0; }
    bool contains_size() const { return (containment & static_cast<uint8_t>(Containment::Size)) != 0; }

    bool is_block() const { return display == Display::Block || display == Display::FlowRoot; }
    bool is_inline_block() const {
        return display == Display::InlineBlock ||
               (inline_outside && (display == Display::Flex || display == Display::Grid ||
                                   display == Display::InlineFlex || display == Display::InlineGrid ||
                                   display == Display::Table || display == Display::InlineTable));
    }
    bool is_table() const { return display == Display::Table || display == Display::InlineTable; }
    bool is_inline_table() const { return display == Display::InlineTable; }
    bool is_table_row() const { return display == Display::TableRow; }
    bool is_table_cell() const { return display == Display::TableCell; }
    bool is_table_caption() const { return display == Display::TableCaption; }
    bool is_table_row_group() const { return display == Display::TableRowGroup; }
    bool is_table_column() const { return display == Display::TableColumn; }
    bool is_table_column_group() const { return display == Display::TableColumnGroup; }
    bool is_table_internal() const {
        return is_table_row() || is_table_cell() || is_table_row_group() ||
               is_table_column() || is_table_column_group();
    }
    /// True for boxes that participate as block-level boxes in normal flow.
    bool is_block_level() const {
        if (inline_outside && (display == Display::Flex || display == Display::Grid ||
                               display == Display::InlineFlex || display == Display::InlineGrid ||
                               display == Display::Table || display == Display::InlineTable)) return false;
        return display == Display::Block || display == Display::FlowRoot ||
               display == Display::ListItem || display == Display::Flex ||
               display == Display::Grid || display == Display::Table ||
               display == Display::TableRow || display == Display::TableCell ||
               display == Display::TableRowGroup;
    }
    bool is_floated() const { return float_type != FloatType::None; }
    bool is_inline() const { return display == Display::Inline; }
    /// Any flex container, `inline flex` included: what lays out as a flex
    /// formatting context (the box type follows this in `build_boxes`).
    bool is_flex() const { return display == Display::Flex || display == Display::InlineFlex; }
    bool is_grid() const { return display == Display::Grid || display == Display::InlineGrid; }
    bool is_inline_flex() const { return display == Display::InlineFlex; }
    bool is_inline_grid() const { return display == Display::InlineGrid; }
    /// An atomic inline-level box: `inline-block`, `inline flex`, `inline grid`,
    /// or `inline table` (CSS Display 3 §2.1). Whether a box takes part in its
    /// parent's line as one unbreakable piece asks this, not the box type --
    /// the same reason as `is_block_level_box` in `LayoutTree.cpp`.
    bool is_atomic_inline() const {
        return display == Display::InlineBlock || display == Display::InlineFlex ||
               display == Display::InlineGrid || display == Display::InlineTable;
    }
    bool is_none() const { return display == Display::None; }
    /// `display: contents` -- no box of its own, children spliced into the
    /// parent. See `Display::Contents`.
    bool is_contents() const { return display == Display::Contents; }
    /// `list-item` -- a block-level principal box with a marker box outside it
    /// (CSS Lists 3). The principal box lays out as a block; `is_block_level`
    /// says so for every question that is only about the level.
    bool is_list_item() const { return display == Display::ListItem; }

    bool is_positioned() const { return position != Position::Static; }
    bool is_out_of_flow() const { return position == Position::Absolute || position == Position::Fixed; }

    // Every member, in the order they are declared: the compiler writes it,
    // so a property added to this struct cannot be left out of it.
    // ComputedStylePool shares one style between boxes whose styles compare
    // equal; while this was written by hand, a member missing here was a
    // property that every such box silently took from another (font_style,
    // when Phase 78 met Phase 71). hash() is still by hand, and a member
    // missing there costs a longer bucket and nothing else.
    /// The `list-style-type` the marker box of a `list-item` draws (CSS Lists
    /// 3 §3). It inherits, and its initial value is `disc`.
    ListStyleType list_style_type = ListStyleType::Disc;
    bool operator==(const ComputedStyle& other) const = default;
    std::size_t hash() const;
};

using SharedComputedStyle = std::shared_ptr<const ComputedStyle>;

/// A generated box's decoded `url()` background images (Phase 1106), carried by the style the
/// box was made with. A generated box has no node for the painter to read its element's images
/// through, and its layers are its own: `inherit` takes the element's, a `url()` written on the
/// pseudo-element does not. So the style of such a box is not the pool's shared one, which boxes
/// with other images would share, but a style of its own whose deleter holds the images:
/// `std::get_deleter` reads them back, and a style without this deleter is no generated box with
/// images. The images die with the style, and the style with the box. `LayoutBox` has a byte
/// budget (tests/suites/423), which is why nothing is added to the box itself.
struct GeneratedBackgroundDeleter {
    std::shared_ptr<const std::vector<std::shared_ptr<ImageData>>> images;
    void operator()(const ComputedStyle* style) const { delete style; }
};

/// The generated box's own `url()` background images, when its style carries them; an empty list
/// for every other style.
inline const std::vector<std::shared_ptr<ImageData>>& generated_background_images(
    const SharedComputedStyle& style) {
    static const std::vector<std::shared_ptr<ImageData>> kNone;
    if (const GeneratedBackgroundDeleter* deleter = std::get_deleter<GeneratedBackgroundDeleter>(style)) {
        return *deleter->images;
    }
    return kNone;
}

/// Process-lifetime canonical empty/default ComputedStyle shared across empty
/// boxes, fragments, and unstyled text nodes.
const SharedComputedStyle& default_computed_style();

/// Deduplicates identical ComputedStyle objects during layout tree construction
/// and inline formatting so repeated elements and fragments share one immutable
/// style instance instead of copying the full struct per box and word.
class ComputedStylePool {
public:
    ComputedStylePool();

    SharedComputedStyle intern(ComputedStyle&& style);
    SharedComputedStyle intern(const ComputedStyle& style);
    SharedComputedStyle inherited_only(const SharedComputedStyle& parent, Display display = Display::Inline);

    /// The style of a generated box that has `url()` background images (Phase 1106): a style of
    /// its own, carrying the decoded images in its deleter. The pool keeps it for as long as the
    /// pool lives, as it keeps every style it has interned: `inherited_only` remembers a parent
    /// style by its address, and a style that died while the pool lived could be asked for again
    /// by another one that took its place.
    SharedComputedStyle intern_generated(ComputedStyle&& style,
                                         std::vector<std::shared_ptr<ImageData>> images);

    std::size_t unique_count() const;

private:
    std::unordered_map<std::size_t, std::vector<SharedComputedStyle>> m_buckets;
    std::unordered_map<const ComputedStyle*, SharedComputedStyle> m_inherited_inline_cache;
    std::unordered_map<const ComputedStyle*, SharedComputedStyle> m_inherited_block_cache;
    std::vector<SharedComputedStyle> m_generated;
};

class StyleResolver {
public:
    StyleResolver();

    void add_stylesheet(const StyleSheet& sheet);
    void set_viewport(float w, float h) { m_viewport_width = w; m_viewport_height = h; }
    float viewport_width() const { return m_viewport_width; }
    float viewport_height() const { return m_viewport_height; }
    void set_device_viewport(float w, float h) { m_device_width = w; m_device_height = h; }
    float device_width() const { return m_device_width >= 0.0f ? m_device_width : m_viewport_width; }
    float device_height() const { return m_device_height >= 0.0f ? m_device_height : m_viewport_height; }

    /// `flat_parent`, when given, is the computed style of the element's parent
    /// in the flat tree where that parent makes no box of its own (a
    /// `display: contents` element, a slot's fallback): only the background
    /// `inherit` reads it. Null means the parent is `parent_style`.
    ComputedStyle resolve_style(const std::shared_ptr<Element>& element, const ComputedStyle* parent_style = nullptr,
                                const ComputedStyle* flat_parent = nullptr) const;

    /// A length as a declaration writes one, in pixels: `50%` answers its
    /// share (`50`), which is what the HTML `width` and `height` attributes of
    /// a replaced element need when they carry one — `width="50%"` is half the
    /// containing block and not fifty pixels. Public because layout reads the
    /// attribute, which no declaration wrote.
    float length_value(std::string_view val, float default_val = 0.0f) const { return parse_length(val, default_val); }

    /// The style of `element`'s `::before` (`which` 1) or `::after` (`which` 2)
    /// box, computed against the element's own style: what the standard calls
    /// the pseudo-element's computed values. Only selectors that name that
    /// pseudo-element take part, which is why the ordinary matcher cannot be
    /// used -- it rejects every `::` selector (Phase 215). `base` is what the
    /// box starts from: the element's style, or (CSS Pseudo-Elements 4 §2)
    /// only what inherits from it. `inherit_from` is the element's style, the
    /// one an `inherit` keyword takes its value from; without it that is `base`.
    ComputedStyle resolve_pseudo_element(const std::shared_ptr<Element>& element, int which,
                                         const ComputedStyle& base,
                                         const ComputedStyle* inherit_from = nullptr) const;
    /// Whether `selector` -- which must name pseudo-element `which` -- applies
    /// to `element`. The ordinary matcher refuses every `::` selector.
    bool matches_selector_for_pseudo(const std::shared_ptr<Element>& element,
                                     const Selector& selector, int which) const;

    /// `::part(name)` (CSS Shadow Parts §3): the name a selector's subject
    /// pseudo-element names, false for any other selector.
    static bool part_name_of(const Selector& selector, std::string& name);
    /// Whether `host` matches what precedes the subject `::part()` of
    /// `selector`; the pseudo-element left out and its type counted in
    /// `out_spec`, as CSS Selectors 4 §17 counts it.
    bool matches_part_of_host(const std::shared_ptr<Element>& host, const Selector& selector,
                              Specificity* out_spec) const;

    /// The style of `element`'s `::backdrop` (CSS Positioned Layout 4 §7.2):
    /// the box the size of the viewport that an element in the top layer has
    /// beneath it. The pseudo-element inherits from nothing, so every property
    /// starts at its initial value; the UA sheet's own `::backdrop` rules and
    /// the author's are cascaded over that. `which` 3 is `::backdrop` in the
    /// `which` of the two functions above.
    ComputedStyle resolve_backdrop(const std::shared_ptr<Element>& element) const;

    /// The cascade shared by the pseudo-elements: the rules that name `which`
    /// and match `element`, applied to `style` in cascade order.
    ComputedStyle cascade_pseudo_element(const std::shared_ptr<Element>& element, int which,
                                         ComputedStyle style, bool with_user_agent_sheet) const;

    const KeyframesRule* find_keyframes(const std::string& name) const;
    void apply_animation(ComputedStyle& style, float elapsed_seconds) const;
    static void interpolate_styles(ComputedStyle& target, const ComputedStyle& from, const ComputedStyle& to, float t);

    // CSS Variables and Calc Resolvers
    std::string resolve_var_functions(const std::string& value, const std::unordered_map<std::string, std::string>& custom_props, int depth = 0, bool* invalid = nullptr) const;
    /// `valid`, when given, is set to false for an expression that cannot be
    /// evaluated (it nests more deeply than the parser follows).
    float evaluate_calc_expression(std::string_view expr, float reference_size = 0.0f, bool* valid = nullptr) const;
    std::string resolve_calc_functions(const std::string& value, float reference_size = 0.0f) const;
    /// Evaluate a `content` declaration for a pseudo-element. Handles a list of
    /// strings and `attr()` (with optional fallback), `open-quote` /
    /// `close-quote`, and skips `url()` / `counter()` items rather than
    /// treating the whole declaration as invalid (Phase 364).
    std::string evaluate_content(const std::string& raw, const Element* element,
                                 const std::unordered_map<std::string, std::string>& vars) const;
    /// Counter-aware evaluation: `counter()` and `counters()` are resolved
    /// against `counters` (each counter is a stack of ints for nesting).
    /// When `counters` is null, counter items are skipped (Phase 364 compat).
    /// `plain`, when given, is set to false when the list holds anything but
    /// the text components -- strings, `attr()`, `counter()`, `counters()` and
    /// the quote keywords: an unknown ident or function, a `url()`, a `var()`
    /// that was not substituted, or a stray character. The text is still
    /// evaluated as before; a reader that cannot stand behind a list it does
    /// not understand asks for this (Phase 1249).
    std::string evaluate_content(const std::string& raw, const Element* element,
                                 const std::unordered_map<std::string, std::string>& vars,
                                 const std::unordered_map<std::string, std::vector<int>>* counters,
                                 bool* plain = nullptr,
                                 const ComputedStyle* quote_style = nullptr,
                                 int* quote_depth = nullptr) const;
    /// Parse `counter-*` properties into `ComputedStyle` (Phase 379).
    static std::vector<CounterOp> parse_counter_ops(const std::string& raw, int default_value);

private:
    struct IndexedSelector {
        std::size_t sheet_index;
        std::size_t rule_index;
        std::size_t selector_index;
        std::size_t source_order;
    };
    struct SelectorIndex {
        std::unordered_map<std::string, std::vector<IndexedSelector>> by_id;
        std::unordered_map<std::string, std::vector<IndexedSelector>> by_class;
        std::unordered_map<std::string, std::vector<IndexedSelector>> by_tag;
        std::vector<IndexedSelector> universal;
    };

    static StyleSheet default_user_agent_stylesheet();
    static void index_sheet(SelectorIndex& index, const StyleSheet& sheet,
                            std::size_t sheet_index, std::size_t& source_order);
    std::vector<IndexedSelector> indexed_candidates(const std::shared_ptr<Element>& element) const;
    bool matches_selector(const std::shared_ptr<Element>& element, const Selector& selector) const;
    bool match_selector_impl(const std::shared_ptr<Element>& element, const Selector& selector, Specificity* out_spec) const;
    bool matches_simple_selector(const std::shared_ptr<Element>& element, const SimpleSelector& sel) const;

    void apply_declaration(ComputedStyle& style, const std::string& prop, const std::string& val) const;
    /// CSS Cascade 5 §2 `all`: the longhands one `all` declaration covers.
    /// `direction` and `unicode-bidi` are the two it does not (CSS Writing
    /// Modes gives `all` no say over them, since changing them mid-cascade
    /// would renumber every logical property below it), and custom
    /// properties are outside it too. Returned by reference so the ~200
    /// names are built once.
    static const std::vector<std::string>& all_longhands();
    // `revert` and `revert-layer` both roll a property back to an earlier
    // origin; with one origin group here they answer alike.
    static bool is_revert_value(const std::string& keyword);
    /// Applies a single longhand property (no shorthand expansion).
    /// `prop` is by value: a logical size is mapped to the physical one it
    /// names before anything else is done with it, so every branch below reads
    /// the name the box is actually sized by.
    void apply_longhand(ComputedStyle& style, std::string prop, const std::string& val) const;
    /// `text-decoration-thickness`: `auto`, `from-font`, a length or a
    /// percentage/`em` (kind and value). False for anything else.
    bool parse_decoration_thickness(std::string_view val, TextDecorationThickness& kind, float& value) const;
    /// `text-underline-offset`: `auto`, a length, or a percentage/`em` of the
    /// element's font size (kind and value). False for anything else.
    bool parse_underline_offset(std::string_view val, UnderlineOffset& kind, float& value) const;
    /// `text-decoration`: its line, style, colour and thickness, each in any
    /// order, the omitted ones reset (CSS Text Decoration 3 §2.1). A value with
    /// any part it cannot read changes nothing and returns false.
    bool apply_text_decoration_shorthand(ComputedStyle& style, std::string_view val) const;
    /// Expands CSS shorthands (margin, padding, border, background, font, ...)
    /// into longhand declarations. Returns false when `prop` is not a shorthand.
    bool expand_shorthand(const std::string& prop, const std::string& val,
                          std::vector<std::pair<std::string, std::string>>& out) const;
    float parse_length(std::string_view val, float default_val = 0.0f) const;
    bool parse_grid_auto_rows(std::string_view val, std::vector<ComputedStyle::GridAutoRowDef>& out) const;
    EdgeSizes parse_box_edges(std::string_view val, EdgeSizes* percent_out = nullptr) const;
    bool container_queries_match(const std::shared_ptr<Element>& element, const std::vector<ContainerPrelude>& queries) const;
    /// The inline size of the query container of `element` for a query that
    /// names `name` (empty: any container): the nearest ancestor container of
    /// that name, or -1 when there is none or its width is not definite.
    float query_container_inline_size(const std::shared_ptr<Element>& element, const std::string& name = {}) const;
    /// Whether an ancestor of `element` is a query container of the name
    /// `name`, whatever its `container-type`: what a `@container` with a name
    /// and no condition asks for.
    bool has_named_container_ancestor(const std::shared_ptr<Element>& element, const std::string& name) const;
    /// The type of a query container, read fast: its own declarations first,
    /// then the author sheets, each rule asked of the element by its
    /// selectors (an id in one is the quick answer the #820 nest needs; the
    /// matcher covers a class, a type and every other way of naming it).
    ContainerType fast_container_type(const std::shared_ptr<Element>& el) const;
    /// The `container-name` of `element`, read as `fast_container_type` reads
    /// its type: its own declarations first, then the author sheets.
    std::vector<std::string> fast_container_names(const std::shared_ptr<Element>& el) const;
    /// The inline size of `el` as its `width` declares it: a length as
    /// written, a percentage of its containing block's own width, and
    /// `auto` — the containing block's width (its decoration is not
    /// subtracted: the row's cases have none) — each resolved up the tree,
    /// the initial containing block being the viewport. -1 when the chain
    /// holds a width this does not read (finding 1275).
    float fast_width_px(const std::shared_ptr<Element>& el) const;
    /// The block size of `el` as its `height` declares it, the mirror of
    /// `fast_width_px` on the block axis: a length as written, or a
    /// percentage of its containing block's own height, each resolved up the
    /// tree, the initial containing block being the viewport. A block size is
    /// definite only when the box declares one, so `height: auto` and what
    /// this cannot read answer -1 (an indefinite block size; the inline-size
    /// `auto` of `fast_width_px` is definite for a block box, a block size
    /// `auto` is not). What a container query's block-axis feature is read
    /// against (task 876).
    float fast_height_px(const std::shared_ptr<Element>& el) const;
    /// The inline and block sizes of the query container of `element` for a
    /// query that names `name` (empty: any container), selected the way CSS
    /// Conditional 5 §5.4 selects it: the nearest ancestor that is a valid
    /// query container for every feature in the query. `needs_block` is
    /// whether the query asks for the block axis; then an `inline-size`
    /// ancestor is not a valid query container and is passed over, so an
    /// outer `size` one answers. `inline_out`/`block_out` receive the two
    /// sizes, each -1 when there is no such container or that size is not
    /// definite.
    void query_container_sizes(const std::shared_ptr<Element>& element, const std::string& name,
                               bool needs_block, float& inline_out, float& block_out) const;
    bool get_inline_property(const Element& el, const std::string& prop, std::string& out) const;

    // The legacy UA sheet declares an opaque white body, although the initial
    // CSS background is transparent. Normalize it at the same UA origin: an
    // author rule (even `*`, or one inside a layer) must still be able to set
    // white deliberately. Keep this correction beside the UA sheet rather
    // than treating a computed white color as evidence of where it came from.
    // Once the old declaration is removed from default_user_agent_stylesheet,
    // this one-rule normalization can be removed too.
    struct UserAgentSheet : StyleSheet {
        explicit UserAgentSheet(StyleSheet sheet) : StyleSheet(std::move(sheet)) {}
    };

    UserAgentSheet m_ua_sheet;
    std::vector<StyleSheet> m_author_sheets;
    SelectorIndex m_author_selector_index;
    std::vector<std::string> m_layer_order;
    std::size_t m_next_author_selector_order{0};
    float m_viewport_width{800.0f};
    float m_viewport_height{600.0f};
    float m_device_width{-1.0f};
    float m_device_height{-1.0f};
    // Font size used to resolve em/ex/ch units for the element being resolved.
    mutable float m_em_base{16.0f};
    // The style `inherit` takes a value from while the element is cascaded:
    // its parent's, or the element's own style for a pseudo-element. Set and
    // restored around each resolve (null outside one, where `inherit` keeps
    // the initial value, as before). Read by the text-decoration longhands,
    // which do not inherit by default but take the parent's value on `inherit`.
    mutable const ComputedStyle* m_inherit_parent{nullptr};
    /// True while the element being resolved is assigned to a slot, or is a child
    /// of `details`: its parent for inheritance is then the slot (CSS Shadow DOM
    /// §3.2, the flat tree), which has no background, not the element above it.
    mutable bool m_inherit_parent_is_slot{false};
    /// The flat-tree parent's style when it makes no box (see `resolve_style`).
    mutable const ComputedStyle* m_flat_parent{nullptr};
    /// The writing mode the element's own cascade ends with, known before its
    /// declarations are replayed so that a logical `inline-size` is the axis
    /// the mode gives it whichever order the two were declared in: Chromium
    /// 158 lays `inline-size: 50px; writing-mode: vertical-rl` out 12 by 50,
    /// and the reverse order the same. Empty outside a resolve, where the mode
    /// already applied is the one to use.
    mutable std::string m_cascade_writing_mode;
    /// The parent `inherit` takes for a background longhand: none for a slotted
    /// child, so the initial value is kept, as the browser shows; otherwise the
    /// flat-tree parent, which is the box parent unless it makes no box.
    const ComputedStyle* background_inherit_parent() const {
        if (m_inherit_parent_is_slot) return nullptr;
        return m_flat_parent ? m_flat_parent : m_inherit_parent;
    }
    mutable float m_root_font_size{16.0f};
    struct DescPrefixEntry {
        const Node* parent{nullptr};
        std::size_t prefix{0};
    };
    mutable std::unordered_map<const Element*, std::size_t> m_depth_cache;
    mutable std::unordered_map<const Element*, float> m_container_inline_cache;
    mutable std::unordered_map<const Element*, std::unordered_map<std::string, float>> m_named_container_inline_cache;
    /// The query-container sizes of task 876, keyed by element, then by a
    /// name composed with whether the query needs the block axis: the
    /// selection (which ancestor) depends on that, so the inline and block
    /// sizes of one query are cached apart from another's.
    mutable std::unordered_map<const Element*, std::unordered_map<std::string, std::pair<float, float>>> m_container_size_cache;
    mutable std::unordered_map<const Selector*, std::unordered_map<const Element*, DescPrefixEntry>> m_desc_prefix_cache;

    int layer_rank(const std::string& layer_name) const;
};

} // namespace litebird
