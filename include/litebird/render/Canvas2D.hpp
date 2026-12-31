#pragma once

#include "litebird/render/ImageDecoder.hpp"
#include "litebird/render/FontRenderer.hpp"
#include "litebird/render/ImageFilter.hpp"
#include "litebird/render/Path2D.hpp"
#include "litebird/common/Color.hpp"
#include "litebird/common/Geometry.hpp"
#include "litebird/js/JsValue.hpp"
#include <vector>
#include <string>
#include <string_view>
#include <memory>
#include <string>
#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>

namespace litebird {

enum class FillRule {
    NonZero,
    EvenOdd
};

enum class GradientSpread {
    Pad,
    Reflect,
    Repeat
};

struct ColorStop {
    float offset{0.0f}; // 0.0 to 1.0
    Color color;
};

class CanvasGradient {
public:
    enum class Type { Linear, Radial, Conic } type{Type::Linear};
    // Linear coordinates: (x0, y0) -> (x1, y1)
    // Radial coordinates: start circle (x0, y0, r0) -> end circle (x1, y1, r1)
    // Conic: the centre is (x0, y0) and `start_angle` (radians, from the
    // positive x axis, clockwise as the canvas' y axis grows down) is where
    // `t` is 0. §4.12.5.1's `createConicGradient` is the only way to make one.
    float x0{0.0f}, y0{0.0f}, x1{0.0f}, y1{0.0f};
    float start_angle{0.0f};
    float r0{0.0f}, r1{0.0f};
    GradientSpread spread{GradientSpread::Pad};
    TransformMatrix2D transform{TransformMatrix2D::identity()};
    std::vector<ColorStop> stops;

    void add_color_stop(float offset, const Color& color) {
        stops.push_back({std::clamp(offset, 0.0f, 1.0f), color});
        std::stable_sort(stops.begin(), stops.end(), [](const ColorStop& a, const ColorStop& b) {
            return a.offset < b.offset;
        });
    }

    Color sample_at(float px, float py) const;
    JsValue to_js_value(std::shared_ptr<CanvasGradient> self);
};

/// One halved level of a bitmap (Phase 885): texel (x, y) is the area
/// average of the 2x2 block of the level above that overlaps it, an odd
/// edge averaging what it has. Channels are averaged the way the box walk
/// averages them — per channel, no premultiplication, the same
/// no-browser-equivalence claim Phase 626 made.
struct ImageMip {
    int width{0};
    int height{0};
    std::vector<uint32_t> pixels;  // 0xAARRGGBB

    /// The pixel at a clamped integer coordinate.
    Color at(int px, int py) const {
        const int x = std::clamp(px, 0, width - 1);
        const int y = std::clamp(py, 0, height - 1);
        return Color::from_argb(pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + x]);
    }
};

/// §4.12.5.1's `CanvasPattern`: a tile drawn from an image or a canvas, with
/// a repetition rule. It is not a `CanvasGradient`, so `fillStyle` needs a
/// second kind of paint; `sample_at` answers a device-space point's colour
/// the same way so that the rasteriser need not know which it has.

class CanvasPattern {
public:
    /// "repeat" | "repeat-x" | "repeat-y" | "no-repeat". The empty string is
    /// the `null` a `createPattern` with an unknown repetition returns.
    std::string repetition{"repeat"};
    int width{0};
    int height{0};
    std::vector<uint32_t> pixels; // 0xAARRGGBB, the tile
    /// The tile's halved levels, first half first, built on first need by a
    /// footprint wider than the box walk's 64-pixel bound — the bound clamps
    /// the walk's window, and a clamped window is a mean of part of the
    /// footprint, which is what Phase 885's mip replaces. `m_mips_started`
    /// separates "no levels yet" from "built, and the tile was one pixel".
    mutable std::vector<ImageMip> m_mips;
    mutable bool m_mips_started{false};
    /// Whether the source the tile came from was origin-clean; a pattern made
    /// from a tainted canvas taints what it paints.
    bool origin_clean{true};
    /// §4.12.5.1's `CanvasPattern.setTransform`, applied to the tile before it
    /// is sampled. Identity until a page sets one.
    TransformMatrix2D transform{TransformMatrix2D::identity()};
    /// The colour of the tile at a **device-space** point, through the
    /// pattern's own `setTransform` and its repetition rule. The caller has not
    /// applied the context's CTM: a pattern is placed in device space.
    /// `smooth` is the context's `imageSmoothingEnabled` and `quality` its
    /// `imageSmoothingQuality` when the pattern is drawn; neither lives on the
    /// pattern because one pattern may be drawn through two contexts with
    /// different settings, and the standard puts both on the context.
    /// The tile's magnification is the footprint of one device pixel in tile
    /// space, read off the inverse of the pattern's own transform per axis; it
    /// decides whether a filter runs at all (a 1:1 tile is its own pixels) and
    /// which one — `low` bilinear, `medium`/`high` a box on a downscale,
    /// `high` bicubic on an upscale (Phase 752). The tile is placed by the
    /// context's CTM composed with the pattern's own `setTransform` (Phase
    /// 764), so the caller hands over that composition's inverse and both the
    /// tile point and the footprint are taken from it.
    Color sample_at_device(float x, float y, const TransformMatrix2D& inverse_placement,
                           bool smooth = false,
                           const std::string& quality = "low") const;
    Color sample_at(int px, int py) const;
    /// The tile's colour at a **tile-space** point, taken bilinearly from the
    /// four pixels around it when `smooth` is set and by the nearest pixel when
    /// it is not. Below 1:1 a filtered column is what keeps a shrunken tile from
    /// dropping whole rows; above it, the pixels are blended rather than
    /// repeated in blocks. The weight is the fraction of the point's position
    /// inside the four-pixel cell, and the stencil reads through `sample_at`,
    /// so a repeating axis takes the neighbour tile's pixel across an edge.
    Color sample_bilinear(float x, float y) const;
    /// The mean of the tile pixels under a `fw` by `fh` footprint centred at
    /// the point, each weighted by the area of it that falls inside — the box
    /// filter a downscale wants, bounded at 64 tile pixels an axis the way
    /// `drawImage`'s area walk is.
    Color sample_box(float x, float y, float fw, float fh) const;
    /// The same box filter over the actual parallelogram made by the inverse
    /// placement's two columns. This is the sheared-footprint path: an
    /// axis-aligned rectangle cannot represent it without including texels
    /// outside the device pixel. Large footprints use the same mip levels as
    /// `sample_box`, with the columns scaled into the selected level.
    Color sample_sheared_box(float x, float y, const TransformMatrix2D& inverse_placement,
                             float fw, float fh) const;
    /// Build the halved levels only when a footprint asks for one. Keeping the
    /// construction in one place lets the axis-aligned and sheared box walks
    /// share exactly the same mip chain.
    void ensure_mips(float fw, float fh) const;
    /// The Catmull-Rom bicubic over the 4x4 neighbourhood — the upscale filter
    /// at `imageSmoothingQuality: "high"`.
    Color sample_bicubic(float x, float y) const;
};

// What a filter's lengths and colours resolve against, taken from the canvas
// element's computed style when the filter is set. §4.12.5.1.1: whenever the
// CSS value `currentColor` is used as a colour in this API, it is the computed
// `color` of the canvas element at the time the colour is specified, and where
// that is undefined — an OffscreenCanvas, a context whose element has no
// document — it is fully opaque black. Filter Effects resolves drop-shadow's
// missing colour to exactly that `currentColor` (CSSWG resolved issue 2766),
// and CSS lengths resolve `em`/`ex` against the element's font size and `rem`
// against the root's. The fallbacks are the initial values: black, 16px.
struct FilterEnvironment {
    Color used_color{Color::black()};
    float font_size{16.0f};
    float root_font_size{16.0f};
    /// The referencing element's font family, weight and slant, so an `ex`
    /// resolves against the font's x-height rather than half an em. Empty
    /// family and the defaults mean the engine's default face.
    std::string font_family;
    int font_weight{400};
    bool font_italic{false};
    /// The element's computed line-height in px (the `lh` reference), and
    /// the root element's font and line-height (the `r*` references), from
    /// the same resolve that fills the sizes above.
    float line_height{0.0f};
    std::string root_font_family;
    int root_font_weight{400};
    bool root_font_italic{false};
    float root_line_height{0.0f};
    /// The document's viewport, for the `vw`/`vh` references. An
    /// OffscreenCanvas has no document and stays at 0.
    float viewport_width{0.0f};
    float viewport_height{0.0f};
};

/// The sizes and inherited weight a canvas `font` shorthand's relative
/// values resolve against, filled in lazily by
/// `CanvasRenderingContext2D::font_references` (the `kFontRef*` flags in
/// Canvas2D.cpp say which): a plain px assignment never pays for a style
/// resolve. The bare fields serve a plain dimension, percentage or keyword
/// size (or `larger`/`smaller`); the `calc_` twins serve lengths inside
/// `calc()`/`min()`/`max()`/`clamp()`. The two sets differ only for a
/// detached HTML canvas whose shorthand family is a lone generic
/// `monospace`, where Chromium resolves bare units against a 13/16-scaled
/// surrogate font and `calc()` lengths against the unscaled one (Phase
/// 1607); percentages split the same way (`pct_px` bare,
/// `calc_pct_px` inside calc(), except that a calc() result which is
/// still a pure percentage resolves against `pct_px`), and `rem_px` is
/// never scaled. `lone_monospace` is the parser's note that the shorthand's
/// family list is exactly that one generic, written before any reference
/// is filled. `vw_px`/`vh_px` are one percent of the viewport's width and
/// height, so `10vw` is ten times `vw_px`.
struct CanvasFontReferences {
    float em_px{10.0f};
    float rem_px{16.0f};
    float pct_px{10.0f};
    int parent_weight{400};
    bool lone_monospace{false};
    float ch_px{16.0f};
    float ex_px{16.0f};
    float cap_px{16.0f};
    float ic_px{16.0f};
    float lh_px{16.0f};
    float rch_px{16.0f};
    float rex_px{16.0f};
    float rcap_px{16.0f};
    float ric_px{16.0f};
    float rlh_px{16.0f};
    float vw_px{16.0f};
    float vh_px{16.0f};
    float calc_em_px{16.0f};
    float calc_ch_px{16.0f};
    float calc_ex_px{16.0f};
    float calc_cap_px{16.0f};
    float calc_ic_px{16.0f};
    float calc_lh_px{16.0f};
    float calc_rch_px{16.0f};
    float calc_rex_px{16.0f};
    float calc_rcap_px{16.0f};
    float calc_ric_px{16.0f};
    float calc_rlh_px{16.0f};
    // The percentage base inside calc(): the unscaled twin of `pct_px`.
    // A calc() whose result stays a pure percentage resolves against
    // `pct_px` instead; a mixed length-percentage result, and every
    // comparison inside the calc, uses this one (Phase 1607).
    float calc_pct_px{16.0f};
};

namespace detail {
struct CanvasCompositePixelMetadata {
    double global_alpha{1.0};
    uint8_t original_alpha{255};
    uint8_t shape_coverage{255};
    uint8_t clip_coverage{255};
    // Phase 1334: the clip share came from a rasterised mask (a path clip)
    // rather than a single-rect clip. The browser's masked pipeline answers
    // `copy` under such a clip differently (see `compose_pixel_impl`).
    bool clip_is_mask{false};
};
using CanvasCompositePixelFunction = Color (*)(const Color&, const Color&, const float*, float, bool, bool,
                                                const CanvasCompositePixelMetadata&);
CanvasCompositePixelFunction composite_pixel_function_for_name(const std::string& operation);
}

/// A std::string-compatible Canvas composite-operation property that also
/// caches the matching pixel compositor when assigned. Direct C++ writes and
/// the JS setter therefore share the same dispatch path without string checks
/// in a pixel loop.
class CanvasCompositeOperation : public std::string {
public:
    CanvasCompositeOperation() : std::string("source-over") {}
    CanvasCompositeOperation& operator=(std::string operation);
    detail::CanvasCompositePixelFunction compositor() const { return m_compositor; }

private:
    detail::CanvasCompositePixelFunction m_compositor{nullptr};
};

class CanvasRenderingContext2D {
public:
    CanvasRenderingContext2D(int width, int height);

    /// The size the canvas was given: what `canvas.width` reads back and
    /// what layout uses.
    int width() const { return m_nominal_width; }
    int height() const { return m_nominal_height; }
    void resize(int w, int h);

    /// HTML context lifetime is independent of bitmap reset or resize; an
    /// OffscreenCanvas never marks its context as discarded.
    void discard_html_document() { m_html_document_discarded = true; }
    bool html_document_discarded() const { return m_html_document_discarded; }

    /// Dimensions of a glyph-anchored text run, as CSS pixels. Ink boxes are
    /// relative to the context's text alignment point and baseline; the font,
    /// em and alternate-baseline values are relative to that same baseline.
    struct TextMetrics {
        float width{0.0f};
        float actual_bounding_box_left{0.0f};
        float actual_bounding_box_right{0.0f};
        float actual_bounding_box_ascent{0.0f};
        float actual_bounding_box_descent{0.0f};
        float font_bounding_box_ascent{0.0f};
        float font_bounding_box_descent{0.0f};
        float em_height_ascent{0.0f};
        float em_height_descent{0.0f};
        float hanging_baseline{0.0f};
        float alphabetic_baseline{0.0f};
        float ideographic_baseline{0.0f};
    };

    /// False when the canvas was given a size that is over a limit of
    /// RasterBudget. It then has a backing store of one pixel: every drawing
    /// call is accepted and changes nothing, and the canvas paints blank.
    bool has_backing_store() const { return m_width == m_nominal_width && m_height == m_nominal_height; }

    std::shared_ptr<ImageData> image_data() const { return m_image; }

    // State properties (existing public fields kept for source compatibility)
    Color fill_style{Color::black()};
    Color stroke_style{Color::black()};
    float line_width{1.0f};
    CanvasCompositeOperation global_composite_operation{};
    /// Assign the public operation property through the same cached-dispatch
    /// path used by direct C++ writes.
    void set_global_composite_operation(std::string operation);
    /// Whether `name` is one of the compositing modes Canvas 2D's
    /// `globalCompositeOperation` takes (§4.12.5.1.10). A name outside the set
    /// is invalid, and the setter ignores it rather than storing it.
    static bool is_composite_operation_name(std::string_view name);

    // Extended Canvas 2D state properties
    double global_alpha{1.0};
    std::string line_cap{"butt"};   // "butt" | "round" | "square"
    std::string line_join{"miter"}; // "miter" | "round" | "bevel"
    float miter_limit{10.0f};
    std::vector<float> line_dash;
    float line_dash_offset{0.0f};

    // Text state (CSS/Canvas font shorthand; invalid assignments are ignored
    // by the `font` setter, keep the value valid at all times).
    std::string font{"10px sans-serif"};
    // "start" | "end" | "left" | "right" | "center" (direction is not
    // implemented: "start" is "left" and "end" is "right").
    std::string text_align{"start"};
    // "top" | "hanging" | "middle" | "alphabetic" | "ideographic" | "bottom"
    std::string text_baseline{"alphabetic"};
    /// §4.12.5.1's seven text properties, which had no home at all before Phase
    /// 417 — `typeof` answered `undefined` for every one, so a page's assignment
    /// was an ordinary expando that changed no measurement and no drawing.
    /// The two spacings keep the text the page wrote (the getter answers the
    /// serialized form) and the px it worked out to; see `set_spacing`.
    float letter_spacing_px{0.0f};
    std::string letter_spacing_source{"0px"};
    float word_spacing_px{0.0f};
    std::string word_spacing_source{"0px"};
    /// "ltr" | "rtl" | "inherit"
    std::string direction{"inherit"};
    /// "auto" | "normal" | "none" — `auto` and `normal` both kern
    std::string font_kerning{"auto"};
    std::string font_stretch{"normal"};
    std::string font_variant_caps{"normal"};
    std::string text_rendering{"auto"};
    /// The canvas element this context belongs to, when one was wired in, so
    /// `direction: "inherit"` has ancestors to ask. Weak: the element owns the
    /// context, and a strong pointer here would be a cycle.
    std::weak_ptr<const Node> m_owner_element;

    // Gradients
    std::shared_ptr<CanvasGradient> fill_gradient{nullptr};
    std::shared_ptr<CanvasGradient> stroke_gradient{nullptr};
    // Patterns. A style is one or the other; setting `fillStyle` to a colour
    // clears both, and the rasteriser prefers the gradient when both are set.
    std::shared_ptr<CanvasPattern> fill_pattern{nullptr};
    std::shared_ptr<CanvasPattern> stroke_pattern{nullptr};
    /// §4.12.5.1's `imageSmoothingEnabled` and `imageSmoothingQuality`. True and
    /// `"low"` are the initial values. They are the whole difference between an
    /// image sampled by its nearest pixel and one interpolated, and before
    /// Phase 382 neither property existed and every sample was nearest.
    bool image_smoothing_enabled{true};
    std::string image_smoothing_quality{"low"};
    /// §4.12.5.1's four shadow properties. `shadowColor` starts as transparent
    /// black, which is what makes a shadow invisible until a page sets a colour;
    /// the other three start at zero. Before Phase 391 none of the four existed
    /// and nothing this engine drew ever cast one.
    double shadow_blur{0.0};
    Color shadow_color{0, 0, 0, 0};
    float shadow_offset_x{0.0f};
    float shadow_offset_y{0.0f};
    /// §4.12.5.1's `filter`: the CSS filter list as the page wrote it, and the
    /// parsed form it is applied as. `"none"` is the initial value and means no
    /// filter, which is the case every primitive takes when a page sets nothing.
    /// A string that does not parse leaves the list empty — the specification's
    /// "ignore the value" — rather than silently filtering with what it could
    /// read, which would put a partly-parsed effect on the canvas.
    std::string filter_source{"none"};
    std::vector<FilterFunction> filter_list;
    /// The script object of the gradient or pattern a style was set to, so that
    /// reading `fillStyle` back answers **that object** — §4.12.5.1 says the
    /// getter returns the object that was set — and not a marker or a colour.
    /// Undefined when the style is a colour. `save()`/`restore()` carry it, and
    /// `reset()` clears it.
    JsValue fill_paint;
    JsValue stroke_paint;

    std::shared_ptr<CanvasGradient> create_linear_gradient(float x0, float y0, float x1, float y1);
    std::shared_ptr<CanvasGradient> create_radial_gradient(float x0, float y0, float r0, float x1, float y1, float r1);
    /// §4.12.5.1's `createConicGradient(startAngle, x, y)`.
    std::shared_ptr<CanvasGradient> create_conic_gradient(float start_angle, float x, float y);
    /// §4.12.5.1's `createPattern(image, repetition)`. Null when the image is
    /// one this engine cannot read, or when `repetition` is not one of the
    /// four strings — which the binding turns into the `null` a page sees.
    std::shared_ptr<CanvasPattern> create_pattern(const std::shared_ptr<ImageData>& image,
                                                 const std::string& repetition);
    size_t dbg_stack() const { return m_state_stack.size(); }

    // State stack
    void save();
    void restore();
    /// HTML §4.12.5.1.1's `reset()`: clears the output bitmap to transparent
    /// black and restores every drawing state field, path, transform, clip
    /// region and saved state stack entry to its initial value. It is not
    /// `restore()`, which puts back the state that `save()` recorded: `reset()`
    /// ignores what was saved.
    void reset();

    /// Parses and serialises a canvas `font` shorthand the way Chromium
    /// accepts and stores it (Phase 1484): on success the stored `font` is
    /// the serialised shorthand and true is returned; an invalid value
    /// leaves the previous font untouched, as the `font` setter requires.
    bool set_font(const std::string& value);

    /// The reference sizes a `font` shorthand resolves against, for the
    /// kinds named by `need` (1 em, 2 rem, 4 %, 8 parent weight): the owner
    /// element's computed font-size (for em, %, larger and smaller) and the
    /// root's (for rem) when the owner is connected; 10px for em/% and the
    /// document root's size for rem when it is not; and 10px/10px/0px with
    /// no owner (offscreen), where percentages and larger/smaller resolve
    /// against zero. Unrequested kinds are left untouched, so a plain px
    /// assignment resolves nothing (the caller asks lazily).
    void font_references(int need, CanvasFontReferences& references, const FilterEnvironment* environment) const;
    /// Captures the document root's font metrics into the document's
    /// detached-canvas slot, if still empty (see Document::canvas_root_*):
    /// the first connected font assignment freezes them for every later
    /// detached canvas in the document (Phase 1607).
    void capture_canvas_root_snapshot();
    /// Resets the drawing state, current default path, transformation matrix,
    /// clip region, state stack and any active shadow/filter capture to their
    /// initial values without touching the output bitmap. Used by `reset()`
    /// after clearing the bitmap and by canvas `width`/`height` changes after
    /// `resize()` replaces the bitmap.
    void reset_drawing_state();

    // Current Transformation Matrix (CTM)
    void translate(float tx, float ty);
    void rotate(float angle_rad);
    void scale(float sx, float sy);
    void transform(float a, float b, float c, float d, float e, float f);
    void set_transform(float a, float b, float c, float d, float e, float f);
    void set_transform(const TransformMatrix2D& matrix);
    void reset_transform();
    const TransformMatrix2D& current_transform() const { return m_ctm; }

    // Dash pattern
    void set_line_dash(const std::vector<float>& segments);
    const std::vector<float>& get_line_dash() const { return line_dash; }

    // Rectangles
    void fill_rect(float x, float y, float w, float h);
    void stroke_rect(float x, float y, float w, float h);
    /// Whether `(x, y)` is on the stroke of the current default path: within
    /// half the line width of one of its segments, which is the region
    /// `stroke()` would ink. The same device-space geometry `is_point_in_path`
    /// walks, so the two answer consistently for one path.
    bool is_point_in_stroke(float x, float y) const;
    void clear_rect(float x, float y, float w, float h);

    // Paths
    void begin_path();
    void close_path();
    void move_to(float x, float y);
    void line_to(float x, float y);
    void rect(float x, float y, float w, float h);
    void round_rect(float x, float y, float w, float h, float r);
    void round_rect(float x, float y, float w, float h, float r_tl, float r_tr, float r_br, float r_bl);
    /// Four elliptical corner radii in clockwise order from top-left. `Point::x`
    /// is the horizontal radius and `Point::y` the vertical one; the existing
    /// scalar overloads end here with x == y so every form shares one geometry.
    void round_rect(float x, float y, float w, float h,
                    Point r_tl, Point r_tr, Point r_br, Point r_bl);
    void arc(float cx, float cy, float radius, float start_angle, float end_angle, bool anticlockwise = false);
    void ellipse(float cx, float cy, float rx, float ry, float rotation, float start_angle, float end_angle, bool anticlockwise = false);
    void arc_to(float x1, float y1, float x2, float y2, float radius);
    void quadratic_curve_to(float cpx, float cpy, float x, float y);
    void bezier_curve_to(float cp1x, float cp1y, float cp2x, float cp2y, float x, float y);
    void stroke();
    void fill(FillRule rule = FillRule::NonZero);
    void clip(FillRule rule = FillRule::NonZero);
    bool is_point_in_path(float x, float y, FillRule rule = FillRule::NonZero) const;

    /// §4.12.5.1.7: the four methods that take a `Path2D` **instead of** the
    /// current path. The current path is left alone — a page that fills a
    /// `Path2D` and then fills again gets the same picture twice, because the
    /// `Path2D` was never the current path.
    ///
    /// `replay` is the whole of it: it runs the recorded calls into `m_paths`
    /// under the CTM **now in force**, which is what makes a path built at one
    /// scale draw at another. It saves and restores the current path around the
    /// replay, so `fill(path)` is not a `beginPath` in disguise.
    void replay_into(const Path2D& path);
    void fill_path(const Path2D& path, FillRule rule = FillRule::NonZero);
    void stroke_path(const Path2D& path);
    void clip_path(const Path2D& path, FillRule rule = FillRule::NonZero);
    [[nodiscard]] bool is_point_in_path_object(float x, float y, const Path2D& path,
                                               FillRule rule = FillRule::NonZero) const;

    // Text drawing. `max_width` <= 0 means "not given"; when the natural
    // advance exceeds it, the run is condensed horizontally (glyphs are
    // drawn narrower, not re-spaced).
    void fill_text(const std::string& text, float x, float y, float max_width = -1.0f);
    void stroke_text(const std::string& text, float x, float y, float max_width = -1.0f);
    TextMetrics measure_text(const std::string& text) const;

    // Pixel manipulation
    std::vector<uint8_t> get_image_data_rgba(int sx, int sy, int sw, int sh) const;
    void put_image_data_rgba(const uint8_t* rgba, int w, int h, int dx, int dy);

    // Image Drawing
    void draw_image(const std::shared_ptr<ImageData>& img, float dx, float dy, float dw = 0.0f, float dh = 0.0f);

    /// True while every pixel the bitmap holds came from a source that is not
    /// known to be `CORS-same-origin` (HTML §4.12.5.1, "origin-clean flag").
    /// A canvas starts origin-clean; `drawImage` of a source that is not
    /// origin-clean sets it, and nothing clears it again except resizing the
    /// canvas, which replaces the bitmap. `toDataURL()`/`toBlob()` must refuse
    /// a bitmap that is not origin-clean, because what they hand back is the
    /// pixels themselves.
    bool origin_clean() const { return m_origin_clean; }
    void set_origin_clean(bool clean) { m_origin_clean = clean; }

    // JS Bridge
    JsValue to_js_value(std::shared_ptr<CanvasRenderingContext2D> self = nullptr);

private:
    static constexpr size_t kMaxStateStackDepth = 256;
    bool m_html_document_discarded{false};

    // The size of the backing store. Everything that touches pixels uses
    // these, never the nominal size.
    int m_width{300};
    int m_height{150};
    int m_nominal_width{300};
    int m_nominal_height{150};
    std::shared_ptr<ImageData> m_image;

    /// HTML §4.12.5.1's origin-clean flag. Starts true; `drawImage` of a
    /// source that is not known to be CORS-same-origin clears it. Resizing
    /// the canvas replaces the bitmap, and a new bitmap is a clean one.
    bool m_origin_clean{true};

    TransformMatrix2D m_ctm{TransformMatrix2D::identity()};
    /// The pre-draw pixels of the whole bitmap while a `DestinationReadGuard`
    /// is alive, indexed as `m_image->pixels` is.
    std::vector<uint32_t> m_dst_snapshot;
    bool m_dst_snapshot_active{false};

    std::vector<uint8_t> m_clip_mask; // Empty = unclipped; otherwise m_width * m_height coverage (0..255)
    bool m_clip_is_single_rect{false};
    float m_clip_x0{0.0f};
    float m_clip_y0{0.0f};
    float m_clip_x1{0.0f};
    float m_clip_y1{0.0f};

    struct SavedState {
        Color fill_style;
        Color stroke_style;
        float line_width{1.0f};
        std::string global_composite_operation;
        double global_alpha{1.0};
        std::string line_cap;
        std::string line_join;
        float miter_limit{10.0f};
        std::vector<float> line_dash;
        float line_dash_offset{0.0f};
        std::string font;
        std::string text_align;
        std::string text_baseline;
        float letter_spacing_px{0.0f};
        std::string letter_spacing_source;
        float word_spacing_px{0.0f};
        std::string word_spacing_source;
        std::string direction;
        std::string font_kerning;
        std::string font_stretch;
        std::string font_variant_caps;
        std::string text_rendering;
        std::shared_ptr<CanvasGradient> fill_gradient;
        std::shared_ptr<CanvasGradient> stroke_gradient;
        std::shared_ptr<CanvasPattern> fill_pattern;
        std::shared_ptr<CanvasPattern> stroke_pattern;
        JsValue fill_paint;
        JsValue stroke_paint;
        bool image_smoothing_enabled{true};
        std::string image_smoothing_quality;
        double shadow_blur{0.0};
        Color shadow_color{0, 0, 0, 0};
        float shadow_offset_x{0.0f};
        float shadow_offset_y{0.0f};
        std::string filter_source;
        std::vector<FilterFunction> filter_list;
        TransformMatrix2D ctm;
        std::vector<uint8_t> clip_mask;
        bool clip_is_single_rect{false};
        float clip_x0{0.0f};
        float clip_y0{0.0f};
        float clip_x1{0.0f};
        float clip_y1{0.0f};
    };
    std::vector<SavedState> m_state_stack;

    // Shadow capture, used by `ShadowCapture`. `m_capture_depth` counts nested
    // primitives, and the buffers hold the primitive's own pixels and coverage.
    int m_capture_depth{0};
    std::vector<uint32_t> m_captured_pixels;
    std::vector<uint8_t> m_captured_coverage;
    /// Pixels the primitive drew **outside** the canvas while a capture was
    /// alive (Phases 677 and 693): a shape wholly or partly off-canvas is
    /// still the source of a shadow its offset can carry back inside, and of
    /// filter output its blur or `drop-shadow` can carry back inside — however
    /// far away it was drawn — so a capture keeps what the painters enumerated
    /// beyond the bitmap instead of dropping it at the canvas edge. The whole
    /// folded pixel survives (the shadow's blur consumes its alpha — the
    /// shadow's colour is `shadow_color`'s, Phase 557 — and a filter consumes
    /// its colour). Overwritten on re-record, exactly as the on-canvas capture
    /// branch overwrites. Keyed by the exact (y, x) pair: a source may sit
    /// anywhere the primitive's coordinates reach, so the key must not
    /// truncate.
    struct CapturedOffPixel {
        long long x;
        long long y;
        uint32_t pixel;
    };
    std::map<std::pair<long long, long long>, CapturedOffPixel> m_captured_off_pixels;
    /// Records one primitive pixel that landed outside the bitmap: folds the
    /// paint alpha, the coverage and the global alpha into the pixel exactly
    /// as `set_pixel_safe`'s capture branch does on-canvas, and extends the
    /// capture's bounding box. Pixels outside every source band are refused —
    /// neither a shadow nor a filter can carry them back to the bitmap —
    /// which is what keeps the store bounded. A no-op outside a live capture.
    void record_captured_off_pixel(long long x, long long y, const Color& c, uint8_t coverage);
    /// One band of *source* pixels that a capture still needs beyond the
    /// bitmap: a shadow's blur, or a filter function's blur or `drop-shadow`,
    /// can carry a pixel in the band back onto the bitmap. Half-open; the
    /// product of the x-interval and the y-interval.
    struct SourceBand {
        long long x_lo, x_hi, y_lo, y_hi;
    };
    /// The source bands of the live capture (Phase 693): the shadow-relevant
    /// band (Phase 677, true offsets, canvas + 2 * reach wide wherever the
    /// offset puts it) when the shadow is visible, plus one band per filter
    /// function that reads neighbours — `blur`, whose band sits at the canvas
    /// expanded by its kernel's radius, and `drop-shadow`, whose band sits
    /// where its true offset puts it. Per-pixel functions and an absent shadow
    /// contribute nothing. Empty when nothing reads neighbours.
    void capture_source_bands(std::vector<SourceBand>& out) const;
    /// The walk intervals of one axis for a capture: the canvas — every
    /// on-canvas pixel paints or is captured whatever the shadow and filter
    /// say — plus each source band's interval on that axis, sorted and merged.
    /// A painter walks its geometry ∩ these intervals per axis, so it never
    /// crosses the gap between the canvas and a distant band, which is neither
    /// paintable nor a source.
    void capture_axis_intervals(bool horizontal, std::vector<std::pair<long long, long long>>& out) const;
    /// The bounding box of every pixel the capture has taken, extended
    /// coordinates included (inclusive; empty while max < min). `paint_shadow`
    /// blurs exactly this box expanded by the blur's reach, instead of the
    /// whole canvas. Coordinates are 64-bit: a source may sit anywhere the
    /// primitive's coordinates reach.
    long long m_capture_min_x{0};
    long long m_capture_min_y{0};
    long long m_capture_max_x{-1};
    long long m_capture_max_y{-1};
    /// The shadow-relevant region for the painter loops (Phase 677): the band
    /// of *source* pixels whose blurred, offset shadow can meet the canvas —
    /// `[-ox - reach, m_width - ox + reach)` horizontally and the same
    /// vertically, with the **true** offsets (a shape at x = 100000 with an
    /// offset of -99990 casts its shadow onto the bitmap, so no offset is
    /// clamped away; the found-by-Skia case this replaced clamped the offset
    /// and lost exactly that shadow). The band is always
    /// `m_width + 2 * reach` wide, whatever the offset, so every walk clipped
    /// to it stays bounded. It may lie entirely off the canvas and need not
    /// contain it: pixels on-canvas are walked for the primitive itself
    /// regardless, and pixels neither on-canvas nor in the band are neither
    /// paintable nor sources. Answered empty when `shadowColor` is
    /// transparent; callers decide for themselves whether a capture is alive
    /// before using the answer.
    void shadow_relevant_region(long long& rx_lo, long long& rx_hi, long long& ry_lo,
                                long long& ry_hi) const;
    /// The blur's reach in pixels: three standard deviations of the capped
    /// sigma (the truncation `make_gaussian_kernel` uses), the same value the
    /// painters pad the geometry with and `paint_shadow` pads the box with.
    int shadow_blur_reach() const;
    void replay_captured();
    /// True when a `filter` is set, which is what makes a primitive capture its
    /// own pixels: a filter is applied to the drawing **as a whole**, so it
    /// cannot be a per-pixel tint in `set_pixel_safe`.
    [[nodiscard]] bool filter_is_active() const { return !filter_list.empty(); }

    /// What a `filter` value's lengths and colours resolve against: the owner
    /// element's computed `color` and font sizes, taken through the element's
    /// document's stylesheets at the moment the value is set (§4.12.5.1.1).
    /// A context with no element, or one without a document, resolves to the
    /// initial values — opaque black, 16px.
    [[nodiscard]] FilterEnvironment filter_environment() const;

    /// A glyph run rasterised into a tight coverage buffer, in CSS pixels at
    /// the uncondensed size. `condense` is <= 1 when `max_width` requested it.
    struct TextLayout {
        std::vector<uint8_t> coverage; // width * height, coverage [0..255]
        int width{0};
        int height{0};
        int baseline_px{0};   // row of the alphabetic baseline inside the buffer
        float pad_x{2.0f};    // buffer column of the pen origin
        float ascent{0.0f};   // px above baseline
        float descent{0.0f};  // px below baseline
        float advance{0.0f};  // natural (uncondensed) advance, px
        float condense{1.0f}; // horizontal scale applied at draw time
        float ink_left{0.0f};   // leftmost ink, px relative to the pen origin
        float ink_right{0.0f};  // rightmost ink, px relative to the pen origin
        float ink_ascent{0.0f}; // highest ink, px above the baseline
        float ink_descent{0.0f};// lowest ink, px below the baseline
    };
    /// Rasterises `text` with the current `font` state. `max_width` <= 0
    /// disables horizontal condensing. Never allocates more than kMaxText*px.
    TextLayout layout_text(const std::string& text, float max_width) const;
    /// Draws `coverage` into the backing store through the CTM, mapping each
    /// device pixel back into the source with nearest/max sampling.
    void blit_text(const TextLayout& layout, float dest_x, float dest_y, bool stroke);
    /// Shared body of fill_text and stroke_text: alignment and baseline
    /// resolution, then blit_text. `max_width` < 0 means "not given".
    void draw_text_run(const std::string& text, float x, float y, float max_width, bool stroke);

    void allocate(int width, int height);

    struct SubPath {
        std::vector<Point> points; // Stored in device space
        bool closed{false};
        bool is_circle{false};
        Point circle_center{};
        float circle_radius{0.0f};
    };
    std::vector<SubPath> m_paths;

    bool fill_axis_aligned_rect_shader(
        float x0, float y0, float x1, float y1,
        const Color& solid_color,
        const std::shared_ptr<CanvasGradient>& gradient,
        const TransformMatrix2D& grad_inv_ctm,
        const std::shared_ptr<CanvasPattern>& pattern
    );
    bool fill_quad_shader(
        const Point pts[4],
        bool use_q16,
        float scale,
        const Color& solid_color,
        const std::shared_ptr<CanvasGradient>& gradient,
        const TransformMatrix2D& grad_inv_ctm,
        const std::shared_ptr<CanvasPattern>& pattern
    );
    bool fill_circle_shader(
        float cx, float cy, float r,
        const Color& solid_color,
        const std::shared_ptr<CanvasGradient>& gradient,
        const TransformMatrix2D& grad_inv_ctm,
        const std::shared_ptr<CanvasPattern>& pattern
    );

    void rasterize_paths(
        const std::vector<SubPath>& paths,
        FillRule rule,
        const Color& solid_color,
        const std::shared_ptr<CanvasGradient>& gradient,
        const TransformMatrix2D& grad_inv_ctm,
        /// §4.12.5.1's pattern paint, when the style is a `CanvasPattern`. It is
        /// given the same device-space point the gradient is, so the rasteriser
        /// need not know which of the three the style is.
        const std::shared_ptr<CanvasPattern>& pattern = nullptr
    );
    /// Paints the captured primitive's shadow, before the primitive is drawn:
    /// §4.12.5.1 says shadows are composited under their shapes, not over them.
    /// The blur source is the capture itself — the canvas-sized pixel buffer
    /// plus the off-canvas overflow — blurred over the captured bounding box
    /// expanded by the blur's reach (bounding-box sized, not canvas-sized,
    /// Phase 677), then offset by the **true** offsets and tinted. A no-op
    /// when `shadow_color` is fully transparent.
    void paint_shadow();
    /// The direction text is laid out in, resolved from `direction` and, for
    /// `inherit`, the document's root element. §4.12.5.1's `direction` is what
    /// chooses between "start" = left and "start" = right, which is the one
    /// visible difference it makes in a context that has no bidi paragraph.
    [[nodiscard]] bool text_direction_is_rtl() const;
public:
    /// Called once by the binding that hands the context to script.
    void set_owner_element(const std::shared_ptr<const Node>& element) { m_owner_element = element; }
private:
    /// §4.12.5.1's letter/word spacing applied to one shaping result: the gap
    /// after **every** character is the letter spacing (the last one's too, which
    /// Chromium 158 counts in `measureText`), and a U+0020's gap takes the word
    /// spacing as well unless the string opens with one, which is Chromium's
    /// answer. The inter-character gaps go on the glyphs so the ink moves; the
    /// gap after the last character is returned, because it can move no ink and
    /// belongs only in the advance. Kept in one place so `measureText` and the
    /// painter cannot disagree about it.
    static float apply_text_spacing(std::vector<FontRenderer::ShapedGlyph>& glyphs,
                                    const std::string& text, float letter_px, float word_px);
    /// A primitive's coverage, or nothing. While one of these is alive
    /// `set_pixel_safe` records **what** the primitive covers instead of painting
    /// it, and the destructor paints the shadow first and the primitive second.
    /// Buffers are only allocated when the context has a visible shadow.
    class ShadowCapture {
    public:
        explicit ShadowCapture(CanvasRenderingContext2D* context);
        ~ShadowCapture();
        ShadowCapture(const ShadowCapture&) = delete;
        ShadowCapture& operator=(const ShadowCapture&) = delete;
        [[nodiscard]] bool active() const { return context_ != nullptr; }
        /// The colour the primitive asked for at (x, y), if it asked.
        bool take(int x, int y, Color& out);
    private:
        CanvasRenderingContext2D* context_{nullptr};
    };
    friend class ShadowCapture;
    /// An operation that reads the destination — `copy`, `source-in`,
    /// `source-out`, `destination-in`, `destination-atop` — changes the pixels
    /// the shape does not reach as well: with an empty source its result is not
    /// the destination, and the browser applies it to the whole clip region of
    /// the draw. `copy` clears the canvas and a pair of anchors still clears
    /// everything the shape misses (measured against Chromium 158, Phase 1380).
    /// While one of these is alive the region's pre-draw pixels are kept beside
    /// the bitmap, so the shape's own pixels compose against what was there and
    /// not against the empty-source result painted first.
    class DestinationReadGuard {
    public:
        explicit DestinationReadGuard(CanvasRenderingContext2D* context, bool shadow_replay = false);
        ~DestinationReadGuard();
        DestinationReadGuard(const DestinationReadGuard&) = delete;
        DestinationReadGuard& operator=(const DestinationReadGuard&) = delete;
        [[nodiscard]] bool active() const { return context_ != nullptr; }
    private:
        CanvasRenderingContext2D* context_{nullptr};
    };
    friend class DestinationReadGuard;
    void rasterize_paths_to_mask(
        const std::vector<SubPath>& paths,
        FillRule rule,
        std::vector<uint8_t>& out_mask
    ) const;
    void stroke_paths(const std::vector<SubPath>& paths);
    void composite_pixel_at(long long x, long long y, Color c, uint8_t shape_coverage,
                            uint8_t eff_cov, uint8_t clip_share, bool image_source);
    void set_pixel_shader_cov(long long x, long long y, Color c, float cov_f,
                              bool clip_handled = false);
    /// Coordinates are 64-bit: a shadow capture walks pixels beyond the
    /// bitmap, as far as the primitive's own coordinates reach.
    void set_pixel_safe(long long x, long long y, Color c, uint8_t coverage = 255,
                        bool image_source = false);
};

} // namespace litebird
