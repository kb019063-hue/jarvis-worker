#pragma once

#include <optional>
#include <cstdint>
#include "litebird/dom/Node.hpp"
#include "litebird/css/StyleResolver.hpp"
#include "litebird/layout/Dimensions.hpp"
#include "litebird/render/ImageDecoder.hpp"
#include <vector>
#include <memory>
#include <string>
#include <iostream>

namespace litebird {

enum class BoxType {
    BlockNode,
    InlineNode,
    FlexNode,
    GridNode,
    ImageNode,
    AnonymousBlock,
    TextNode,
    TableNode,
    TableRowNode,
    TableCellNode
};

/// A horizontal exclusion created by a float, in the coordinate space of the
/// box that owns the float context. `left`/`right` are the intrusion depths
/// from the content edges.
struct FloatBand {
    float top{0.0f};
    float bottom{0.0f};
    float left{0.0f};
    float right{0.0f};
};

/// Collapsing vertical margin set per CSS 2.1 §8.3.1: keeps the largest
/// positive margin and most negative margin separately so repeated merges
/// across siblings, parents, and self-collapsing chains are associative.
struct MarginStrut {
    float positive{0.0f};
    float negative{0.0f};

    void append(float m) {
        if (m >= 0.0f) {
            if (m > positive) positive = m;
        } else {
            if (m < negative) negative = m;
        }
    }

    void append(const MarginStrut& other) {
        if (other.positive > positive) positive = other.positive;
        if (other.negative < negative) negative = other.negative;
    }

    float value() const { return positive + negative; }
};

class LayoutBox;

struct InlineFragment {
    Rect rect;                      // Exact bounds of fragment (x, y, w, h)
    std::string text;               // Word or text content
    SharedComputedStyle style{default_computed_style()}; // Visual styling for this fragment
    std::shared_ptr<LayoutBox> box; // Originating layout box
    /// The enclosing inline box whose background this fragment's merged style
    /// carries (`collect_items`' fold): a real `<span>`'s own text fragments
    /// name the span's box here, and the painter reads the element's decoded
    /// `url()` images through it. Null for a fragment whose style is its own
    /// box's, and for a generated box's fragments — those carry their images
    /// in the style itself (Phase 1106), which is how the painter tells the
    /// two apart. Non-owning on purpose: the named box is an ancestor of the
    /// fragment's own box in the same tree, and outlives its fragments.
    const LayoutBox* background_box{nullptr};
    /// Non-transparent backgrounds of enclosing inline ancestors beneath this
    /// fragment's own background, stored innermost-ancestor-first so painting
    /// in reverse composites outermost -> innermost behind `style->background_color`.
    std::vector<Color> ancestor_backgrounds;
    bool is_text{true};
    bool is_space{false};
    bool preserve_space{false};     // Preserved whitespace or inline margin/padding advance (not stripped)
    bool is_rtl_visual{false};      // True when `apply_bidi_to_line` rewrote an odd-level run visually
    /// Inherited script context propagated from the enclosing inline formatting
    /// context (`0` = none, `kDfltScriptTag` = `DFLT`, or an OpenType script tag).
    uint32_t script_context{0};
    /// The danda context plan of the paragraph around this word (Phase 1650):
    /// the plan an unbounded danda (U+0964/U+0965) takes when the word is
    /// shaped on its own, resolved from the paragraph's strong script
    /// endpoints. Painting shapes with the same plan layout measured with.
    uint32_t script_context_danda{0};
};

/// Where one of a rewritten line's pieces came from, in the line's visual
/// order: the source fragment's text in logical order, the source
/// fragment's index, and where the piece sits in that text, in code points.
struct FragmentSource {
    std::string text;
    uint32_t source_fragment{0};
    uint32_t logical_first{0};
    uint32_t logical_last{0};
};

struct LineBox {
    Rect rect;                            // Overall line bounds (x, y, w, h)
    float baseline{0.0f};                 // Distance from top of line to font baseline
    float left_intrusion{0.0f};           // Space taken by floats on this line
    float right_intrusion{0.0f};
    // How far the line was moved down before its first box, when a float
    // inside an inline box kept that box from fitting beside it: the line
    // starts under the float, not at the float's top.
    float push_down{0.0f};
    std::vector<InlineFragment> fragments; // Inline fragments forming this line
    // Parallel to `fragments` when `apply_bidi_to_line` rewrote the line
    // into visual order, empty otherwise: a reader maps a visual piece
    // back onto the node's own units through it.
    std::vector<FragmentSource> sources;
    /// A `<br>` or preserved newline ends a bidi paragraph here. Soft wraps
    /// do not: they remain in the same logical paragraph for UAX #9.
    bool forced_break_after{false};
};

class LayoutBox : public std::enable_shared_from_this<LayoutBox> {
public:
    BoxType box_type{BoxType::BlockNode};
    BoxDimensions dimensions;
    /// CSS 2.1 §9.4.3: the horizontal offset `position: relative` moved this
    /// box by, as its parent applied it (`shift_position` adds it to the box
    /// and to every in-flow descendant, line boxes included). It is kept
    /// because a relative offset is a paint-time shift that must not count
    /// where the flow says a lifted block is: the border box an inline
    /// element reports is the union of its fragments and its block-level
    /// children where the flow put them. Declared here, where the four floats
    /// of `dimensions` leave four bytes of padding before the pointer
    /// alignment `style` needs, so the box does not grow (tests/suites/423
    /// keeps `LayoutBox` under 400 bytes).
    float relative_offset_x{0.0f};
    SharedComputedStyle style;
    std::shared_ptr<Node> node;
    std::string text;
    std::shared_ptr<ImageData> image;
    std::vector<std::string> lines; // Multi-line wrapped text
    std::vector<LineBox> line_boxes; // Populated for block boxes establishing an IFC
    std::vector<std::shared_ptr<LayoutBox>> children;
    std::weak_ptr<LayoutBox> parent;

    LayoutBox(BoxType type, std::shared_ptr<Node> n, SharedComputedStyle s)
        : box_type(type),
          style(s ? std::move(s) : default_computed_style()),
          node(std::move(n)) {}

    static std::shared_ptr<LayoutBox> create_block(std::shared_ptr<Node> n, SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::BlockNode, std::move(n), std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_flex(std::shared_ptr<Node> n, SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::FlexNode, std::move(n), std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_grid(std::shared_ptr<Node> n, SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::GridNode, std::move(n), std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_table(std::shared_ptr<Node> n, SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::TableNode, std::move(n), std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_table_row(std::shared_ptr<Node> n, SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::TableRowNode, std::move(n), std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_table_cell(std::shared_ptr<Node> n, SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::TableCellNode, std::move(n), std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_inline(std::shared_ptr<Node> n, SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::InlineNode, std::move(n), std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_image(std::shared_ptr<Node> n, SharedComputedStyle s, std::shared_ptr<ImageData> img = nullptr) {
        auto box = std::make_shared<LayoutBox>(BoxType::ImageNode, std::move(n), std::move(s));
        box->image = std::move(img);
        return box;
    }

    static std::shared_ptr<LayoutBox> create_anonymous(SharedComputedStyle s) {
        return std::make_shared<LayoutBox>(BoxType::AnonymousBlock, nullptr, std::move(s));
    }

    static std::shared_ptr<LayoutBox> create_text(std::shared_ptr<Node> n, std::string t, SharedComputedStyle s) {
        auto box = std::make_shared<LayoutBox>(BoxType::TextNode, std::move(n), std::move(s));
        box->text = std::move(t);
        return box;
    }

    void append_child(std::shared_ptr<LayoutBox> child) {
        if (!child) return;
        child->parent = shared_from_this();
        children.push_back(child);
    }

    bool establishes_ifc() const;

    /// True when this box establishes a block formatting context, which means
    /// it contains its own floats (CSS 2.1 section 9.4.1).
    bool establishes_bfc() const;

    bool is_iframe_node() const;
    float iframe_intrinsic_width() const;
    float iframe_intrinsic_height() const;

    /// Used border widths for one box, or empty to use style.border_width.
    /// Collapsed tables resolve each shared edge by width, then style, and
    /// hand the winner to every cell it touches; the half-paint model stays.
    std::optional<EdgeSizes> border_override{};
    /// Winning per-edge colour and style for collapsed borders. Kept together
    /// so each cell can paint the shared edge using the same resolved winner.
    struct BorderPaintOverride {
        EdgeColors colors;
        EdgeStyles styles;
    };
    // `border_override` is the presence flag; keeping this payload inline avoids
    // a second optional discriminator on every layout box.
    BorderPaintOverride border_paint_override{};
    /// One collapsed-table container band: a resolved row, row-group, column,
    /// column-group or table edge as a ready-to-paint rectangle (Phase 1210).
    /// The table box owns the list in paint order — lowest origin first — and
    /// PaintCommand draws it before the cells, so a cell's own resolution
    /// covers the segments it owns.
    struct CollapsedBand {
        Rect rect;
        Color color;
        BorderStyle style;
        float width{0.0f};
        bool vertical{false};  // a vertical strip; false: a horizontal one
    };
    /// The collapsed-table border bands live beside the box tree in a registry
    /// keyed by box, not on the box: tests/suites/423 caps LayoutBox under 400
    /// bytes and the vector would spend 24 of them on every box. The paint
    /// reads them through `collapsed_bands_of`, `set_collapsed_bands` writes
    /// them (an empty vector erases the entry), `shift_position` moves the
    /// rectangles with their box, and `LayoutTree::build` clears the registry
    /// so a table that left the tree leaves no entry behind.
    static std::shared_ptr<std::vector<CollapsedBand>> collapsed_bands_of(
        const LayoutBox* box);
    static void set_collapsed_bands(const LayoutBox* box,
                                    std::vector<CollapsedBand> bands);
    static void clear_collapsed_bands();
    /// The background layers the canvas took over (CSS Backgrounds 3 §2.14.2,
    /// Phase 808): the whole stack of the html or body element the canvas
    /// paints for, bottom of the vector first at paint time. The box that
    /// handed its background over is marked `background_propagated`. Behind a
    /// shared pointer — only the propagating root carries one, and LayoutBox
    /// has a byte budget (tests/suites/423) this would otherwise spend.
    std::shared_ptr<const std::vector<BackgroundImageLayer>> canvas_layers;

    // --- float context -----------------------------------------------------
    // Floats declared inside this box, in this box's content coordinates.
    // A float of no height covers no position and has no band here.
    std::vector<FloatBand> float_bands;
    // Bands inherited from the nearest ancestor that owns floats, plus this
    // box's content origin relative to that ancestor.
    const std::vector<FloatBand>* inherited_bands{nullptr};
    // The floats this box placed that reach below its border edge, in this
    // box's content coordinates (y from its content top; left and right
    // measured from its content edges). They are the bands that the lines
    // after this box in its block must be shortened by (CSS 2.1 §9.5: a float
    // belongs to the formatting context it is in, not to the block it is
    // written in). Set by `layout_block`; empty for a box that establishes a
    // block formatting context, and for a box that was not laid out as a block.
    std::vector<FloatBand> escaping_bands;

    // --- vertical margin collapse (CSS 2.1 §8.3.1) -------------------------
    // Computed by `layout()` for in-flow block-level boxes. `collapsed_margin_top`
    // and `collapsed_margin_bottom` carry the effective top/bottom struts
    // presented to this box's parent and adjacent siblings.
    MarginStrut collapsed_margin_top{};
    MarginStrut collapsed_margin_bottom{};

    /// Table cells in a collapsed-border table share their borders with their
    /// neighbours, so each one only paints half. Layout scales the used border
    /// width by this factor (always recomputed from the style, so relayout is
    /// idempotent).
    float border_scale{1.0f};
    /// Document root (`<html>`) opacity applied to the entire document paint
    /// including its propagated canvas background (CSS Color 4 §3.2).
    float root_opacity{1.0f};
    /// A table cell resolves percentage lengths against the *table's* width,
    /// not against the column width it happens to be laid out with (CSS 2.1
    /// 17.5.2). Negative means "use the containing block".
    float width_basis_override{-1.0f};
    /// CSS 2.1 §10.6.4 and §10.3.7: the static position of an out-of-flow
    /// box's *margin* box, relative to its static parent's content origin.
    /// `layout_block` records y for a block child; the inline formatting pass
    /// records the point in its line where an inline child would have stood.
    /// The parent origin is read back later, not saved here: an ancestor may
    /// move after the position was recorded. A negative y means no flow
    /// position was recorded and the containing block's corner remains the
    /// fallback. Out-of-flow boxes never inherit float bands, so their slot for
    /// the inherited y offset also carries the static x offset; in-flow boxes
    /// use that same slot only for the float-band offset.
    float static_offset_y{-1.0f};
    /// The vertical half of `relative_offset_x`: the baseline of an
    /// inline-block is that of its last line box *in the normal flow*, so a
    /// relative offset between the two is not counted.
    float relative_offset_y{0.0f};
    union {
        float inherited_bands_offset_y{0.0f};
        float static_offset_x;
    };
    Color canvas_background{Color::transparent()};

    /// Horizontal intrusions at content-relative `y`.
    static void band_at(const std::vector<FloatBand>& bands, float y, float& left, float& right);
    // A **negative** containing height means "not known", so a definite zero
    // (`height: 0` on the containing block) can be told apart from a caller
    // that did not pass one: a child's `height: 10%` of a real zero is 0,
    // which is what Chromium 158 and `main` do, and of an unknown height is
    // `auto`. The default was `0.0f`, which made the two the same.
    void layout(float containing_width, float containing_height = -1.0f);
    void dump(std::ostream& os, int indent = 0) const;
    void shift_position(float dx, float dy);

    /// Force the used width from layout() to fill the containing width,
    /// ignoring style.width. Fixed table layout: a cell's own width must
    /// not resize its column after the first row was read.
    bool ignore_own_width : 1 {false};
    /// Only the root box of an HTML document owns a canvas. The color can be
    /// transparent (notably in iframes), so ownership is tracked separately.
    /// The canvas is independent of box geometry and viewport scrolling.
    // The eight flags of a box share one byte: `LayoutBox` has a byte budget
    // (tests/suites/423), and a byte each spent seven of them.
    bool has_document_canvas : 1 {false};
    /// The selected root/body background is painted on the canvas instead of
    /// as this box's chrome. Computed styles remain unchanged and shareable;
    /// inline-body line fragments follow the separately observed browser rule.
    bool background_propagated : 1 {false};
    bool needs_layout : 1 {true};
    bool child_needs_layout : 1 {true};
    bool has_collapsed_margins : 1 {false};
    bool margin_self_collapsing : 1 {false};
    bool bottom_margin_has_clearance : 1 {false};
    /// CSS Lists 3: this box is a `list-item`'s marker box, generated by the
    /// tree builder. Every flow that lays its parent's children skips it --
    /// it is outside the principal box -- and `resolve_list_markers` gives it
    /// its place and size after the layout has been placed.
    bool is_marker : 1 {false};
    /// A collapsed table already paints this box's edges as bands in the
    /// table's chrome: the box keeps its resolved border widths and styles
    /// (tests/suites/543 reads them) but its own DrawBorder is skipped, so
    /// a row's box band cannot eat a cell's corner (p17) and the cell's box
    /// edges cannot overwrite the straddled band rectangles (p6).
    bool collapsed_border_owned : 1 {false};
    /// Set by a parent immediately before it lays this box out when the width
    /// it hands down was measured (shrink-to-fit / fit-content), read and
    /// cleared at the top of `layout()`; `layout_block` then knows that a
    /// fill or a percentage of it is indefinite for `aspect-ratio`'s
    /// transfer. Shares the flags byte (suite 423's budget).
    bool width_intrinsic : 1 {false};
    /// The tree builder wrapped a run of inline children in this anonymous
    /// block because a block-level sibling stood among them
    /// (`normalize_block_children`, CSS 2.1 §9.2.2.1). Its height is its
    /// content's and is never declared, and Chromium 158 does not let it
    /// swallow the percentage heights its children declare: the children's
    /// share is of the height this box was laid out against (row 111).
    /// Still in the flags byte.
    bool split_from_inline : 1 {false};
    /// Which edge an inline out-of-flow box's static position was read from:
    /// `true` when the pen came from a line's right end (Hebrew or Arabic
    /// beside the box, or an `rtl` paragraph with no strong character in it).
    /// CSS 2.1 §10.3.7 makes the *right* margin edge the static one there, so
    /// `resolve_out_of_flow_positions` anchors on this, not on the
    /// paragraph's direction alone. In the flags byte (suite 423's budget).
    bool static_from_right : 1 {false};

    void mark_needs_layout() {
        needs_layout = true;
        auto p = parent.lock();
        while (p) {
            if (p->style->contains_layout()) {
                p->child_needs_layout = true;
                break;
            }
            if (p->child_needs_layout) break;
            p->child_needs_layout = true;
            p = p->parent.lock();
        }
    }

    void clear_layout_flags() {
        needs_layout = false;
        child_needs_layout = false;
    }

    static void resolve_out_of_flow_positions(const std::shared_ptr<LayoutBox>& root, float viewport_w, float viewport_h);
    /// CSS Lists 3 §6.2: a `list-item`'s marker box stands outside the
    /// principal box. The boxes are built (and their texts numbered) by the
    /// tree builder; this pass, after the layout has been placed, measures
    /// each marker's text and puts its inline-end edge at the principal box's
    /// border edge, on the principal box's first line box.
    static void resolve_list_markers(const std::shared_ptr<LayoutBox>& root);

    /// Lays out an atomic inline-level box (a replaced element, an
    /// `inline-block`) as one item of a line in a formatting context above it:
    /// its percentages are shares of that context's content width, its edges
    /// come from its style, and its own `layout()` runs against the same
    /// width. The caller reads `dimensions.margin_box()`, which is what the
    /// line advances over (CSS 2.1 §10.3.2, §10.3.9).
    void layout_as_inline_item(float containing_width, float containing_height = -1.0f) {
        // A **share of height** is resolved against the containing block's
        // definite height, the same as any other box: `height: 50%` on a
        // picture in an `inline-block` of `height: 200px` is 100. This was
        // `-1.0f` whatever the caller knew, so the share never resolved and
        // the picture kept its own 20 (40 by 20 where Chromium 158 has 180 by
        // 90 for that share with `box-sizing: border-box`).
        resolve_percentages(containing_width, containing_height);
        apply_style_edges();
        layout(containing_width, containing_height);
    }

private:
    /// Turns percentage lengths into pixels against this box's containing
    /// block. The percentage fields are kept, so a relayout at a different
    /// size recomputes them instead of reusing a stale pixel value.
    void resolve_percentages(float containing_width, float containing_height);

    /// Copies margin/padding/border from the computed style onto the used
    /// dimensions, scaling the border by `border_scale` (collapsed table
    /// cells). Idempotent. Only `layout()` paths used to do this, which is
    /// why a float or a table cell laid out directly lost its edges.
    void apply_style_edges();

    /// `cb_intrinsic` is whether the width this box is laid out against came
    /// from an intrinsic measurement (an `inline-block`'s shrink-to-fit, a
    /// `width: fit-content`) rather than from a definite size: a fill or a
    /// percentage of it is then not definite either, and a box inside it gets
    /// no size from `aspect-ratio`'s transfer (CSS Sizing 4 §5, row 155).
    void layout_block(float containing_width, bool cb_intrinsic = false,
                      float containing_height = -1.0f);
    void layout_table(float containing_width);
    void layout_table_row(float containing_width);
    void layout_table_cell(float containing_width);
    /// Lays a floated child out with a shrink-to-fit width.
    // `containing_height` is the same sentinel `layout()` takes: a negative
    // value means the containing block has no definite height, so a
    // percentage height on the float is `auto`. A definite zero from a
    // `height: 0` containing block is passed through, because that zero is
    // what makes the float's `height: 10%` resolve to 0.
    void layout_float(float containing_width, float containing_height = -1.0f);
    /// Largest unbreakable inline content width, used as a table column floor.
    static float min_content_width(const LayoutBox& box, float fallback, bool ignore_width = false);
    /// Unwrapped preferred width, used by fit-content and shrink-to-fit sizing.
    static float max_content_width(const LayoutBox& box, float fallback, float containing = 0.0f,
                                   bool ignore_width = false);
    void layout_flex(float containing_width);
    void layout_grid(float containing_width);
    void layout_image(float containing_width);
    void layout_inline(float containing_width);
    void layout_text(float containing_width);
    // Whether this `inline-block` has to be measured before its children are
    // laid out (a share or a float needs the block's width first).
    bool needs_measure_before_children() const;
    /// `containing_height` is the height this block was laid out against,
    /// the sentinel layout() takes: negative when it has none. An anonymous
    /// block the inline/block split made (`split_from_inline`) has no
    /// declared height of its own and hands this one to its children as the
    /// basis of their percentage heights (row 111).
    void layout_inline_formatting_context(float containing_width, bool cb_intrinsic = false,
                                          float containing_height = -1.0f);
};

} // namespace litebird
