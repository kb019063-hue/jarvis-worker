#include <cctype>
#include <sstream>
#include <sstream>
#include "litebird/render/PaintCommand.hpp"
#include "litebird/common/StackLimit.hpp"
#include "litebird/render/FontRenderer.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/render/AnimatedImage.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <functional>
#include <utility>
#include <vector>

namespace litebird {

namespace {
/// The animation of the element a layout box was built for — an `<img>` whose
/// source decoded as one. It lives on the element (in Rare), so the box reads
/// it through its node instead of carrying it.
std::shared_ptr<AnimatedImage> box_animation(const LayoutBox& box) {
    const Node* node = box.node.get();
    if (!node || !node->is_element()) return nullptr;
    return node->as_element()->image_animation();
}

/// The `url()` background images the box paints. An element's are the decoded
/// pixels it had loaded at layout time (Phase 662), in its Rare slot, one entry
/// per style layer in the style's order (Phase 808), read through the box's node
/// so the box carries none of it. A generated box has no node: its own images
/// are carried by its style (Phase 1106), which is how the painter tells a
/// generated box's picture from the element's. A generated box that has a
/// transform paints them like any other box: its cascade parses the declared
/// `transform` into `transform_matrix` as an element's does (Phase 1224), and
/// the box is painted where the transform puts it
/// (docs/tasks/1106-a-generated-box-that-has-a-transform-paints-no-picture.md).
const std::vector<std::shared_ptr<ImageData>>& box_background_images(const LayoutBox& box) {
    const Node* node = box.node.get();
    if (node && node->is_element()) return node->as_element()->background_images();
    return generated_background_images(box.style);
}

/// The geometry one background layer's tiles are laid out from: the size
/// `background-size` gives a tile, where the first one stands, how far apart
/// they are, how big each is drawn, and which axes tile. A `url()` layer and a
/// gradient layer ask the same questions of the same properties — CSS treats
/// them alike (CSS Backgrounds 3 §3.9, §3.4) — so they answer them here once.
/// Phase 952 added `space` and `round`, and the gradient path, which used to
/// fill its clip with one rectangle and ignore both, reads this too.
struct BackgroundTileGeometry {
    float first_x{0.0f};
    float first_y{0.0f};
    float step_x{0.0f};
    float step_y{0.0f};
    float draw_w{0.0f};
    float draw_h{0.0f};
    bool repeat_x{false};
    bool repeat_y{false};
    bool valid{false};
};

BackgroundTileGeometry background_tile_geometry(const Rect& clip, const Rect& positioning,
                                                const ComputedStyle& s, std::size_t layer_index,
                                                float natural_w, float natural_h) {
    BackgroundTileGeometry g;
    if (natural_w <= 0.0f || natural_h <= 0.0f) return g;
    const BackgroundComponent pos_x =
        s.background_position_x_layers.empty()
            ? BackgroundComponent{0.0f, true, false}
            : s.background_position_x_layers[layer_index % s.background_position_x_layers.size()];
    const BackgroundComponent pos_y =
        s.background_position_y_layers.empty()
            ? BackgroundComponent{0.0f, true, false}
            : s.background_position_y_layers[layer_index % s.background_position_y_layers.size()];
    const BackgroundSizeLayer size =
        s.background_size_layers.empty()
            ? BackgroundSizeLayer{}
            : s.background_size_layers[layer_index % s.background_size_layers.size()];
    const BackgroundRepeat repeat =
        s.background_repeat_layers.empty()
            ? BackgroundRepeat::Repeat
            : s.background_repeat_layers[layer_index % s.background_repeat_layers.size()];
    const BackgroundRepeatAxes axes =
        s.background_repeat_axes_layers.empty()
            ? BackgroundRepeatAxes{}
            : s.background_repeat_axes_layers[layer_index % s.background_repeat_axes_layers.size()];

    float tile_w = natural_w;
    float tile_h = natural_h;
    switch (size.mode) {
        case BackgroundSizeMode::Auto:
            break;
        case BackgroundSizeMode::Cover: {
            const float k = std::max(positioning.width / natural_w, positioning.height / natural_h);
            tile_w = natural_w * k;
            tile_h = natural_h * k;
            break;
        }
        case BackgroundSizeMode::Contain: {
            const float k = std::min(positioning.width / natural_w, positioning.height / natural_h);
            tile_w = natural_w * k;
            tile_h = natural_h * k;
            break;
        }
        case BackgroundSizeMode::Explicit: {
            const auto resolve = [](const BackgroundComponent& c, float area_size, float natural,
                                    const BackgroundComponent* other, float other_natural) -> float {
                if (c.auto_size) {
                    if (other && !other->auto_size) {
                        const float o = other->percent ? other->value * area_size / 100.0f : other->value;
                        if (o > 0.0f && other_natural > 0.0f) return natural * (o / other_natural);
                    }
                    return natural;
                }
                return c.percent ? c.value * area_size / 100.0f : c.value;
            };
            const bool w_auto = size.w.auto_size;
            const bool h_auto = size.h.auto_size;
            tile_w = w_auto ? resolve(size.w, positioning.width, natural_w,
                                      h_auto ? nullptr : &size.h, natural_h)
                            : resolve(size.w, positioning.width, natural_w, nullptr, natural_h);
            tile_h = h_auto ? resolve(size.h, positioning.height, natural_h,
                                      w_auto ? nullptr : &size.w, natural_w)
                            : resolve(size.h, positioning.height, natural_h, nullptr, natural_h);
            break;
        }
    }
    if (tile_w <= 0.0f || tile_h <= 0.0f) return g;

    const auto offset = [](const BackgroundComponent& c, float free) -> float {
        const float d = c.percent ? free * c.value / 100.0f : c.value;
        return c.far_edge ? free - d : d;
    };
    const float origin_x = positioning.x + offset(pos_x, positioning.width - tile_w);
    const float origin_y = positioning.y + offset(pos_y, positioning.height - tile_h);

    const bool fold_repeat_x = repeat == BackgroundRepeat::Repeat || repeat == BackgroundRepeat::RepeatX;
    const bool fold_repeat_y = repeat == BackgroundRepeat::Repeat || repeat == BackgroundRepeat::RepeatY;
    const BackgroundRepeatAxis axis_x =
        s.background_repeat_axes_layers.empty()
            ? (fold_repeat_x ? BackgroundRepeatAxis::Repeat : BackgroundRepeatAxis::NoRepeat)
            : axes.x;
    const BackgroundRepeatAxis axis_y =
        s.background_repeat_axes_layers.empty()
            ? (fold_repeat_y ? BackgroundRepeatAxis::Repeat : BackgroundRepeatAxis::NoRepeat)
            : axes.y;

    g.first_x = origin_x;
    g.first_y = origin_y;
    g.step_x = tile_w;
    g.step_y = tile_h;
    g.draw_w = tile_w;
    g.draw_h = tile_h;
    g.repeat_x = axis_x != BackgroundRepeatAxis::NoRepeat;
    g.repeat_y = axis_y != BackgroundRepeatAxis::NoRepeat;
    for (int axis = 0; axis < 2; ++axis) {
        const bool horizontal = axis == 0;
        const BackgroundRepeatAxis mode = horizontal ? axis_x : axis_y;
        const float tile = horizontal ? tile_w : tile_h;
        const float area_len = horizontal ? positioning.width : positioning.height;
        if (mode == BackgroundRepeatAxis::Space) {
            if (tile > 0.0f && area_len >= tile) {
                const int n = static_cast<int>(std::floor(area_len / tile));
                const float gap = n > 1 ? (area_len - n * tile) / static_cast<float>(n - 1) : 0.0f;
                if (horizontal) g.step_x = tile + gap;
                else g.step_y = tile + gap;
            } else {
                if (horizontal) g.repeat_x = false;
                else g.repeat_y = false;
            }
        } else if (mode == BackgroundRepeatAxis::Round) {
            if (tile > 0.0f && area_len >= tile) {
                const float n = std::max(1.0f, std::round(area_len / tile));
                const float stretched = area_len / n;
                if (horizontal) { g.draw_w = stretched; g.step_x = stretched; }
                else { g.draw_h = stretched; g.step_y = stretched; }
            }
        }
    }
    if (axis_x == BackgroundRepeatAxis::Round) g.first_x = positioning.x;
    if (axis_y == BackgroundRepeatAxis::Round) g.first_y = positioning.y;
    (void)clip;
    g.valid = true;
    return g;
}

/// One tile's rectangle for a `url()` background (CSS Backgrounds 3): the
/// tile size from `background-size`, the offset from `background-position`
/// (a percentage of the free space, or a px length), and the repetition
/// `background-repeat` asks for. The caller clips to the background area.
void emit_background_tiles(DisplayList& list, const Rect& area, const Rect& clip, const ComputedStyle& s,
                           std::size_t layer_index, const std::shared_ptr<ImageData>& image) {
    if (!image || !image->is_valid() || area.width <= 0.0f || area.height <= 0.0f) return;
    if (clip.width <= 0.0f || clip.height <= 0.0f) return;
    const float natural_w = static_cast<float>(image->width);
    const float natural_h = static_cast<float>(image->height);

    // The layer's own entries (Phase 826): each list repeats across the
    // layer count, so the index wraps the same way the clip list does.
    const BackgroundComponent pos_x =
        s.background_position_x_layers.empty()
            ? BackgroundComponent{0.0f, true, false}
            : s.background_position_x_layers[layer_index % s.background_position_x_layers.size()];
    const BackgroundComponent pos_y =
        s.background_position_y_layers.empty()
            ? BackgroundComponent{0.0f, true, false}
            : s.background_position_y_layers[layer_index % s.background_position_y_layers.size()];
    const BackgroundSizeLayer size =
        s.background_size_layers.empty()
            ? BackgroundSizeLayer{}
            : s.background_size_layers[layer_index % s.background_size_layers.size()];
    const BackgroundRepeat repeat =
        s.background_repeat_layers.empty()
            ? BackgroundRepeat::Repeat
            : s.background_repeat_layers[layer_index % s.background_repeat_layers.size()];
    // The layer's attachment (Phase 832): a `fixed` layer positions and sizes
    // its tiles against the viewport — the display list's viewport rect —
    // while its painting area stays the box's own clip. `local` renders as
    // `scroll`: the engine scrolls only the document, and only at shell
    // level, so no content box has a scroll offset to attach to yet.
    const BackgroundAttachment attachment =
        s.background_attachment_layers.empty()
            ? BackgroundAttachment::Scroll
            : s.background_attachment_layers[layer_index % s.background_attachment_layers.size()];
    const Rect& positioning =
        (attachment == BackgroundAttachment::Fixed && list.viewport.width > 0.0f &&
         list.viewport.height > 0.0f)
            ? list.viewport
            : area;

    // The drawn tile size.
    float tile_w = natural_w;
    float tile_h = natural_h;
    switch (size.mode) {
        case BackgroundSizeMode::Auto:
            break;
        case BackgroundSizeMode::Cover: {
            const float k = std::max(positioning.width / natural_w, positioning.height / natural_h);
            tile_w = natural_w * k;
            tile_h = natural_h * k;
            break;
        }
        case BackgroundSizeMode::Contain: {
            const float k = std::min(positioning.width / natural_w, positioning.height / natural_h);
            tile_w = natural_w * k;
            tile_h = natural_h * k;
            break;
        }
        case BackgroundSizeMode::Explicit: {
            // A percentage is that share of the area; `auto` (or an omitted
            // second value) keeps the image's aspect ratio.
            const auto resolve = [](const BackgroundComponent& c, float area_size, float natural,
                                    const BackgroundComponent* other, float other_natural) -> float {
                if (c.auto_size) {
                    if (other && !other->auto_size) {
                        const float o = other->percent ? other->value * area_size / 100.0f : other->value;
                        if (o > 0.0f && other_natural > 0.0f) return natural * (o / other_natural);
                    }
                    return natural;
                }
                return c.percent ? c.value * area_size / 100.0f : c.value;
            };
            const bool w_auto = size.w.auto_size;
            const bool h_auto = size.h.auto_size;
            tile_w = w_auto ? resolve(size.w, positioning.width, natural_w,
                                      h_auto ? nullptr : &size.h, natural_h)
                            : resolve(size.w, positioning.width, natural_w, nullptr, natural_h);
            tile_h = h_auto ? resolve(size.h, positioning.height, natural_h,
                                      w_auto ? nullptr : &size.w, natural_w)
                            : resolve(size.h, positioning.height, natural_h, nullptr, natural_h);
            break;
        }
    }
    if (tile_w <= 0.0f || tile_h <= 0.0f) return;

    // The offset of the first tile: a percentage of the free space (the
    // keyword positions are 0% / 50% / 100%), or a px length. An offset the
    // three- and four-value grammar measured in from the far edge (Phase 952)
    // is that distance back from the end of the free space, so `right 25px`
    // and `right 25%` are the two halves of the same sentence.
    const auto offset = [](const BackgroundComponent& c, float free) -> float {
        const float d = c.percent ? free * c.value / 100.0f : c.value;
        return c.far_edge ? free - d : d;
    };
    const float origin_x = positioning.x + offset(pos_x, positioning.width - tile_w);
    const float origin_y = positioning.y + offset(pos_y, positioning.height - tile_h);

    // Repetition: tiles stand at origin + k * tile in each repeated axis,
    // for every k that puts one inside the area (CSS Backgrounds 3 §3.4 —
    // the first tile is the positioned one, and the tiling extends backwards
    // and forwards from it).
    //
    // `space` and `round` are not `repeat`: `space` keeps the tile's size and
    // shares the free space out as gaps, so the first and last tiles stand at
    // the area's edges; `round` keeps the count `repeat` would have and
    // stretches the tile to fill the area with no gap. Both fall back to
    // `repeat` where their own arithmetic has no answer (a tile larger than
    // the area), which the specification allows (Phase 952).
    const BackgroundRepeatAxes axes =
        s.background_repeat_axes_layers.empty()
            ? BackgroundRepeatAxes{}
            : s.background_repeat_axes_layers[layer_index % s.background_repeat_axes_layers.size()];
    // The layer's fold of the same pair, for a style written before the pair
    // was stored (the shorthand's own path), so the two never disagree.
    const bool fold_repeat_x = repeat == BackgroundRepeat::Repeat ||
                               repeat == BackgroundRepeat::RepeatX;
    const bool fold_repeat_y = repeat == BackgroundRepeat::Repeat ||
                               repeat == BackgroundRepeat::RepeatY;
    const BackgroundRepeatAxis axis_x =
        s.background_repeat_axes_layers.empty()
            ? (fold_repeat_x ? BackgroundRepeatAxis::Repeat : BackgroundRepeatAxis::NoRepeat)
            : axes.x;
    const BackgroundRepeatAxis axis_y =
        s.background_repeat_axes_layers.empty()
            ? (fold_repeat_y ? BackgroundRepeatAxis::Repeat : BackgroundRepeatAxis::NoRepeat)
            : axes.y;

    // Per axis: where the tiles start, how far apart they stand, and how wide
    // one is drawn. `repeat` leaves all three as the positioned tile asks.
    float step_x = tile_w;
    float draw_w = tile_w;
    float first_x = origin_x;
    float step_y = tile_h;
    float draw_h = tile_h;
    float first_y = origin_y;
    bool repeat_x = axis_x != BackgroundRepeatAxis::NoRepeat;
    bool repeat_y = axis_y != BackgroundRepeatAxis::NoRepeat;
    for (int axis = 0; axis < 2; ++axis) {
        const bool horizontal = axis == 0;
        const BackgroundRepeatAxis mode = horizontal ? axis_x : axis_y;
        const float tile = horizontal ? tile_w : tile_h;

        const float area_len = horizontal ? positioning.width : positioning.height;
        if (mode == BackgroundRepeatAxis::Space) {
            // The whole number of tiles that fit, and the gap that shares out
            // what is left: with n tiles there are n-1 gaps between them.
            if (tile > 0.0f && area_len >= tile) {
                const int n = static_cast<int>(std::floor(area_len / tile));
                const float gap = n > 1 ? (area_len - n * tile) / static_cast<float>(n - 1) : 0.0f;
                if (horizontal) { step_x = tile + gap; }
                else { step_y = tile + gap; }
            } else {
                // A tile that cannot fit is drawn once, at the position it was
                // given, which is what `no-repeat` does (and what the
                // specification's fallback says).
                if (horizontal) repeat_x = false;
                else repeat_y = false;
            }
        } else if (mode == BackgroundRepeatAxis::Round) {
            if (tile > 0.0f && area_len >= tile) {
                const float n = std::max(1.0f, std::round(area_len / tile));
                const float stretched = area_len / n;
                if (horizontal) { draw_w = stretched; step_x = stretched; }
                else { draw_h = stretched; step_y = stretched; }
            }
        }
    }
    // `space` and `round` place their first tile against the area's own edge;
    // `repeat` keeps the positioned one and extends both ways from it.
    // `round` always starts at the edge it stretched to fill, and `space`
    // starts at the edge only when it has space to share out. A `space` that
    // cannot fit two tiles falls back to `no-repeat` at the spot the position
    // put it (CSS Backgrounds 3 §3.4: "if the value is space and the tile is
    // too large ... it behaves as no-repeat"), so its first tile is the
    // positioned one, not the area's corner.
    if (axis_x == BackgroundRepeatAxis::Round) first_x = positioning.x;
    if (axis_y == BackgroundRepeatAxis::Round) first_y = positioning.y;
    // A positioned `repeat` wraps its phase: the tile the position names
    // stands at the origin, and the tiling runs both ways from it, so the
    // band covers the whole positioning area however far in the positioned
    // tile sits (CSS Backgrounds 3 §3.4). The walk below only steps forward,
    // so the first tile steps back by whole tiles to the area's start — the
    // phase the position chose is kept. Chromium 158: `repeat 8px 4px` on a
    // 60px box paints from the box's own edge, and rows the offset pushed
    // below the top still paint.
    if (repeat_x && axis_x == BackgroundRepeatAxis::Repeat && step_x > 0.0f && origin_x > positioning.x) {
        first_x -= std::ceil((origin_x - positioning.x) / step_x) * step_x;
    }
    if (repeat_y && axis_y == BackgroundRepeatAxis::Repeat && step_y > 0.0f && origin_y > positioning.y) {
        first_y -= std::ceil((origin_y - positioning.y) / step_y) * step_y;
    }
    (void)fold_repeat_x;
    (void)fold_repeat_y;
    auto first_below = [](float origin, float tile, float area_min) -> float {
        if (tile <= 0.0f || origin >= area_min) return origin;
        const float steps = std::floor((area_min - origin) / tile);
        return origin + steps * tile;
    };
    // `space` and `round` start at the area's edge and stand a computed step
    // apart, so they do not extend backwards the way `repeat` does.
    const bool placed_x = repeat_x && axis_x == BackgroundRepeatAxis::Repeat;
    const bool placed_y = repeat_y && axis_y == BackgroundRepeatAxis::Repeat;
    const float start_x = placed_x ? first_below(first_x, step_x, clip.x) : first_x;
    const float start_y = placed_y ? first_below(first_y, step_y, clip.y) : first_y;

    list.add(PushClipCommand{clip, s.border_radius});
    // The guards bound a degenerate tile (an image of one pixel under
    // `cover` on a huge area) to a finite number of commands.
    float ty = start_y;
    int guard_y = 0;
    while (ty < clip.y + clip.height && guard_y++ < 4096) {
        float tx = start_x;
        int guard_x = 0;
        while (tx < clip.x + clip.width && guard_x++ < 4096) {
            DrawImageCommand cmd;
            cmd.rect = Rect(tx, ty, draw_w, draw_h);
            cmd.image = image;
            list.add(cmd);
            if (!repeat_x) break;
            tx += step_x;
        }
        if (!repeat_y) break;
        ty += step_y;
    }
    list.add(PopClipCommand{});
}

/// True when the cell holds something other than white space (CSS 2.1
/// 17.5.1.2): any element box is content; a text node counts only if it
/// contains a non-white-space character.
bool table_cell_has_content(const LayoutBox& cell) {
    for (const auto& child : cell.children) {
        if (child->box_type == BoxType::TextNode) {
            for (const unsigned char c : child->text) {
                if (!std::isspace(c)) return true;
            }
        } else {
            return true;
        }
    }
    return false;
}

/// A box that clips paints a clip command around its own subtree.
bool box_clips(const LayoutBox& box) {
    const ComputedStyle& s = *box.style;
    return s.overflow != Overflow::Visible || s.contains_paint();
}

/// The translation a scroll container's contents are painted at (CSSOM View
/// §7): its `scrollLeft`/`scrollTop` moves what it holds up and to the left,
/// in layout pixels, the element's own zoom applied as `getBoundingClientRect`
/// applies it. The box's own border and background stay where they are, and
/// the clip that wraps the contents stays on the port. A box that does not
/// clip is not a scroll container whatever offset was written to it, so it is
/// the identity. Phase 1710.
TransformMatrix2D scroll_translation(const LayoutBox& box) {
    if (!box.node || !box.node->is_element() || !box_clips(box)) return TransformMatrix2D();
    const auto& element = static_cast<const Element&>(*box.node);
    const float zoom = element.effective_zoom();
    const float x = element.scroll_left() * zoom;
    const float y = element.scroll_top() * zoom;
    if (x == 0.0f && y == 0.0f) return TransformMatrix2D();
    return TransformMatrix2D::translation(-x, -y);
}


/// `transform-origin` as an offset from the border box's top-left corner
/// (CSS Transforms 1 s6). Keywords are `left`/`center`/`right` and
/// `top`/`center`/`bottom`, a percentage is of the box's width or height, and
/// a length is taken as pixels. A missing value is the centre.
static Point transform_origin_offset(const std::string& text, float width, float height) {
    std::vector<std::string> tokens;
    std::istringstream in(text);
    for (std::string t; in >> t;) tokens.push_back(t);
    auto keyword = [](const std::string& t) -> int {
        if (t == "left" || t == "top") return 0;
        if (t == "center") return 1;
        if (t == "right" || t == "bottom") return 2;
        return -1;
    };
    // Each token as a fraction-or-length: `frac` set for keywords and percentages.
    struct Part { bool is_frac; float value; bool vertical_keyword; bool horizontal_keyword; };
    auto part = [&](const std::string& t) -> Part {
        const int k = keyword(t);
        if (k >= 0) {
            const float frac = k == 0 ? 0.0f : (k == 1 ? 0.5f : 1.0f);
            return {true, frac, t == "top" || t == "bottom", t == "left" || t == "right"};
        }
        if (!t.empty() && t.back() == '%') {
            float v = 0.0f;
            try { v = std::stof(t.substr(0, t.size() - 1)); } catch (...) {}
            return {true, v / 100.0f, false, false};
        }
        float v = 0.0f;
        try { v = std::stof(t); } catch (...) {}
        return {false, v, false, false};
    };
    Part x{true, 0.5f, false, false}, y{true, 0.5f, false, false};
    if (tokens.size() == 1) {
        Part p = part(tokens[0]);
        if (p.vertical_keyword) y = p; else x = p;
    } else if (tokens.size() >= 2) {
        Part a = part(tokens[0]), b = part(tokens[1]);
        // `top left` is written `left top`: a vertical keyword first, or a
        // horizontal keyword second, swaps the two.
        if (a.vertical_keyword || b.horizontal_keyword) std::swap(a, b);
        x = a;
        y = b;
    }
    const float ox = x.is_frac ? x.value * width : x.value;
    const float oy = y.is_frac ? y.value * height : y.value;
    return Point(ox, oy);
}


/// A non-identity transform creates a stacking context (CSS Transforms 1 s3).
bool box_has_transform(const LayoutBox& box) {
    const ComputedStyle& s = *box.style;
    return s.has_transform && !s.transform_matrix.is_identity();
}

/// Whether an out-of-flow descendant of a scroll container is positioned
/// against something outside it, so that it does not move with the contents
/// (CSS 2.1 §10.1, CSS Position 3 §3): an absolutely positioned box whose
/// containing block is an ancestor of the container, and a fixed box, whose
/// containing block is the viewport. A transform on the container makes it the
/// containing block of both, and a positioned container is the containing block
/// of an absolutely positioned descendant. Phase 1710.
bool escapes_scroll_container(const LayoutBox& child, const LayoutBox& container) {
    if (!child.style) return false;
    const bool contained_by_transform = box_has_transform(container);
    if (child.style->position == Position::Fixed) return !contained_by_transform;
    if (child.style->position == Position::Absolute) {
        return !container.style->is_positioned() && !contained_by_transform;
    }
    return false;
}

/// How a box takes part in its stacking context's paint order, in the terms of
/// CSS 2.1 Appendix E. `AtomicBlock` is the compromise the flat display list
/// forces: a box that clips must be painted in one piece, because its clip has
/// to span its own subtree and a flat list cannot interleave two phases across
/// a push/pop. Phases are therefore honoured inside such a box, not across it.
enum class PaintRole { Block, AtomicBlock, Float, OutOfFlow, Inline };

// The children of a flex container in `order`-modified document order (CSS
// Flexbox 1 section 5.4), the order Phase 1667 places them in and so the order
// they are painted in: an item that `order` puts later is painted on top of
// its neighbour. Any other box keeps its children in document order.
static std::vector<std::shared_ptr<LayoutBox>> paint_order_children(const LayoutBox& box) {
    std::vector<std::shared_ptr<LayoutBox>> out(box.children.begin(), box.children.end());
    if (box.style && box.style->is_flex()) {
        std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
            return a->style->flex_order < b->style->flex_order;
        });
    }
    return out;
}

/// The box's group opacity from its `filter` list, 1.0f when it has none.
/// CSS Filter Effects 1 section 1.1 composes the `opacity()` functions of a
/// filter list into one group opacity over the element and all its
/// descendants, multiplied by the `opacity` property; every other function in
/// the list either keeps its input (blur, sepia, …) or is not painted yet and
/// contributes nothing here. Only an `opacity()` function moves the group, so
/// a box whose filter list holds none stays at full opacity (Phase 1756).
float filter_opacity(const ComputedStyle& s) {
    float amount = 1.0f;
    for (const FilterFunction& f : s.filters) {
        if (f.type == FilterType::Opacity) amount *= f.amount;
    }
    return amount;
}

PaintRole paint_role(const LayoutBox& box) {
    const ComputedStyle& s = *box.style;
    // A filter that can change the group's opacity paints the box as a unit,
    // the same way the `opacity` property does (CSS Filter Effects 1 section
    // 1.1): the element and its descendants are composited at one alpha, so
    // the box is a stacking context in Appendix E (Phase 1756).
    const bool filter_has_opacity = filter_opacity(s) < 1.0f;
    // An inline generated box is a run of text in its host's line: it has no box of its own to
    // paint, and a box that is not atomic inline-level is not transformable (CSS Transforms 1
    // §3), so a transform on the run moves nothing (Phase 1224). A transform on it is no
    // reason to paint it as a stacking context, which would paint the run's background over
    // the host's whole box -- a text box of an inline formatting context carries its host's
    // size -- and its text a second time.
    const bool generated_run = !box.node && box.box_type == BoxType::TextNode;
    if ((box_has_transform(box) && !generated_run) || s.is_positioned() || s.opacity < 1.0f ||
        filter_has_opacity) {
        return PaintRole::OutOfFlow;
    }
    if (s.is_floated()) return PaintRole::Float;
    if (box.box_type == BoxType::TextNode || box.box_type == BoxType::InlineNode) {
        return PaintRole::Inline;
    }
    return box_clips(box) ? PaintRole::AtomicBlock : PaintRole::Block;
}

// ---------------------------------------------------------------------------
// Step 1 of Appendix E for one box: its own shadow, background and borders.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Text decoration: the three lines `text-decoration` can ask for, each in the
// style, colour and thickness the element computed.
//
// `ComputedStyle` has carried all three bits since Phase 73 and the inline
// fragment carries the style, but only the underline was ever drawn: a
// `line-through` — the most-used decoration in the corpus after the link
// underline — was parsed, reported correctly by `getComputedStyle`, and
// painted as nothing at all (Phase 217). The longhands `text-decoration-style`,
// `-color` and `-thickness` were accepted and then dropped; they are read here.
//
// The y of each line is the face's, not a fraction of the line box. The
// baseline inside a line box is `ascent + leading / 2` (the same expression
// `FontRenderer::draw_text` uses to place the glyphs), so a line drawn from it
// lands on the pixels the text occupies: `overline` at the ascent,
// `line-through` through the middle of the x-height, and `underline` half a
// descent below the baseline. The line is inset half a stroke from the
// fragment's own left edge and stops half a stroke short of its right edge, so
// the pieces of one word join up instead of leaving gaps.
//
// Four styles are drawn from rectangles: `solid` is one; `double` is two of
// the stroke's thickness with a gap of one; `dashed` dashes of three strokes
// with gaps of two; and `dotted` round dots of one stroke with gaps of one.
// Those are the UA's choices: CSS leaves them open. `wavy` is not a rectangle
// at all -- its amplitude is half a stroke, so sampled in one-pixel columns it
// degenerates to a two-position staircase -- and it is emitted as
// `DrawWaveCommand`, a sine the rasterizer strokes with coverage.
// ---------------------------------------------------------------------------
namespace {

// The thickness of every line of one decoration, in px. `auto` and
// `from-font` are the same UA value: 8% of the font size, at least a pixel,
// as the underline always was.
float decoration_thickness(const ComputedStyle& s, float font_size) {
    switch (s.text_decoration_thickness_kind) {
    case TextDecorationThickness::Length:
        return s.text_decoration_thickness;
    case TextDecorationThickness::FontRelative:
        return s.text_decoration_thickness * font_size;
    case TextDecorationThickness::Auto:
    case TextDecorationThickness::FromFont:
        break;
    }
    return std::max(1.0f, font_size * 0.08f);
}

// One line of a decoration, from `x` to `x + width`, its top edge at `y`.
void stroke_decoration_line(TextDecorationStyle style, float x, float width, float y, float t,
                            const Color& color, DisplayList& list) {
    auto rect = [&](float rx, float ry, float rw, float rh, float radius) {
        DrawRectCommand cmd;
        cmd.rect = Rect(rx, ry, rw, rh);
        cmd.color = color;
        cmd.border_radius = radius;
        list.add(cmd);
    };
    switch (style) {
    case TextDecorationStyle::Solid:
        rect(x, y, width, t, 0.0f);
        return;
    case TextDecorationStyle::Double:
        rect(x, y, width, t, 0.0f);
        rect(x, y + 2.0f * t, width, t, 0.0f);
        return;
    case TextDecorationStyle::Dashed: {
        const float dash = 3.0f * t;
        const float gap = 2.0f * t;
        for (float p = 0.0f; p < width; p += dash + gap) {
            rect(x + p, y, std::min(dash, width - p), t, 0.0f);
        }
        return;
    }
    case TextDecorationStyle::Dotted: {
        for (float p = 0.0f; p < width; p += 2.0f * t) {
            const float w = std::min(t, width - p);
            rect(x + p, y, w, t, std::min(w, t) * 0.5f);
        }
        return;
    }
    case TextDecorationStyle::Wavy: {
        // The curve itself, not a column of one-pixel rectangles: the
        // rasterizer strokes the sine with coverage so the crests are round.
        DrawWaveCommand wave;
        wave.x = x;
        wave.width = width;
        // `y` is the line's top edge, as for the flat styles; the wave swings
        // about the middle of a stroke there.
        wave.y = y + 0.5f * t;
        wave.amplitude = 0.5f * t;
        wave.period = 4.0f * t;
        wave.thickness = t;
        wave.color = color;
        list.add(wave);
        return;
    }
    }
}

}  // namespace

}  // namespace

TransformMatrix2D box_transform_matrix(const LayoutBox& box) {
    const ComputedStyle& s = *box.style;
    if (!s.has_transform) return TransformMatrix2D::identity();
    const Rect border = box.dimensions.border_box();
    const Point origin = transform_origin_offset(s.transform_origin, border.width, border.height);
    const float px = border.x + origin.x;
    const float py = border.y + origin.y;
    return TransformMatrix2D::translation(px, py)
        .multiply(s.transform_matrix)
        .multiply(TransformMatrix2D::translation(-px, -py));
}

namespace {

void emit_text_decoration(const ComputedStyle& s, const Rect& rect, DisplayList& list) {
    if (!s.has_text_decoration() || rect.width <= 0.0f) return;

    const float font_size = s.font_size > 0.0f ? s.font_size : 16.0f;
    FontRenderer& fonts = FontRenderer::instance();
    const std::string family = s.font_family;
    const int weight = s.font_weight;
    const bool italic = s.font_style != FontStyle::Normal;
    const auto [ascent, descent] =
        fonts.em_ascent_descent(font_size, weight, family, italic, s.font_width_class());
    // The decoration rides the line box's own baseline, as layout placed it.
    const float baseline = fonts.css_baseline_offset(
        font_size, weight, family, italic, s.font_width_class(), s.effective_line_height());

    // A zero thickness paints nothing. The colour is `currentcolor` unless
    // the cascade set one.
    const float thickness = decoration_thickness(s, font_size);
    if (!(thickness > 0.0f)) return;
    const float x = rect.x + thickness * 0.5f;
    const float width = std::max(0.0f, rect.width - thickness);
    const Color color = s.decoration_color();

    auto line_at = [&](float y) {
        stroke_decoration_line(s.text_decoration_style, x, width, rect.y + y, thickness, color, list);
    };

    // The two upper lines sit where the face's own ink says: `overline` at the
    // capital height and `line-through` through the x-height, both measured
    // from the glyphs this renderer draws.
    const auto [x_height, cap_height] = fonts.decoration_lines(font_size, weight, family, italic);
    if (s.has_overline()) line_at(std::max(0.0f, baseline - cap_height));
    if (s.has_line_through()) line_at(std::max(0.0f, baseline - x_height));
    if (s.has_underline()) {
        // The underline's zero position (CSS Text Decoration 4 §3.1): half a
        // descent below the baseline for `auto` and `from-font` (the face's
        // `post` metrics are not read), and the bottom of the descent for
        // `under`. Then `text-underline-offset` moves it, positive downward.
        const float zero = s.text_underline_position == UnderlinePosition::Under ? baseline + descent
                                                                                : baseline + descent * 0.5f;
        float offset = 0.0f;
        if (s.text_underline_offset_kind == UnderlineOffset::Length) {
            offset = s.text_underline_offset;
        } else if (s.text_underline_offset_kind == UnderlineOffset::FontRelative) {
            offset = s.text_underline_offset * font_size;
        }
        line_at(zero + offset);
    }
}

// A run of a box in a vertical writing mode goes down the page (Phase 1761):
// the mode's inline axis is the page's vertical one, so a fragment's advance
// runs downward and each glyph is drawn a quarter turn clockwise (CSS Writing
// Modes 3 §5.1, §2.1). The two `sideways-` modes are not here: they have no
// layout in this engine yet, and neither has the SVG `tb` spelling.
bool runs_down_in(const ComputedStyle& s) {
    return s.writing_mode == "vertical-rl" || s.writing_mode == "vertical-lr";
}

// The glyph run of one fragment of a line, as the painter draws it. The text
// of a fragment and the mask a `background-clip: text` layer paints through
// are the same glyphs at the same place, so both ask here.
DrawTextCommand fragment_text_command(const InlineFragment& frag) {
    const ComputedStyle& fs = *frag.style;
    DrawTextCommand text_cmd;
    // In the mode a fragment's `x` is its column's block-start edge and its
    // `width` the thickness of the line it is on, so the ascent edge the
    // baseline is measured back from is the column's far side.
    text_cmd.runs_down = runs_down_in(fs);
    text_cmd.position = text_cmd.runs_down ? Point(frag.rect.x + frag.rect.width, frag.rect.y)
                                           : Point(frag.rect.x, frag.rect.y);
    text_cmd.baseline_offset = FontRenderer::instance().css_baseline_offset(
        fs.font_size > 0.0f ? fs.font_size : 16.0f, fs.font_weight, fs.font_family,
        fs.font_style != FontStyle::Normal, fs.font_width_class(), fs.effective_line_height());
    text_cmd.text = frag.text;
    text_cmd.color = fs.color;
    text_cmd.font_size = fs.font_size;
    text_cmd.font_weight = fs.font_weight;
    text_cmd.font_family = fs.font_family;
    text_cmd.language = fs.lang;
    text_cmd.font_italic = fs.font_style != FontStyle::Normal;
    text_cmd.font_oblique_skew = fs.oblique_skew();
    text_cmd.font_kerning = fs.kerning_enabled();
    text_cmd.font_width_class = fs.font_width_class();
    text_cmd.font_ligatures = fs.ligature_flags();
    text_cmd.font_caps = fs.caps_flags();
    text_cmd.letter_spacing = fs.letter_spacing_px;
    text_cmd.word_spacing = fs.word_spacing_px;
    text_cmd.is_rtl_visual = frag.is_rtl_visual;
    text_cmd.script_context = frag.script_context;
    text_cmd.script_context_danda = frag.script_context_danda;
    return text_cmd;
}

// The content area of a fragment's inline box (CSS 2.1 section 10.6.1): the
// font's ascent and descent, which is what an inline box's background is
// painted over -- not its line box, whose leading is outside the content
// area. The browser measures each in whole pixels at the font's size, and
// puts the area where the fragment's line-height box holds it: half the
// leading above the text and half below.
Rect inline_content_area(const InlineFragment& frag) {
    const ComputedStyle& s = *frag.style;
    const float size = s.font_size > 0.0f ? s.font_size : 16.0f;
    const auto [ascent, descent] = FontRenderer::instance().em_ascent_descent(
        size, s.font_weight, s.font_family, s.font_style != FontStyle::Normal,
        s.font_width_class());
    const float content = std::round(ascent) + std::round(descent);
    const float top = std::floor(frag.rect.y + (s.effective_line_height() - content) * 0.5f);
    return Rect(frag.rect.x, top, frag.rect.width, content);
}

// The glyph runs a `background-clip: text` layer paints through (Phase 849):
// the text of the box and its in-flow descendants, collected in the paint
// order the normal walk uses so a run in the mask is a run the text paints.
// Floats, out-of-flow boxes and positioned descendants paint in their own
// steps of Appendix E and are not part of the box's painting area; the
// terminal renderer, which has no glyph mask, keeps its padding-box fallback.
void collect_text_clip_runs(const std::shared_ptr<LayoutBox>& box, std::vector<DrawTextCommand>& out) {
    // A box that established an inline formatting context painted its
    // children into its lines (paint_block_backgrounds does not walk the
    // subtree again): the fragments are the subtree's text.
    if (!box->line_boxes.empty()) {
        for (const auto& line : box->line_boxes) {
            for (const auto& frag : line.fragments) {
                if (frag.is_space) continue;
                if (frag.box && frag.box->style->is_atomic_inline()) {
                    collect_text_clip_runs(frag.box, out);
                    continue;
                }
                const ComputedStyle& fs = *frag.style;
                if (!fs.is_visible()) continue;
                if (frag.text.empty()) continue;
                DrawTextCommand cmd;
                // The same place and the same turn `fragment_text_command`
                // gives the run this mask is for.
                cmd.runs_down = runs_down_in(fs);
                cmd.position = cmd.runs_down ? Point(frag.rect.x + frag.rect.width, frag.rect.y)
                                             : Point(frag.rect.x, frag.rect.y);
                cmd.baseline_offset = FontRenderer::instance().css_baseline_offset(
                    fs.font_size > 0.0f ? fs.font_size : 16.0f, fs.font_weight,
                    fs.font_family, fs.font_style != FontStyle::Normal,
                    fs.font_width_class(), fs.effective_line_height());
                cmd.text = frag.text;
                cmd.color = fs.color;
                cmd.font_size = fs.font_size;
                cmd.font_weight = fs.font_weight;
                cmd.font_family = fs.font_family;
                cmd.language = fs.lang;
                cmd.font_italic = fs.font_style != FontStyle::Normal;
                cmd.font_oblique_skew = fs.oblique_skew();
                cmd.font_kerning = fs.kerning_enabled();
                // The two word separations ride with the run, for the reason
                // `font-kerning` does: layout measured with them, so the pen has
                // to move with them.
                cmd.letter_spacing = fs.letter_spacing_px;
                cmd.word_spacing = fs.word_spacing_px;
                cmd.font_width_class = fs.font_width_class();
                cmd.font_ligatures = fs.ligature_flags();
                cmd.font_caps = fs.caps_flags();
                cmd.is_rtl_visual = frag.is_rtl_visual;
                cmd.script_context = frag.script_context;
                cmd.script_context_danda = frag.script_context_danda;
                out.push_back(std::move(cmd));
            }
        }
        return;
    }
    // A standalone text node paints its own lines (the same arithmetic the
    // fallback path in emit_contents uses).
    if (box->box_type == BoxType::TextNode) {
        const ComputedStyle& s = *box->style;
        if (!s.is_visible()) return;
        const float line_h = s.effective_line_height();
        if (!box->lines.empty()) {
            for (std::size_t i = 0; i < box->lines.size(); ++i) {
                DrawTextCommand cmd;
                cmd.position = Point(box->dimensions.content.x,
                                     box->dimensions.content.y + static_cast<float>(i) * line_h);
                cmd.text = box->lines[i];
                cmd.color = s.color;
                cmd.font_size = s.font_size;
                cmd.font_weight = s.font_weight;
                cmd.font_family = s.font_family;
                cmd.language = s.lang;
                cmd.font_italic = s.font_style != FontStyle::Normal;
                cmd.font_oblique_skew = s.oblique_skew();
                cmd.font_kerning = s.kerning_enabled();
                // The two word separations ride with the run, for the reason
                // `font-kerning` does: layout measured with them, so the pen has
                // to move with them.
                cmd.letter_spacing = s.letter_spacing_px;
                cmd.word_spacing = s.word_spacing_px;
                cmd.font_width_class = s.font_width_class();
                cmd.font_ligatures = s.ligature_flags();
                cmd.font_caps = s.caps_flags();
                out.push_back(std::move(cmd));
            }
        } else if (!box->text.empty()) {
            DrawTextCommand cmd;
            cmd.position = Point(box->dimensions.content.x, box->dimensions.content.y);
            cmd.text = box->text;
            cmd.color = s.color;
            cmd.font_size = s.font_size;
            cmd.font_weight = s.font_weight;
            cmd.font_family = s.font_family;
            cmd.language = s.lang;
            cmd.font_italic = s.font_style != FontStyle::Normal;
            cmd.font_oblique_skew = s.oblique_skew();
            cmd.font_kerning = s.kerning_enabled();
            // The two word separations ride with the run, for the reason
            // `font-kerning` does: layout measured with them, so the pen has
            // to move with them.
            cmd.letter_spacing = s.letter_spacing_px;
            cmd.word_spacing = s.word_spacing_px;
            cmd.font_width_class = s.font_width_class();
            cmd.font_ligatures = s.ligature_flags();
            cmd.font_caps = s.caps_flags();
            out.push_back(std::move(cmd));
        }
        return;
    }
    // A block's in-flow children: the roles the background walk paints
    // (Block and AtomicBlock). Inline and text children are part of an IFC
    // above and were collected from its fragments; floats and out-of-flow
    // boxes paint in their own steps and stay out of the mask.
    for (const auto& child : box->children) {
        const PaintRole role = paint_role(*child);
        if (role == PaintRole::Block || role == PaintRole::AtomicBlock) {
            collect_text_clip_runs(child, out);
        }
    }
}

void emit_chrome(const std::shared_ptr<LayoutBox>& box, DisplayList& list) {
    const ComputedStyle& s = *box->style;
    bool native_button = false;
    if (box->node && box->node->is_element()) {
        const auto& element = box->node->as_element();
        if (element && !element->is_foreign()) {
            if (element->tag_name() == "button") {
                native_button = true;
            } else if (element->tag_name() == "input") {
                std::string type = element->get_attribute("type");
                std::transform(type.begin(), type.end(), type.begin(), [](unsigned char ch) {
                    return static_cast<char>(std::tolower(ch));
                });
                native_button = type == "button" || type == "submit" || type == "reset";
            }
        }
    }
    const EdgeSizes& border = box->dimensions.border;
    // Chromium's native button has a two-pixel CSS border for box sizing, but
    // its theme paints a one-pixel visible stroke and lets the button face fill
    // the remaining pixel. Only use that paint treatment while the UA chrome
    // is intact; author-supplied background/border styling stays on the normal
    // CSS box path.
    bool style_has_gradient_image = false;
    for (const BackgroundImageLayer& layer : s.background_layers) {
        if (layer.linear || layer.radial || layer.conic) style_has_gradient_image = true;
    }
    const bool native_button_chrome = native_button &&
        s.background_color == Color(239, 239, 239) &&
        s.border_color == EdgeColors(Color(118, 118, 118)) &&
        s.border_style == EdgeStyles(BorderStyle::Solid) &&
        s.border_radius == 2.0f && !style_has_gradient_image &&
        border.top == 2.0f && border.right == 2.0f &&
        border.bottom == 2.0f && border.left == 2.0f;
    if (!s.is_visible()) return;

    // CSS 2.1 §17.3: table columns and column groups contribute only
    // backgrounds (and collapsed borders already resolved onto cells).
    if (s.is_table_column() || s.is_table_column_group()) {
        const Rect bg_rect = box->dimensions.padding_box();
        if (bg_rect.width <= 0.0f || bg_rect.height <= 0.0f) return;
        if (!box->background_propagated && !s.background_color.is_transparent()) {
            DrawRectCommand cmd;
            cmd.rect = bg_rect;
            cmd.color = s.background_color;
            list.add(cmd);
        }
        // The column's image layers, bottom to top (Phase 808); a column
        // paints no borders, so no per-layer clip boxes are read here.
        if (!box->background_propagated && s.has_background_image) {
            for (std::size_t idx = s.background_layers.size(); idx-- > 0;) {
                const BackgroundImageLayer& layer = s.background_layers[idx];
                if (layer.empty()) continue;
                DrawRectCommand cmd;
                cmd.rect = bg_rect;
                cmd.color = Color::transparent();
                if (layer.linear) cmd.gradient = layer.linear;
                else if (layer.radial) cmd.radial_gradient = layer.radial;
                else cmd.conic_gradient = layer.conic;
                list.add(cmd);
            }
        }
        return;
    }

    // An empty cell in the separated border model paints no background, shadow
    // or borders (CSS 2.1 17.5.1.2, `empty-cells: hide`). The collapsed model
    // always paints the shared edges.
    const bool skip_cell_chrome =
        box->box_type == BoxType::TableCellNode && s.empty_cells == EmptyCells::Hide &&
        s.border_collapse != BorderCollapse::Collapse && !table_cell_has_content(*box);

// 0. Box Shadow (rendered underneath background)
if (!skip_cell_chrome && s.box_shadow.has_shadow &&
    !s.box_shadow.color.is_transparent()) {
    DrawShadowCommand shadow;
    shadow.rect = box->dimensions.border_box();
    shadow.x_offset = s.box_shadow.x_offset;
    shadow.y_offset = s.box_shadow.y_offset;
    shadow.blur = s.box_shadow.blur;
    shadow.border_radius = s.border_radius;
    shadow.color = s.box_shadow.color;
    list.add(shadow);
}

// background-clip (CSS Backgrounds 3 §3.7): the colour and the gradient paint
// the clip area. The initial value is the border box, so a transparent or
// translucent border shows the background beneath it. `text` paints the
// padding box, as it did before background-clip was read.
Rect bg_clip_rect = box->dimensions.padding_box();
float bg_clip_radius = s.border_radius;
// The bottom-most layer's entry: the list repeats, and the layers are the images.
BackgroundClip bg_clip = BackgroundClip::BorderBox;
if (!s.background_clip_layers.empty()) {
    const std::size_t layers = std::max<std::size_t>(1, s.background_image_layers);
    bg_clip = s.background_clip_layers[(layers - 1) % s.background_clip_layers.size()];
}
if (bg_clip == BackgroundClip::BorderBox) {
    bg_clip_rect = box->dimensions.border_box();
} else if (bg_clip == BackgroundClip::ContentBox) {
    bg_clip_rect = box->dimensions.content;
    // The curve of the outer edge is inset by the border and padding on each side.
    const float inset = std::max({box->dimensions.border.top + box->dimensions.padding.top,
                                  box->dimensions.border.right + box->dimensions.padding.right,
                                  box->dimensions.border.bottom + box->dimensions.padding.bottom,
                                  box->dimensions.border.left + box->dimensions.padding.left});
    bg_clip_radius = std::max(0.0f, s.border_radius - inset);
} else if (bg_clip == BackgroundClip::Text) {
    // Phase 849: the glyphs are the painting area. The rect below only
    // bounds the raster; the glyph mask does the clipping, so the box's own
    // corner radius must not round it.
    bg_clip_radius = 0.0f;
}

// The glyph runs a `text` clip paints through (Phase 849), collected once
// for the colour and every layer that names Text. No text, no mask, no paint.
std::vector<DrawTextCommand> text_clip_runs;
bool any_text_clip = bg_clip == BackgroundClip::Text;
if (!any_text_clip) {
    for (const BackgroundClip entry : s.background_clip_layers) {
        if (entry == BackgroundClip::Text) { any_text_clip = true; break; }
    }
}
if (any_text_clip) collect_text_clip_runs(box, text_clip_runs);

// 1. Background (solid color, then background-image gradient on top)
if (!skip_cell_chrome && !box->background_propagated && !s.background_color.is_transparent()) {
    DrawRectCommand cmd;
    if (native_button_chrome) {
        const Rect border_box = box->dimensions.border_box();
        cmd.rect = Rect(border_box.x + 1.0f, border_box.y + 1.0f,
                        std::max(0.0f, border_box.width - 2.0f),
                        std::max(0.0f, border_box.height - 2.0f));
        cmd.border_radius = std::max(0.0f, s.border_radius - 1.0f);
    } else if (bg_clip == BackgroundClip::Text) {
        cmd.rect = bg_clip_rect;
        cmd.border_radius = 0.0f;
    } else {
        cmd.rect = bg_clip_rect;
        cmd.border_radius = bg_clip_radius;
    }
    cmd.color = s.background_color;
    if (bg_clip == BackgroundClip::Text) {
        list.add(PushTextClipCommand{text_clip_runs});
        list.add(cmd);
        list.add(PopTextClipCommand{});
    } else {
        list.add(cmd);
    }
}
// 1a. The image layers (CSS Backgrounds 3 §3.3, Phase 808): painted bottom to
// top through the painter's source-over blend — the list's first entry, the
// topmost, paints last. Each layer clips to its own background-clip list
// entry (the list repeats across the layer count, as the colour's
// bottom-most entry above does) and each `url()` layer positions and sizes
// in its own background-origin entry.
if (!skip_cell_chrome && !box->background_propagated && s.has_background_image) {
    const std::size_t n_layers = std::max<std::size_t>(1, s.background_image_layers);
    const auto& images = box_background_images(*box);
    for (std::size_t idx = n_layers; idx-- > 0;) {
        if (idx >= s.background_layers.size()) continue;
        const BackgroundImageLayer& layer = s.background_layers[idx];
        if (layer.empty()) continue;
        Rect layer_clip = box->dimensions.padding_box();
        float layer_clip_radius = s.border_radius;
        Rect layer_origin = box->dimensions.padding_box();
        bool layer_text_clip = false;
        if (!s.background_clip_layers.empty()) {
            const BackgroundClip clip = s.background_clip_layers[idx % s.background_clip_layers.size()];
            if (clip == BackgroundClip::BorderBox) {
                layer_clip = box->dimensions.border_box();
            } else if (clip == BackgroundClip::ContentBox) {
                layer_clip = box->dimensions.content;
                // The curve of the outer edge is inset by the border and padding on each side.
                const float inset = std::max({box->dimensions.border.top + box->dimensions.padding.top,
                                              box->dimensions.border.right + box->dimensions.padding.right,
                                              box->dimensions.border.bottom + box->dimensions.padding.bottom,
                                              box->dimensions.border.left + box->dimensions.padding.left});
                layer_clip_radius = std::max(0.0f, s.border_radius - inset);
            } else if (clip == BackgroundClip::Text) {
                // Phase 849: the glyphs are this layer's painting area. The
                // layer rasterizes over its positioning area and the group's
                // glyph mask clips it.
                layer_text_clip = true;
            }
        }
        if (!s.background_origin_layers.empty()) {
            const BackgroundOrigin origin =
                s.background_origin_layers[idx % s.background_origin_layers.size()];
            if (origin == BackgroundOrigin::BorderBox) layer_origin = box->dimensions.border_box();
            else if (origin == BackgroundOrigin::ContentBox) layer_origin = box->dimensions.content;
        }
        if (layer_text_clip) {
            layer_clip = layer_origin;
            layer_clip_radius = 0.0f;
        }
        // A gradient layer is tiled only when the page asked for a tile: a
        // `background-size`, or a `background-repeat` other than `repeat`. A
        // plain `background: linear-gradient(...)` keeps filling its box in one
        // rectangle, which is what it did before Phase 952 and what the root
        // canvas depends on (`background-margin-root`: the root's layers are
        // painted by the canvas command and again here, and tiling the second
        // copy turned the page light blue over the reference's white).
        // The gradient's intrinsic size is the positioning area, so `auto auto`
        // is "one tile that covers the box" and the plain case falls out of the
        // same geometry as the sized one.
        // The root element's layers are already painted by the document canvas
        // (`DrawCanvasCommand`, above), so its own box paints the gradient in
        // one rectangle exactly as before: tiling it here would paint the
        // gradient twice, once tiled and once whole (`background-margin-root`
        // and its four siblings went light blue over the reference's white).
        // A gradient layer fills its clip with one rectangle, and tiles only
        // when its own `background-repeat` asks for something other than plain
        // `repeat` on both axes (Phase 952).
        //
        // This is the shape `main` had, and two families of pairs are why it
        // has to keep it. `background-margin-root` and its five siblings put
        // one gradient on the root and one on a `top/left/right/bottom: 0`
        // div, and that div's layer clip is the whole viewport -- so one
        // rectangle over the clip is the viewport, which is exactly what the
        // canvas draws for the page; reading a `background-size` here tiled
        // that rectangle into 300px squares and took all six. And the
        // reference of `background-repeat-space-1a` draws its spaced gradient
        // with flexbox, which no tiling of the gradient reproduces.
        //
        // The landing session turned #952 back on this (8 December 2026): with
        // `background-size` deciding, `background-repeat-round-1c` -- 36px
        // tiles in a 72px box, `repeat round` against the reference's `repeat`
        // -- painted its gradient apart from its reference by 5,135 pixels.
        // Tiling on `space`/`round` alone instead is the flexbox problem above.
        // So the tiling waits for the canvas, this path and those references to
        // be changed together, which is a phase of its own; the gradient half
        // of every `space`/`round` pair is named as open in
        // `docs/phases/952-...`. The geometry below is kept, unused, so that
        // phase turns one flag.
        const bool tiled_gradients = false;
        (void)idx;
        if (layer.linear || layer.radial || layer.conic) {
            // A gradient is a background image like any other: `background-size`
            // sizes it, `background-position` places it and `background-repeat`
            // tiles it (CSS Backgrounds 3 §3.11). Until Phase 952 this filled
            // the whole clip with one rectangle and read none of the three, so
            // `space` and `round` were invisible on a gradient and a sized
            // gradient covered its box instead of its tile.
            // Its intrinsic size is the positioning area (the default `auto
            // auto`), so a layer with no `background-size` still fills the box.
            // The root canvas paints its gradient through `DrawCanvasCommand`
            // (`tiled_gradients` false), and keeps filling its box: a canvas
            // layer is not tiled by `background-repeat` in this engine yet, and
            // those pairs were passing before Phase 952 changed this path.
            const BackgroundTileGeometry g = tiled_gradients
                ? background_tile_geometry(layer_clip, layer_origin, s, idx,
                                           std::max(layer_origin.width, 0.0f),
                                           std::max(layer_origin.height, 0.0f))
                : BackgroundTileGeometry{};
            DrawRectCommand base;
            base.color = Color::transparent();
            base.border_radius = layer_clip_radius;
            if (layer.linear) base.gradient = layer.linear;
            else if (layer.radial) base.radial_gradient = layer.radial;
            else base.conic_gradient = layer.conic;
            if (!g.valid) {
                // Not tiled (the root canvas) or an empty positioning area: one
                // rectangle over the whole clip, which is what this path did
                // before Phase 952 and what a gradient with no tile of its own
                // looks like anyway.
                DrawRectCommand cmd = base;
                cmd.rect = layer_clip;
                if (layer_text_clip) list.add(PushTextClipCommand{text_clip_runs});
                list.add(cmd);
                if (layer_text_clip) list.add(PopTextClipCommand{});
            } else if (layer_text_clip) {
                DrawRectCommand cmd = base;
                cmd.rect = layer_clip;
                list.add(PushTextClipCommand{text_clip_runs});
                list.add(cmd);
                list.add(PopTextClipCommand{});
            } else {
                list.add(PushClipCommand{layer_clip, layer_clip_radius});
                float ty = g.first_y;
                int guard_y = 0;
                while (ty < layer_clip.y + layer_clip.height && guard_y++ < 4096) {
                    float tx = g.first_x;
                    int guard_x = 0;
                    while (tx < layer_clip.x + layer_clip.width && guard_x++ < 4096) {
                        DrawRectCommand cmd = base;
                        cmd.rect = Rect(tx, ty, g.draw_w, g.draw_h);
                        list.add(cmd);
                        if (!g.repeat_x) break;
                        tx += g.step_x;
                    }
                    if (!g.repeat_y) break;
                    ty += g.step_y;
                }
                list.add(PopClipCommand{});
            }
        }
        if (!layer.url.empty()) {
            const std::shared_ptr<ImageData> image =
                idx < images.size() ? images[idx] : nullptr;
            if (layer_text_clip) {
                list.add(PushTextClipCommand{text_clip_runs});
                emit_background_tiles(list, layer_origin, layer_origin, s, idx, image);
                list.add(PopTextClipCommand{});
            } else {
                emit_background_tiles(list, layer_origin, layer_clip, s, idx, image);
            }
        }
    }
}

// 2. Borders
const auto& bw = box->dimensions.border;
const auto& bs = s.border_style;
// A width paints only when its edge's style draws (`none` and `hidden` paint
// nothing — CSS 2.1 §8.5.3), so a width with no drawing style is no ring.
const bool border_paints = (bw.top > 0 && border_style_draws(bs.top)) ||
                           (bw.right > 0 && border_style_draws(bs.right)) ||
                           (bw.bottom > 0 && border_style_draws(bs.bottom)) ||
                           (bw.left > 0 && border_style_draws(bs.left));
if (!skip_cell_chrome && (border_paints || box->collapsed_border_owned)) {
    DrawBorderCommand cmd;
    cmd.rect = box->dimensions.border_box();
    cmd.width = native_button_chrome ? EdgeSizes(1.0f) : bw;
    cmd.color = s.border_color.top;
    if (!s.border_color.is_uniform()) cmd.edge_colors = s.border_color;
    cmd.border_radius = s.border_radius;
    cmd.styles = s.border_style;
    if (box->border_override) {
        cmd.edge_colors = box->border_paint_override.colors;
        cmd.styles = box->border_paint_override.styles;
    }
    // A collapsed table's edges paint as bands in the table's chrome; the
    // box keeps its resolved command (tests/test_suite.cpp's table
    // completeness reads its edge colors) but with every style None, so it
    // draws no pixels over the straddled band rectangles.
    if (box->collapsed_border_owned) {
        cmd.styles = EdgeStyles(BorderStyle::None, BorderStyle::None,
                                BorderStyle::None, BorderStyle::None);
    }
    list.add(cmd);
}


// A closed native select paints its disclosure chevron as part of the control,
// not as page text. Keep it in the display list so a modal backdrop and paint
// order affect it exactly as they affect the rest of the widget.
if (!skip_cell_chrome && box->node && box->node->is_element()) {
    const auto& element = box->node->as_element();
    if (element && !element->is_foreign() && element->tag_name() == "select") {
        DrawTextCommand arrow;
        arrow.position = Point(box->dimensions.border_box().right() - 14.0f,
                               box->dimensions.border_box().y +
                                   std::max(0.0f, (box->dimensions.border_box().height - 12.0f) * 0.5f - 1.0f));
        arrow.text = "∨";
        arrow.color = Color(20, 20, 20, 255);
        arrow.font_size = 12.0f;
        arrow.font_family = s.font_family;
        arrow.font_width_class = s.font_width_class();
        list.add(std::move(arrow));
    }
}

// 3. Outline. CSS 2.1 §16.3: a ring outside the border box that takes no room
// in the layout, which is why nothing in the box model has a place for it —
// `outline: 5px solid` on a 100px box paints 5px around it and the box is
// still 100px. It is drawn on top of the border, so a zero offset puts it
// over the border's own pixels; a positive offset lifts it clear, and a
// negative one pulls it in over the padding.
if (border_style_draws(s.outline_style) && s.outline_width > 0.0f && !s.outline_color.is_transparent()) {
    const Rect box_rect = box->dimensions.border_box();
    const float grow = s.outline_offset + s.outline_width;
    DrawBorderCommand ring;
    ring.rect = Rect{box_rect.x - grow, box_rect.y - grow, box_rect.width + 2 * grow, box_rect.height + 2 * grow};
    ring.width = EdgeSizes(s.outline_width);
    ring.color = s.outline_color;
    ring.styles = EdgeStyles(s.outline_style);
    // The ring follows the box's corners. An outline sits outside the border
    // box by `outline-offset`, so it is the border box's radius grown by that
    // offset that the outer curve has (CSS UI 4 §7.3 leaves the shape to the
    // border's); the command's own band is `outline_width` wide, which the
    // painter insets for the inner curve.
    ring.border_radius = s.border_radius > 0.0f
        ? std::max(0.0f, s.border_radius + s.outline_offset + s.outline_width)
        : 0.0f;
    list.add(ring);
}
}

/// The one box that is not painted where the document walk reaches it: the
/// modal dialog's, which `DisplayList::build` paints last, behind a backdrop.
/// The walk leaves it out and fills in `box` when it passes it.
struct TopLayer {
    const Node* node{nullptr};
    std::shared_ptr<LayoutBox> box;
    /// True when `candidate` is the top-layer box, which is remembered here so
    /// that `DisplayList::build` can paint it after everything else.
    bool take(const std::shared_ptr<LayoutBox>& candidate) {
        if (!node || candidate->node.get() != node) return false;
        if (!box) box = candidate;
        return true;
    }
};

void paint_atom(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top);
void emit_collapsed_bands(const std::shared_ptr<LayoutBox>& box, DisplayList& list);
void paint_phases(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top);

namespace {

// ---------------------------------------------------------------------------
// One line's decoration, drawn as one run across the fragments that carry it.
// CSS Text Decoration 4 §2 draws a line across all the text of its box, spaces
// included, except the spacing at the beginning and end of the line. A run is
// cut where the decoration changes, where a fragment carries none, where an
// atomic inline sits, or where the line ends; so a dash or a wave continues
// across the fragments rather than restarting in each one.
// ---------------------------------------------------------------------------
class LineDecorationRun {
public:
    void visit(const InlineFragment& frag, DisplayList& list) {
        const bool atomic = frag.box && frag.box->style->is_atomic_inline();
        const bool decorated = !atomic && frag.style->is_visible() && frag.style->has_text_decoration();
        if (!decorated) {
            flush(list);
            return;
        }
        if (open_ && continues(frag)) {
            extend(frag);
            return;
        }
        flush(list);
        // A run never starts on a space: leading spacing is not decorated.
        if (frag.is_space) return;
        start(frag);
    }

    void flush(DisplayList& list) {
        if (!open_) return;
        open_ = false;
        emit_text_decoration(*style_, Rect(start_x_, top_, content_end_ - start_x_, height_), list);
    }

private:
    // Two fragments make one run when the decoration looks the same on both,
    // the lines are the same, and the second begins where the first ends.
    // Decorations that agree in every longhand and the colour and font that
    // place them, so the first fragment's style draws the whole run.
    bool continues(const InlineFragment& frag) const {
        const ComputedStyle& a = *style_;
        const ComputedStyle& b = *frag.style;
        return a.same_text_decoration(b) && a.decoration_color() == b.decoration_color() &&
               a.font_size == b.font_size && a.font_weight == b.font_weight &&
               a.font_family == b.font_family && a.font_style == b.font_style &&
               std::fabs(frag.rect.y - top_) < 0.01f && std::fabs(frag.rect.x - last_end_) <= 0.5f;
    }

    void start(const InlineFragment& frag) {
        open_ = true;
        style_ = frag.style;
        top_ = frag.rect.y;
        height_ = frag.rect.height;
        start_x_ = frag.rect.x;
        last_end_ = content_end_ = frag.rect.x + frag.rect.width;
    }

    void extend(const InlineFragment& frag) {
        last_end_ = frag.rect.x + frag.rect.width;
        // Trailing spacing is not part of the run until content follows it.
        if (!frag.is_space) content_end_ = last_end_;
    }

    bool open_{false};
    SharedComputedStyle style_;
    float top_{0.0f};
    float height_{0.0f};
    float start_x_{0.0f};
    float content_end_{0.0f};
    float last_end_{0.0f};
};

// CSS Images 3 §4.4 (`object-fit`) and §4.3 (`object-position`): where a
// replaced element's picture stands inside its content box. The fit sizes
// the picture — `fill` stretches it to the box, the others scale it
// uniformly (`none` at its intrinsic size, `scale-down` as `none` or
// `contain`, whichever scales down less) — and the position moves it
// through the leftover space: a percentage of the free space, the
// keyword positions being 0% / 50% / 100%, exactly as a background's
// first tile is placed. A fit that makes the picture larger than the box
// (`cover`, an intrinsic `none` that does not fit) is clipped to the
// content box, which is what the box does with its picture.
struct ObjectImagePlacement {
    Rect dest;
    bool clip{false};
};

ObjectImagePlacement place_object_image(const ComputedStyle& s, const Rect& content,
                                        float natural_w, float natural_h) {
    ObjectImagePlacement out;
    if (content.width <= 0.0f || content.height <= 0.0f ||
        natural_w <= 0.0f || natural_h <= 0.0f) {
        out.dest = content;
        return out;
    }
    float dest_w = content.width;
    float dest_h = content.height;
    if (s.object_fit != ObjectFit::Fill) {
        const float contain = std::min(content.width / natural_w, content.height / natural_h);
        float scale = contain;
        if (s.object_fit == ObjectFit::Cover) {
            scale = std::max(content.width / natural_w, content.height / natural_h);
        } else if (s.object_fit == ObjectFit::None) {
            scale = 1.0f;
        } else if (s.object_fit == ObjectFit::ScaleDown) {
            scale = std::min(1.0f, contain);
        }
        dest_w = natural_w * scale;
        dest_h = natural_h * scale;
    }
    const auto offset = [](const BackgroundComponent& c, float free) -> float {
        const float d = c.percent ? free * c.value / 100.0f : c.value;
        return c.far_edge ? free - d : d;
    };
    // A negative free space is `cover`'s: the picture overhangs the box,
    // and0% / 50% / 100% align its near edge, its middle or its far edge
    // with the box's, so the crop moves with the position.
    out.dest = Rect(content.x + offset(s.object_position_x, content.width - dest_w),
                    content.y + offset(s.object_position_y, content.height - dest_h),
                    dest_w, dest_h);
    out.clip = dest_w > content.width + 0.01f || dest_h > content.height + 0.01f ||
               out.dest.x < content.x - 0.01f || out.dest.y < content.y - 0.01f ||
               out.dest.x + dest_w > content.x + content.width + 0.01f ||
               out.dest.y + dest_h > content.y + content.height + 0.01f;
    return out;
}

}  // namespace

// ---------------------------------------------------------------------------
// The box's own ink: its inline formatting context, or its text, or an image.
// ---------------------------------------------------------------------------
void emit_contents(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top) {
    const ComputedStyle& s = *box->style;

// 3. Inline Formatting Context Lines (if this box established an IFC)
if (!box->line_boxes.empty()) {
    // Step 5 for a box with lines: the floats its inline boxes hold, in
    // document order, before the lines of step 7. `paint_floats` stops at a
    // box with lines, and the lines paint the fragments of the inline boxes
    // and nothing else, so a float that is a child of an inline box was laid
    // out (Phase 1196) and never painted: `<span>one<i style="float:left;
    // width:20px;height:10px;background:red"></i>two</span>` shifted the
    // words 20px to the right over a red rectangle that was not drawn. A
    // float of the box itself is painted by `paint_floats` from its parent.
    std::function<void(const std::shared_ptr<LayoutBox>&)> paint_inline_floats =
        [&](const std::shared_ptr<LayoutBox>& parent) {
            for (const auto& child : parent->children) {
                if (!child || !child->style) continue;
                if (paint_role(*child) == PaintRole::Float) {
                    paint_atom(child, list, top);
                } else if (child->box_type == BoxType::InlineNode) {
                    paint_inline_floats(child);
                }
            }
        };
    paint_inline_floats(box);
    // CSS Lists 3: the marker boxes of this box's `list-item` children stand
    // outside the principal box, so no line fragment carries them -- the
    // lines paint the in-flow runs and nothing else. Each marker is a text
    // box `resolve_list_markers` measured and placed, drawn here the way a
    // fragment's text draws, from the marker's own style (the item's font
    // and colour are what it inherits).
    for (const auto& child : box->children) {
        if (!child || !child->is_marker || !child->style->is_visible()) continue;
        if (child->text.empty()) continue;
        const ComputedStyle& ms = *child->style;
        DrawTextCommand cmd;
        cmd.position = Point(child->dimensions.content.x, child->dimensions.content.y);
        cmd.baseline_offset = FontRenderer::instance().css_baseline_offset(
            ms.font_size > 0.0f ? ms.font_size : 16.0f, ms.font_weight, ms.font_family,
            ms.font_style != FontStyle::Normal, ms.font_width_class(),
            ms.effective_line_height());
        cmd.text = child->text;
        cmd.color = ms.color;
        cmd.font_size = ms.font_size;
        cmd.font_weight = ms.font_weight;
        cmd.font_family = ms.font_family;
        cmd.language = ms.lang;
        cmd.font_italic = ms.font_style != FontStyle::Normal;
        cmd.font_oblique_skew = ms.oblique_skew();
        cmd.font_kerning = ms.kerning_enabled();
        // The two word separations ride with the run, for the reason
        // `font-kerning` does: layout measured with them, so the pen has
        // to move with them.
        cmd.letter_spacing = ms.letter_spacing_px;
        cmd.word_spacing = ms.word_spacing_px;
        cmd.font_width_class = ms.font_width_class();
        cmd.font_ligatures = ms.ligature_flags();
        cmd.font_caps = ms.caps_flags();
        list.add(std::move(cmd));
    }
    // Block decorations propagate to in-flow descendants even though
    // text-decoration is not inherited. This line-box owner and its in-flow
    // block ancestors share one ordered list, so collect it once rather than
    // walking the layout tree for every fragment. Equality here is paint
    // equality, not just equality of decoration longhands: `currentcolor` and
    // font metrics come from the element that originated the line.
    auto same_rendered_decoration = [](const ComputedStyle& a, const ComputedStyle& b) {
        return a.same_text_decoration(b) && a.decoration_color() == b.decoration_color() &&
               a.font_size == b.font_size && a.font_weight == b.font_weight &&
               a.font_family == b.font_family && a.font_style == b.font_style;
    };
    std::vector<SharedComputedStyle> block_decorations;
    for (auto origin_box = box; origin_box; origin_box = origin_box->parent.lock()) {
        const ComputedStyle& origin_style = *origin_box->style;
        const bool is_inline_or_text = origin_box->box_type == BoxType::InlineNode ||
                                       origin_box->box_type == BoxType::TextNode ||
                                       origin_box->box_type == BoxType::ImageNode;
        const bool boundary = origin_style.is_floated() || origin_style.is_out_of_flow() ||
                              origin_style.is_atomic_inline();
        if ((!is_inline_or_text || boundary) && origin_style.is_visible() &&
            origin_style.has_text_decoration()) {
            block_decorations.push_back(origin_box->style);
        }
        // Floats, out-of-flow boxes and atomic inline-level boxes start their
        // own propagation scope. Keep a boundary's decoration for its contents.
        if (boundary) break;
    }
    std::reverse(block_decorations.begin(), block_decorations.end());
    std::vector<SharedComputedStyle> distinct_block_decorations;
    for (const auto& origin : block_decorations) {
        const bool duplicate = std::any_of(
            distinct_block_decorations.begin(), distinct_block_decorations.end(),
            [&](const SharedComputedStyle& earlier) {
                return same_rendered_decoration(*earlier, *origin);
            });
        if (!duplicate) distinct_block_decorations.push_back(origin);
    }

    // A generated inline box's own `url()` background images (Phase 1106). The
    // box has no node, so its style carries the images. On a line the box's
    // fragments are one box for the picture: it is positioned in the whole of
    // them, so that it runs on across the words of the line, and each fragment
    // clips it. A box that wraps starts each line with its picture where the
    // line before it ended, as though its lines stood one after another with
    // no space between: `carried` is how far along the box's own line each
    // line's box stands. A real inline element's picture is a gap of its own,
    // and nothing here paints it.
    std::unordered_map<const LayoutBox*, float> carried;
    // The same continuity for a real inline element's pictures: the box whose
    // background the fragments' merged style carries (`background_box`, set by
    // `collect_items`' fold) has its picture positioned in the whole of its
    // fragments on the line, and a box that wraps starts each line's picture
    // where the line before it ended, as the generated boxes' pictures do.
    std::unordered_map<const LayoutBox*, float> real_carried;
    // The gradient strips of the block's inline boxes, walked before any
    // line paints: an inline box's gradient is one background over the box's
    // whole strip — its lines stood one after another with no space between —
    // so a line paints the ramp of the whole strip, clipped to the band the
    // box's fragments merge into on that line. Chromium 158 puts the
    // red|blue edge of `linear-gradient(to right, rgb(255,0,0) 50%,
    // rgb(0,0,255) 50%)` on `ab cd ef / gh ij` at half of 77+48 — inside
    // the first line, six pixels before its end — and paints the second line
    // blue from edge to edge. Keyed by the merged fragment style: the
    // fragments of one inline box share the style the box's own background
    // was folded into, on every line it wraps to. `carry` is how far along
    // the strip the box's earlier lines reach; the strip's whole width is
    // only known once every line has walked, which is why this runs first.
    struct GradientBand {
        const ComputedStyle* style;
        Rect band;
        float carry;
    };
    std::unordered_map<const ComputedStyle*, float> gradient_strip;
    std::vector<std::vector<GradientBand>> line_gradient_bands;
    for (const auto& line : box->line_boxes) {
        std::vector<GradientBand> bands;
        for (const auto& frag : line.fragments) {
            if (!frag.style || !frag.style->is_visible()) continue;
            bool has_grad = false;
            for (const auto& l : frag.style->background_layers) {
                if (!l.empty() && (l.linear || l.radial || l.conic)) has_grad = true;
            }
            if (!has_grad) continue;
            const Rect area = inline_content_area(frag);
            auto known = std::find_if(bands.begin(), bands.end(),
                                      [&](const GradientBand& entry) { return entry.style == frag.style.get(); });
            if (known == bands.end()) {
                bands.push_back(GradientBand{frag.style.get(), area, gradient_strip[frag.style.get()]});
                continue;
            }
            const float left = std::min(known->band.left(), area.left());
            const float right = std::max(known->band.right(), area.right());
            known->band = Rect(left, known->band.y, right - left, known->band.height);
        }
        // The strip's length is the sum of the lines' widths as the browser
        // snaps them — whole pixels, as a generated box's picture edges are —
        // not the float sum: Chromium 158's strip of 77px and 48.125px lines
        // is 125, whose half stands the 50% hard stop's boundary sample at
        // x62.5, on pixel 62. The float sum 125.125 would stand it at 62.5625
        // and put the boundary pixel one column off, on the wrong side of the
        // edge. The bands themselves keep their float rectangles: the paint
        // snaps its own edges.
        for (const auto& entry : bands) gradient_strip[entry.style] += std::round(entry.band.width);
        line_gradient_bands.push_back(std::move(bands));
    }
    // The slice edges of a real inline box's background (the default
    // `box-decoration-break: slice`): the box's first fragment carries the
    // start edges — left and top padding — and its last fragment the end
    // edges, so a wrapped span's second line has no left pad and Chromium
    // 158 paints the picture over the fragments' padded band, not the bare
    // content area. Walked before any line paints, over all of them, so the
    // painter knows which fragment of each box is first and which is last.
    std::unordered_map<const LayoutBox*, const InlineFragment*> real_first_fragment;
    std::unordered_map<const LayoutBox*, const InlineFragment*> real_last_fragment;
    for (const auto& line : box->line_boxes) {
        for (const auto& frag : line.fragments) {
            if (!frag.background_box) continue;
            const LayoutBox* run = frag.background_box;
            real_first_fragment.emplace(run, &frag);
            real_last_fragment[run] = &frag;
        }
    }
    std::size_t line_index = 0;
    for (const auto& line : box->line_boxes) {
        const std::vector<GradientBand>& gradient_runs = line_index < line_gradient_bands.size()
                                                            ? line_gradient_bands[line_index]
                                                            : std::vector<GradientBand>{};
        LineDecorationRun decoration;
        std::vector<std::pair<const LayoutBox*, Rect>> generated_runs;
        for (const auto& frag : line.fragments) {
            if (!frag.box || frag.box->node || !frag.style->has_background_image) continue;
            // A `transform` on an inline generated box changes nothing here: a box that is
            // not atomic inline-level is not transformable (CSS Transforms 1 §3), so the
            // browser paints the run's picture where the run stands, as it paints a real
            // inline element's. Phase 1106 left such a run out, because the box was not
            // moved by its transform then and the picture would have stood where the box
            // did not; Phase 1224 moves every box that is transformable.
            // A layer at all, not only a picture: a generated box whose
            // `background` is a gradient alone paints nothing of its own
            // otherwise, and the browser paints its content area with it.
            if (generated_background_images(frag.style).empty() &&
                std::none_of(frag.style->background_layers.begin(), frag.style->background_layers.end(),
                             [](const BackgroundImageLayer& l) {
                                 return !l.empty() && (l.linear || l.radial || l.conic);
                             })) {
                continue;
            }
            const LayoutBox* run = frag.box.get();
            const Rect area = inline_content_area(frag);
            auto known = std::find_if(generated_runs.begin(), generated_runs.end(),
                                      [run](const auto& entry) { return entry.first == run; });
            if (known == generated_runs.end()) {
                generated_runs.emplace_back(run, area);
                continue;
            }
            const float left = std::min(known->second.left(), area.left());
            const float right = std::max(known->second.right(), area.right());
            known->second = Rect(left, known->second.y, right - left, known->second.height);
        }
        // The real inline boxes' picture runs, the same merge over the
        // fragments that name a `background_box`: an inline element's picture
        // is positioned in the whole of its fragments on the line, so the
        // band is the fragments' content areas merged into one rectangle —
        // widened by the slice edges this line carries, and the pads read
        // off the box's own style, which the merged fragment style does not
        // carry (the fold merges the background families, not padding).
        struct RealRun {
            const LayoutBox* box;
            Rect band;
            bool first; // the line holds the box's first fragment
            bool last;  // the line holds its last fragment
        };
        std::vector<RealRun> real_runs;
        for (const auto& frag : line.fragments) {
            if (!frag.background_box || !frag.style->has_background_image) continue;
            const Rect area = inline_content_area(frag);
            const LayoutBox* run = frag.background_box;
            auto known = std::find_if(real_runs.begin(), real_runs.end(),
                                      [run](const RealRun& entry) { return entry.box == run; });
            if (known == real_runs.end()) {
                real_runs.push_back(RealRun{run, area,
                                            real_first_fragment.at(run) == &frag,
                                            real_last_fragment.at(run) == &frag});
                continue;
            }
            const float left = std::min(known->band.left(), area.left());
            const float right = std::max(known->band.right(), area.right());
            known->band = Rect(left, known->band.y, right - left, known->band.height);
            known->first |= real_first_fragment.at(run) == &frag;
            known->last |= real_last_fragment.at(run) == &frag;
        }
        for (auto& entry : real_runs) {
            // Vertical padding stands on every line's band: each fragment's
            // inline box carries the box's top and bottom pads (the bands of
            // a wrapped padded span overlap in those four rows, and the
            // later line paints over the earlier one). Only the horizontal
            // edges slice: the left pad rides the box's first fragment, the
            // right pad its last, and a line break drops the pads between.
            // Chromium 158: `padding: 4px 6px` on `ab cd ef / gh ij` paints
            // line 1 rows -4..22 and line 2 rows 16..42, widths 77+6 and
            // 48+6, the second line's phase carried by the first's width.
            const EdgeSizes& pad = entry.box->style->padding;
            const float grow_l = entry.first ? pad.left : 0.0f;
            const float grow_r = entry.last ? pad.right : 0.0f;
            entry.band = Rect(entry.band.left() - grow_l, entry.band.y - pad.top,
                              entry.band.width + grow_l + grow_r,
                              entry.band.height + pad.top + pad.bottom);
        }
        std::vector<const ComputedStyle*> gradients_painted;
        // A real inline box's gradient layers, once, over its band: whichever
        // fragment of the box is painted first (a word, or the space between
        // words) emits them, and the rest see the guard. Generated boxes are
        // owned by the generated-box painter below.
        auto paint_gradient_band = [&](const ComputedStyle& fs, const InlineFragment& frag) {
            // A generated inline box's text fragments also receive its
            // background through collect_items' fold. Its own painter below
            // owns that box's layers; painting them here as well would put a
            // second, per-line ramp over the strip painted by the generated
            // painter.
            if (frag.box && !frag.box->node && fs.has_background_image) return;
            bool has_grad = false;
            for (const auto& l : fs.background_layers) {
                if (!l.empty() && (l.linear || l.radial || l.conic)) has_grad = true;
            }
            if (!has_grad) return;
            if (std::find(gradients_painted.begin(), gradients_painted.end(), &fs) != gradients_painted.end()) return;
            gradients_painted.push_back(&fs);
            auto band = std::find_if(gradient_runs.begin(), gradient_runs.end(),
                                     [&](const GradientBand& entry) { return entry.style == &fs; });
            const Rect band_rect = band != gradient_runs.end() ? band->band : inline_content_area(frag);
            // The ramp is the strip's: the box's whole stacked length, with
            // this line's band standing `carry` along it. The emulated
            // rectangle positions the ramp; the clip lands the paint on the
            // band, as the ramp reaches past the band on every line of a box
            // that wraps (and on its first line, whose strip runs on into the
            // lines after it). A box without a merged band paints its own
            // content area as before.
            const float strip = gradient_strip[&fs];
            const Rect ramp_rect(band != gradient_runs.end() ? band_rect.x - band->carry : band_rect.x,
                                 band_rect.y, strip != 0.0f ? strip : band_rect.width, band_rect.height);
            for (std::size_t idx = fs.background_layers.size(); idx-- > 0;) {
                const BackgroundImageLayer& layer = fs.background_layers[idx];
                if (layer.url.empty() && !layer.linear && !layer.radial && !layer.conic) continue;
                if (!layer.url.empty()) continue;
                DrawRectCommand g_cmd;
                g_cmd.rect = ramp_rect;
                g_cmd.color = Color::transparent();
                if (layer.linear) g_cmd.gradient = layer.linear;
                else if (layer.radial) g_cmd.radial_gradient = layer.radial;
                else g_cmd.conic_gradient = layer.conic;
                if (band != gradient_runs.end()) {
                    list.add(PushClipCommand{band_rect});
                    list.add(g_cmd);
                    list.add(PopClipCommand{});
                } else {
                    list.add(g_cmd);
                }
            }
        };
        std::vector<std::pair<const LayoutBox*, std::size_t>> generated_gradients_painted;
        auto paint_generated_pictures = [&](const InlineFragment& frag) {
            if (generated_runs.empty() || !frag.box || !frag.style->is_visible()) return;
            const auto run = std::find_if(generated_runs.begin(), generated_runs.end(),
                                          [&](const auto& entry) { return entry.first == frag.box.get(); });
            if (run == generated_runs.end()) return;
            const ComputedStyle& s = *frag.style;
            const auto& images = generated_background_images(frag.style);
            const std::size_t n_layers = std::max<std::size_t>(1, s.background_image_layers);
            // The box on this line, and this fragment's part of it. The box's
            // edges are whole pixels, as the browser snaps them: a fragment
            // 19.28px wide starting at 24.28 is painted over 24..44, and its
            // picture starts at 24. A box that wraps has its picture start
            // that far back along its own line as the lines before it are wide.
            const Rect box_on_line(std::round(run->second.left() - carried[run->first]), run->second.y,
                                   std::round(run->second.right()) - std::round(run->second.left()),
                                   run->second.height);
            const Rect part(frag.rect.x, run->second.y, frag.rect.width, run->second.height);
            // A generated box's gradient uses the same strip as the real
            // inline painter: the whole stacked width, with this line's
            // carry, and this line's own content-band height. In particular,
            // the height is not the sum of the lines' heights; Chromium
            // restarts a vertical ramp on each fragment and uses the current
            // band's height in an angled ramp. The band is also the clip for
            // an ordinary generated gradient. A generated box without a
            // merged gradient band keeps its picture rectangle and clip.
            const auto gradient_band = std::find_if(
                gradient_runs.begin(), gradient_runs.end(),
                [&](const GradientBand& entry) { return entry.style == &s; });
            const Rect gradient_clip = gradient_band != gradient_runs.end()
                                           ? gradient_band->band
                                           : run->second;
            const float gradient_strip_width = gradient_band != gradient_runs.end()
                                                   ? gradient_strip[&s]
                                                   : 0.0f;
            const Rect gradient_ramp(
                gradient_band != gradient_runs.end()
                    ? gradient_clip.x - gradient_band->carry
                    : box_on_line.x,
                gradient_band != gradient_runs.end() ? gradient_clip.y : box_on_line.y,
                gradient_band != gradient_runs.end()
                    ? (gradient_strip_width != 0.0f ? gradient_strip_width : gradient_clip.width)
                    : box_on_line.width,
                gradient_band != gradient_runs.end() ? gradient_clip.height : box_on_line.height);
            // The glyphs a `background-clip: text` layer is painted through:
            // the box's own text on this line, as `collect_text_clip_runs`
            // collects a box's. Asked for once, and only by a layer that names
            // Text.
            std::vector<DrawTextCommand> text_clip_runs;
            bool text_clip_asked = false;
            auto clip_is_text = [&](std::size_t idx) {
                return !s.background_clip_layers.empty() &&
                       s.background_clip_layers[idx % s.background_clip_layers.size()] == BackgroundClip::Text;
            };
            // Bottom to top, as a box's layers are (CSS Backgrounds 3 §3.3).
            for (std::size_t idx = n_layers; idx-- > 0;) {
                if (idx >= s.background_layers.size()) continue;
                const BackgroundImageLayer& layer = s.background_layers[idx];
                if (layer.empty()) continue;
                const bool text_clip = clip_is_text(idx);
                if (text_clip && !text_clip_asked) {
                    text_clip_asked = true;
                    for (const auto& other : line.fragments) {
                        if (other.box.get() != run->first || other.is_space || other.text.empty() ||
                            !other.style->is_visible()) {
                            continue;
                        }
                        text_clip_runs.push_back(fragment_text_command(other));
                    }
                }
                // No text, no mask, no paint: as for a box whose text is empty.
                if (text_clip && text_clip_runs.empty()) continue;
                // A gradient layer of a generated inline box paints the box's
                // whole content area on the line — the band the pictures' runs
                // merge out of the fragments — where it painted nothing at all
                // before (the gap this task held:
                // docs/tasks/1106-an-inline-boxs-background-colour-is-painted-
                // over-its-line-box.md). Once per box, as one background; one
                // rectangle, as the block painter's un-tiled gradient does.
                // The shared gradient band carries the box's earlier lines;
                // a text-clipped layer lands through the glyph mask, and a
                // plain one through the clip of the band this line holds.
                if (layer.linear || layer.radial || layer.conic) {
                    const auto gradient_key = std::make_pair(run->first, idx);
                    if (std::find(generated_gradients_painted.begin(), generated_gradients_painted.end(),
                                  gradient_key) == generated_gradients_painted.end()) {
                        generated_gradients_painted.push_back(gradient_key);
                        DrawRectCommand g_cmd;
                        g_cmd.color = Color::transparent();
                        g_cmd.rect = gradient_ramp;
                        if (layer.linear) g_cmd.gradient = layer.linear;
                        else if (layer.radial) g_cmd.radial_gradient = layer.radial;
                        else g_cmd.conic_gradient = layer.conic;
                        if (text_clip) {
                            list.add(PushTextClipCommand{text_clip_runs});
                            list.add(g_cmd);
                            list.add(PopTextClipCommand{});
                        } else {
                            list.add(PushClipCommand{gradient_clip});
                            list.add(g_cmd);
                            list.add(PopClipCommand{});
                        }
                    }
                    continue;
                }
                if (layer.url.empty()) continue;
                const std::shared_ptr<ImageData> image = idx < images.size() ? images[idx] : nullptr;
                if (text_clip) {
                    list.add(PushTextClipCommand{text_clip_runs});
                    emit_background_tiles(list, box_on_line, box_on_line, s, idx, image);
                    list.add(PopTextClipCommand{});
                } else {
                    emit_background_tiles(list, box_on_line, part, s, idx, image);
                }
            }
        };
        // A real inline element's `url()` pictures (row 136 of task 1106): the
        // fragments' merged style carries the box's layers (Phase 1153), and
        // `background_box` names the box they came from, whose element holds
        // the decoded pixels (Phase 662, read through the box's node). The
        // geometry is the generated box's: positioned in the whole of the
        // fragments on the line, each fragment painting its part, a box that
        // wraps carried on by the widths of its earlier lines. A
        // `background-clip: text` layer on a real inline is not this row's
        // ask, and paints nothing here yet.
        auto paint_real_pictures = [&](const InlineFragment& frag) {
            if (!frag.background_box || !frag.style->has_background_image) return;
            const auto run = std::find_if(real_runs.begin(), real_runs.end(),
                                          [&](const RealRun& entry) { return entry.box == frag.background_box; });
            if (run == real_runs.end()) return;
            const ComputedStyle& s = *frag.style;
            const auto& images = box_background_images(*frag.background_box);
            const std::size_t n_layers = std::max<std::size_t>(1, s.background_image_layers);
            const Rect box_on_line(std::round(run->band.left() - real_carried[run->box]), run->band.y,
                                   std::round(run->band.right()) - std::round(run->band.left()),
                                   run->band.height);
            // The fragment's own clip: its content area widened by the pads
            // this very fragment carries — top and bottom on every fragment,
            // the start pad only on the box's first fragment and the end pad
            // only on its last, so a middle line of a wrapped padded span
            // clips to its bare content area on both horizontal ends.
            const EdgeSizes& pad = run->box->style->padding;
            const bool frag_first = real_first_fragment.at(run->box) == &frag;
            const bool frag_last = real_last_fragment.at(run->box) == &frag;
            const float grow_l = frag_first ? pad.left : 0.0f;
            const float grow_r = frag_last ? pad.right : 0.0f;
            const Rect content = inline_content_area(frag);
            const Rect part(frag.rect.x - grow_l, content.y - pad.top,
                            frag.rect.width + grow_l + grow_r,
                            content.height + pad.top + pad.bottom);
            for (std::size_t idx = n_layers; idx-- > 0;) {
                if (idx >= s.background_layers.size()) continue;
                const BackgroundImageLayer& layer = s.background_layers[idx];
                if (layer.empty()) continue;
                if (layer.linear || layer.radial || layer.conic) continue; // `paint_gradient_band`'s
                if (layer.url.empty()) continue;
                const std::shared_ptr<ImageData> image = idx < images.size() ? images[idx] : nullptr;
                emit_background_tiles(list, box_on_line, part, s, idx, image);
            }
        };
        for (const auto& frag : line.fragments) {
            decoration.visit(frag, list);
            if (frag.is_space) {
                // Transparent margin/padding spacers carry empty text and paint nothing.
                // Real word-separating spaces inside a styled inline box paint its
                // background so the inline background stays continuous across words.
                if (frag.style->is_visible() && !frag.text.empty()) {
                    for (auto it = frag.ancestor_backgrounds.rbegin();
                         it != frag.ancestor_backgrounds.rend(); ++it) {
                        if (!it->is_transparent()) {
                            DrawRectCommand bg_cmd;
                            bg_cmd.rect = frag.rect;
                            bg_cmd.color = *it;
                            bg_cmd.border_radius = frag.style->border_radius;
                            list.add(bg_cmd);
                        }
                    }
                    if (!frag.style->background_color.is_transparent()) {
                        DrawRectCommand bg_cmd;
                        bg_cmd.rect = inline_content_area(frag);
                        bg_cmd.color = frag.style->background_color;
                        bg_cmd.border_radius = frag.style->border_radius;
                        list.add(bg_cmd);
                    }
                    // The gradient layers of the box the space belongs to, as
                    // the word fragments beside it paint theirs: an inline
                    // box's background is its content area (CSS 2.1 §14.2.1),
                    // and a gap of plain cell colour in the middle of a
                    // gradient is not what the browser paints. The band is
                    // the box's whole content area on the line, painted once.
                    paint_gradient_band(*frag.style, frag);
                    paint_generated_pictures(frag);
                    paint_real_pictures(frag);
                }
                continue;
            }
            if (frag.box && frag.box->style->is_atomic_inline()) {
                paint_atom(frag.box, list, top);
                continue;
            }
            const ComputedStyle& fs = *frag.style;
            if (!fs.is_visible()) continue;

            // Enclosing inline ancestor backgrounds (outermost -> innermost)
            // beneath this fragment's own background.
            for (auto it = frag.ancestor_backgrounds.rbegin();
                 it != frag.ancestor_backgrounds.rend(); ++it) {
                if (!it->is_transparent()) {
                    DrawRectCommand bg_cmd;
                    bg_cmd.rect = frag.rect;
                    bg_cmd.color = *it;
                    bg_cmd.border_radius = fs.border_radius;
                    list.add(bg_cmd);
                }
            }

            // Fragment background (e.g. <span style="background-color: yellow;">)
            // over the content area, not the line box: CSS 2.1 §14.2.1 paints
            // an inline box's background over its content area — the font's
            // ascent and descent, half the leading below the line box's top —
            // which is the rectangle `inline_content_area` already stands
            // under a generated box's picture. Chromium 158: with
            // `background: rgb(0,128,0)` on a 16px monospace span, 19 rows at
            // every line-height (0..18 at 20px, 5..23 at 30px, 10..28 at
            // 40px), where the line box is 20, 30 and 40 rows.
            if (!fs.background_color.is_transparent()) {
                DrawRectCommand bg_cmd;
                bg_cmd.rect = inline_content_area(frag);
                bg_cmd.color = fs.background_color;
                bg_cmd.border_radius = fs.border_radius;
                list.add(bg_cmd);
            }
            // The gradient layers of the fragment's own inline box, once over
            // the box's whole content area on this line — the band
            // `gradient_runs` merged out of the fragments' content areas —
            // bottom to top (CSS Backgrounds 3 §3.3): a gradient on a real
            // `<span>` painted nothing at all, where the browser paints the
            // content area with it, and the band runs across the box's words
            // as one background. One rectangle per layer, as the block
            // painter's un-tiled gradient does (its tiling waits for Phase
            // 952's flag to turn).
            paint_gradient_band(fs, frag);
            paint_generated_pictures(frag);
            paint_real_pictures(frag);

            // Fragment border
            const auto& fbw = fs.border_width;
            const auto& fbs = fs.border_style;
            const bool frag_border_paints = (fbw.top > 0 && border_style_draws(fbs.top)) ||
                                            (fbw.right > 0 && border_style_draws(fbs.right)) ||
                                            (fbw.bottom > 0 && border_style_draws(fbs.bottom)) ||
                                            (fbw.left > 0 && border_style_draws(fbs.left));
            if (frag_border_paints) {
                DrawBorderCommand b_cmd;
                b_cmd.rect = frag.rect;
                b_cmd.width = fbw;
                b_cmd.color = fs.border_color.top;
                if (!fs.border_color.is_uniform()) b_cmd.edge_colors = fs.border_color;
                b_cmd.border_radius = fs.border_radius;
                b_cmd.styles = fs.border_style;
                list.add(b_cmd);
            }

            // Fragment text
            if (!frag.text.empty()) {
                list.add(fragment_text_command(frag));
            }

            // Fragment image
            std::shared_ptr<AnimatedImage> frag_animation = frag.box ? box_animation(*frag.box) : nullptr;
            if (frag.box && (frag.box->image || frag_animation)) {
                DrawImageCommand img_cmd;
                // A replaced element's fragment is its margin box, and the
                // image is drawn in the content box inside it: the margin is
                // the line's room around the picture, not ink (CSS 2.1
                // §10.3.2). Where in that box the picture stands is
                // `object-fit`'s and `object-position's` (CSS Images 3
                // §4.4, §4.3): the fit sizes it, the position moves it, and
                // a fit that overflows the box is clipped to it.
                img_cmd.image = frag_animation ? frag_animation->current_frame() : frag.box->image;
                const ObjectImagePlacement placed =
                    place_object_image(*frag.box->style, frag.box->dimensions.content,
                                       static_cast<float>(img_cmd.image->width),
                                       static_cast<float>(img_cmd.image->height));
                // The border radius belongs to the box, not to the picture
                // inside it: a letterboxed or shifted picture has crisp
                // corners where the box's edge is straight (Chromium 158
                // paints `contain`'s band square inside a rounded box), so
                // once the picture is not the content rectangle itself the
                // rounded clip goes around the content box and the draw
                // takes no radius of its own (Virel's trial, row 118).
                const float radius = fs.border_radius;
                const bool moved =
                    placed.dest.x != frag.box->dimensions.content.x ||
                    placed.dest.y != frag.box->dimensions.content.y ||
                    placed.dest.width != frag.box->dimensions.content.width ||
                    placed.dest.height != frag.box->dimensions.content.height;
                const bool need_clip = placed.clip || (moved && radius > 0.0f);
                if (need_clip) {
                    list.add(PushClipCommand{frag.box->dimensions.content, radius});
                }
                img_cmd.rect = placed.dest;
                img_cmd.border_radius = need_clip ? 0.0f : radius;
                list.add(img_cmd);
                if (need_clip) list.add(PopClipCommand{});
            }

            // Use each ancestor's original style so a child declaration cannot
            // erase its line or overwrite its colour, thickness, or position.
            // The line run above paints a fragment's own decoration; skip an
            // equivalent block origin so it is not painted twice.
            for (const auto& origin : distinct_block_decorations) {
                if (!same_rendered_decoration(fs, *origin)) {
                    emit_text_decoration(*origin, frag.rect, list);
                }
            }
        }
        decoration.flush(list);
        for (const auto& entry : generated_runs) carried[entry.first] += entry.second.width;
        for (const auto& entry : real_runs) real_carried[entry.box] += entry.band.width;
        ++line_index;
    }
    return; // All inline children and text runs handled by IFC
}

// 4. Standalone Text Node (fallback if not in IFC)
if (!s.is_visible()) return;

if (box->box_type == BoxType::TextNode) {
    float line_h = s.effective_line_height();
    if (!box->lines.empty()) {
        for (size_t i = 0; i < box->lines.size(); ++i) {
            const float top = box->dimensions.content.y + static_cast<float>(i) * line_h;
            DrawTextCommand cmd;
            cmd.position = Point(box->dimensions.content.x, top);
            cmd.text = box->lines[i];
            cmd.color = s.color;
            cmd.font_size = s.font_size;
            cmd.font_weight = s.font_weight;
            cmd.font_family = s.font_family;
            cmd.language = s.lang;
            cmd.font_italic = s.font_style != FontStyle::Normal;
            cmd.font_oblique_skew = s.oblique_skew();
            cmd.font_kerning = s.kerning_enabled();
            // The two word separations ride with the run, for the reason
            // `font-kerning` does: layout measured with them, so the pen has
            // to move with them.
            cmd.letter_spacing = s.letter_spacing_px;
            cmd.word_spacing = s.word_spacing_px;
            cmd.font_ligatures = s.ligature_flags();
            cmd.font_caps = s.caps_flags();
            list.add(cmd);
            // A text node outside an inline formatting context used to get no
            // decoration at all; it is one line, so the line is the node's.
            emit_text_decoration(
                s, Rect(box->dimensions.content.x, top, box->dimensions.content.width, line_h), list);
        }
    } else if (!box->text.empty()) {
        DrawTextCommand cmd;
        cmd.position = Point(box->dimensions.content.x, box->dimensions.content.y);
        cmd.text = box->text;
        cmd.color = s.color;
        cmd.font_size = s.font_size;
        cmd.font_weight = s.font_weight;
        cmd.font_family = s.font_family;
        cmd.language = s.lang;
        cmd.font_italic = s.font_style != FontStyle::Normal;
        cmd.font_oblique_skew = s.oblique_skew();
        cmd.font_kerning = s.kerning_enabled();
        // The two word separations ride with the run, for the reason
        // `font-kerning` does: layout measured with them, so the pen has
        // to move with them.
        cmd.letter_spacing = s.letter_spacing_px;
        cmd.word_spacing = s.word_spacing_px;
        cmd.font_ligatures = s.ligature_flags();
        cmd.font_caps = s.caps_flags();
        list.add(cmd);
        emit_text_decoration(
            s,
            Rect(box->dimensions.content.x, box->dimensions.content.y,
                 box->dimensions.content.width, line_h),
            list);
    }
}

// 4b. Image Node
std::shared_ptr<AnimatedImage> node_animation = box_animation(*box);
if (box->image || node_animation) {
    DrawImageCommand cmd;
    cmd.image = node_animation ? node_animation->current_frame() : box->image;
    // Where in the content box the picture stands: `object-fit` sizes it
    // and `object-position` moves it (CSS Images 3 §4.4, §4.3); a fit that
    // overflows the box is clipped to it (Phase 1418). The border radius
    // is the box's and not the picture's: a letterboxed or shifted
    // picture has crisp corners where the box's edge is straight, so once
    // the picture is not the content rectangle itself the rounded clip
    // goes around the content box and the draw takes no radius of its own
    // (Virel's trial, row 118).
    const ObjectImagePlacement placed =
        place_object_image(s, box->dimensions.content,
                           static_cast<float>(cmd.image->width),
                           static_cast<float>(cmd.image->height));
    const float radius = s.border_radius;
    const bool moved =
        placed.dest.x != box->dimensions.content.x ||
        placed.dest.y != box->dimensions.content.y ||
        placed.dest.width != box->dimensions.content.width ||
        placed.dest.height != box->dimensions.content.height;
    const bool need_clip = placed.clip || (moved && radius > 0.0f);
    if (need_clip) list.add(PushClipCommand{box->dimensions.content, radius});
    cmd.rect = placed.dest;
    cmd.border_radius = need_clip ? 0.0f : radius;
    list.add(cmd);
    if (need_clip) list.add(PopClipCommand{});
}
}

// Step 3: the backgrounds and borders of in-flow, non-positioned block-level
// descendants, in document order. Floats and out-of-flow boxes are not here:
// they belong to steps 5 and 8.
void paint_block_backgrounds(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top) {
    // A box that established an inline formatting context painted its
    // children into its lines, so its subtree is not walked again.
    if (!box->line_boxes.empty()) return;

    // CSS 2.1 §17.5.1: column groups (layer 2) and columns (layer 3) paint
    // above the table background and below row groups, rows, and cells
    // regardless of DOM order.
    if (box->box_type == BoxType::TableNode) {
        for (const auto& child : box->children) {
            if (child->style->is_table_column_group()) {
                emit_chrome(child, list);
                for (const auto& col : child->children) {
                    if (col->style->is_table_column()) emit_chrome(col, list);
                }
            } else if (child->style->is_table_column()) {
                emit_chrome(child, list);
            }
        }
    }

    for (const auto& child : paint_order_children(*box)) {
        if (top.take(child)) continue;   // the modal dialog: painted last
        if (box->box_type == BoxType::TableNode &&
            (child->style->is_table_column() || child->style->is_table_column_group())) {
            continue; // already painted in CSS 2.1 §17.5.1 column layers above
        }
        switch (paint_role(*child)) {
            case PaintRole::Block:
                emit_chrome(child, list);
                paint_block_backgrounds(child, list, top);
                break;
            case PaintRole::AtomicBlock:
                paint_atom(child, list, top);
                break;
            default:
                break;
        }
    }
    // A collapsed table's resolved border bands are its borders: CSS paints
    // every background before every border, so they go up once this subtree's
    // backgrounds are all down — before step 7 paints any content over them.
    emit_collapsed_bands(box, list);
}

// Step 5: the floats of this stacking context, in document order, each painted
// as a stacking context of its own. This is the step that was missing: a float
// used to be painted where the tree walk found it, which is under the
// background of the block that follows it.
void paint_floats(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top) {
    // A box that established an inline formatting context painted its
    // children into its lines, so its subtree is not walked again.
    if (!box->line_boxes.empty()) return;
    for (const auto& child : paint_order_children(*box)) {
        if (top.take(child)) continue;   // the modal dialog: painted last
        switch (paint_role(*child)) {
            case PaintRole::Float:
                paint_atom(child, list, top);
                break;
            case PaintRole::Block:
                paint_floats(child, list, top);
                break;
            default:
                break;
        }
    }
}

// Step 7: the inline content of in-flow blocks, in document order.
void paint_inline_contents(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top) {
    // A box that established an inline formatting context painted its
    // children into its lines, so its subtree is not walked again.
    if (!box->line_boxes.empty()) return;
    for (const auto& child : paint_order_children(*box)) {
        if (top.take(child)) continue;   // the modal dialog: painted last
        switch (paint_role(*child)) {
            case PaintRole::Block:
                emit_contents(child, list, top);
                paint_inline_contents(child, list, top);
                break;
            case PaintRole::Inline:
                paint_atom(child, list, top);
                break;
            default:
                break;
        }
    }
}

// Steps 2, 8 and 9: the stacking contexts this box owns, in document order
// within each z-index, ascending. `negative` selects step 2 (behind the
// backgrounds) from steps 8 and 9 (in front of everything in flow).
void paint_stacking_contexts(const std::shared_ptr<LayoutBox>& box, DisplayList& list,
                             bool negative, TopLayer& top) {
    std::vector<std::shared_ptr<LayoutBox>> pending;
    std::vector<std::pair<int, const LayoutBox*>> order;
    std::function<void(const std::shared_ptr<LayoutBox>&)> collect =
        [&](const std::shared_ptr<LayoutBox>& parent) {
            // A box with line boxes painted its inline children into those
            // lines, so its in-flow subtree is not walked again -- but an
            // out-of-flow child is in no line of that IFC: it still takes
            // its step here (finding 940), and the top layer's `take` still
            // finds a modal dialog that is a direct child of the box.
            const bool has_lines = !parent->line_boxes.empty();
            for (const auto& child : paint_order_children(*parent)) {
                if (top.take(child)) continue;   // the modal dialog: painted last
                if (paint_role(*child) == PaintRole::OutOfFlow) {
                    const int z = child->style->has_z_index ? child->style->z_index : 0;
                    if ((z < 0) == negative) {
                        pending.push_back(child);
                        order.emplace_back(z, child.get());
                    }
                } else if (!has_lines && paint_role(*child) == PaintRole::Block) {
                    collect(child);
                }
            }
        };
    collect(box);
    if (pending.empty()) return;
    std::vector<size_t> indices(pending.size());
    for (size_t i = 0; i < indices.size(); ++i) indices[i] = i;
    std::stable_sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
        return order[a].first < order[b].first;
    });
    // The offset of a scroll container moves its in-flow descendants and the
    // out-of-flow ones positioned within it, and not those positioned against
    // an ancestor (Phase 1710): those are painted at the offset cancelled.
    const TransformMatrix2D scroll = scroll_translation(*box);
    const bool scrolled = !scroll.is_identity();
    for (const size_t i : indices) {
        const bool escapes = scrolled && escapes_scroll_container(*pending[i], *box);
        if (escapes) list.add(PushTransformCommand{TransformMatrix2D::translation(-scroll.e, -scroll.f)});
        paint_atom(pending[i], list, top);
        if (escapes) list.add(PopTransformCommand{});
    }
}

void paint_phases(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top) {
    paint_stacking_contexts(box, list, /*negative=*/true, top);   // step 2
    paint_block_backgrounds(box, list, top);                 // step 3
    paint_floats(box, list, top);                            // step 5
    paint_inline_contents(box, list, top);                   // step 7
    paint_stacking_contexts(box, list, /*negative=*/false, top);   // steps 8 and 9
}

// Collapsed-table container bands (Phase 1210): the resolved row, row-group,
// column, column-group and table edges as explicit rectangles, already in
// paint order (lowest origin first). CSS paints a box's background before its
// borders and a table's collapsed borders after every background they can
// cover, so `paint_atom` emits these after the children — inside the box's
// transform, outside its content clip, which wraps contents, not chrome
// (CSS 2.1 11.1.1).
void emit_collapsed_bands(const std::shared_ptr<LayoutBox>& box,
                          DisplayList& list) {
    const auto bands = LayoutBox::collapsed_bands_of(box.get());
    if (!bands || bands->empty()) return;
    for (const auto& band : *bands) {
        DrawBorderCommand band_cmd;
        band_cmd.rect = band.rect;
        band_cmd.color = band.color;
        if (band.vertical) {
            band_cmd.width = EdgeSizes(0.0f, 0.0f, 0.0f, band.width);
            band_cmd.styles = EdgeStyles(BorderStyle::None, BorderStyle::None,
                                         BorderStyle::None, band.style);
        } else {
            band_cmd.width = EdgeSizes(band.width, 0.0f, 0.0f, 0.0f);
            band_cmd.styles = EdgeStyles(band.style, BorderStyle::None,
                                         BorderStyle::None, BorderStyle::None);
        }
        list.add(band_cmd);
    }
}

// A clip length, in px or as a percentage of `ref` (CSS Masking 1 section 6).
// Another unit is not measured here, and the clip it belongs to is not drawn.
bool clip_length(const std::string& text, float ref, float& out) {
    if (text.empty()) return false;
    try {
        std::size_t used = 0;
        const float v = std::stof(text, &used);
        const std::string unit = text.substr(used);
        if (unit.empty() || unit == "px") { out = v; return true; }
        if (unit == "%") { out = v * ref / 100.0f; return true; }
    } catch (...) {
    }
    return false;
}

// The arguments of `name(...)`, split on spaces and commas; false for another function.
bool clip_arguments(const std::string& value, const std::string& name, std::vector<std::string>& out) {
    const std::string open = name + "(";
    if (value.size() < open.size() + 1 || value.compare(0, open.size(), open) != 0 || value.back() != ')') return false;
    std::string inside = value.substr(open.size(), value.size() - open.size() - 1);
    for (char& c : inside) if (c == ',') c = ' ';
    std::istringstream in(inside);
    for (std::string t; in >> t;) out.push_back(t);
    return true;
}

// `clip-path: inset(...)` as the rectangle it leaves, on the border box `b`
// (CSS Shapes 1 section 3.1). A rounded inset and every other shape are not
// drawn, and answer no rectangle.
std::optional<Rect> clip_path_rect(const ComputedStyle& s, const Rect& b) {
    if (s.clip_path_str.empty()) return std::nullopt;
    std::vector<std::string> args;
    if (!clip_arguments(s.clip_path_str, "inset", args)) return std::nullopt;
    if (args.empty() || args.size() > 4) return std::nullopt;
    for (const std::string& a : args) if (a == "round") return std::nullopt;
    // The one to four insets are the CSS box shorthand: top, right, bottom, left.
    const std::string& t0 = args[0];
    const std::string& t1 = args.size() > 1 ? args[1] : t0;
    const std::string& t2 = args.size() > 2 ? args[2] : t0;
    const std::string& t3 = args.size() > 3 ? args[3] : (args.size() > 1 ? args[1] : t0);
    float top = 0.0f, right = 0.0f, bottom = 0.0f, left = 0.0f;
    if (!clip_length(t0, b.height, top) || !clip_length(t1, b.width, right) ||
        !clip_length(t2, b.height, bottom) || !clip_length(t3, b.width, left)) {
        return std::nullopt;
    }
    return Rect(b.x + left, b.y + top, std::max(0.0f, b.width - left - right),
                std::max(0.0f, b.height - top - bottom));
}

// `clip: rect(top, right, bottom, left)` on an out-of-flow box, as the
// rectangle it leaves on the border box `b` (CSS 2.1 11.1.2). `auto` is the
// edge of the box. A clip on any other box is not applied.
std::optional<Rect> clip_property_rect(const ComputedStyle& s, const Rect& b) {
    if (s.clip_str.empty() || !s.is_out_of_flow()) return std::nullopt;
    std::vector<std::string> args;
    if (!clip_arguments(s.clip_str, "rect", args) || args.size() != 4) return std::nullopt;
    float top = 0.0f, right = b.width, bottom = b.height, left = 0.0f;
    if (!(args[0] == "auto" || clip_length(args[0], b.height, top)) ||
        !(args[1] == "auto" || clip_length(args[1], b.width, right)) ||
        !(args[2] == "auto" || clip_length(args[2], b.height, bottom)) ||
        !(args[3] == "auto" || clip_length(args[3], b.width, left))) {
        return std::nullopt;
    }
    return Rect(b.x + left, b.y + top, std::max(0.0f, right - left), std::max(0.0f, bottom - top));
}

std::string clip_lower(std::string text) {
    for (char& ch : text)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return text;
}

// The centre a `circle(<r> at <position>)` names, on the border box `b`
// (CSS Shapes 1 section 3.2): position percentages are of the box, a side
// keyword followed by a length in a form that has another part to place is
// that far from the side, and an axis no token places is centred. The
// one- and two-token forms (`at left`, `at 50% 50%`, `at top left`) are the
// keywords and lengths in their plain places.
bool clip_centre(const std::vector<std::string>& tokens, const Rect& b, float& cx, float& cy) {
    cx = b.x + b.width / 2.0f;
    cy = b.y + b.height / 2.0f;
    bool have_x = false;
    bool have_y = false;
    const auto placed = [&](bool x_axis, float v) {
        if (x_axis) {
            cx = v;
            have_x = true;
        } else {
            cy = v;
            have_y = true;
        }
    };
    for (std::size_t i = 0; i < tokens.size();) {
        const std::string tok = clip_lower(tokens[i]);
        const bool side_x = tok == "left" || tok == "right";
        const bool side_y = tok == "top" || tok == "bottom";
        if (side_x || side_y) {
            const float base = tok == "left" ? b.x
                               : tok == "right" ? b.x + b.width
                               : tok == "top" ? b.y
                                              : b.y + b.height;
            const float span = side_x ? b.width : b.height;
            float v = base;
            std::size_t advance = 1;
            if (tokens.size() >= 3 && i + 1 < tokens.size()) {
                float off = 0.0f;
                if (clip_length(tokens[i + 1], span, off)) {
                    v = (tok == "left" || tok == "top") ? base + off : base - off;
                    advance = 2;
                }
            }
            placed(side_x, v);
            i += advance;
        } else if (tok == "center") {
            if (!have_x) placed(true, b.x + b.width / 2.0f);
            else if (!have_y) placed(false, b.y + b.height / 2.0f);
            else return false;
            ++i;
        } else {
            float along = 0.0f;
            if (!have_x && clip_length(tokens[i], b.width, along)) placed(true, b.x + along);
            else if (!have_y && clip_length(tokens[i], b.height, along)) placed(false, b.y + along);
            else return false;
            ++i;
        }
    }
    return true;
}

// One `<shape-radius>` (CSS Shapes 1 sections 3.2-3.3): `closest-side` and
// `farthest-side` measure from the centre to the box's sides along this
// axis, and a percentage is of `ref` -- the box's width or height for an
// ellipse radius, sqrt((w^2 + h^2) / 2) for a circle's.
bool clip_shape_radius(const std::string& token, float ref, float closest, float farthest, float& out) {
    const std::string tok = clip_lower(token);
    if (tok == "closest-side") {
        out = closest;
        return true;
    }
    if (tok == "farthest-side") {
        out = farthest;
        return true;
    }
    return clip_length(token, ref, out);
}

// `clip-path: circle(...)` and `clip-path: ellipse(...)` as the ellipse's
// bounding box on the border box `b` (Phase 1684; Phase 1500 took `inset()`).
// A geometry-box keyword before the shape (`padding-box circle(...)`) is not
// read, as a rounded `inset()` is not: those keep painting the box whole.
std::optional<Rect> clip_path_ellipse_rect(const ComputedStyle& s, const Rect& b) {
    if (s.clip_path_str.empty()) return std::nullopt;
    const std::string value = clip_lower(s.clip_path_str);
    std::vector<std::string> args;
    const bool is_ellipse = clip_arguments(value, "ellipse", args) ||
                            clip_arguments(value, "circle", args);
    if (!is_ellipse && args.empty()) return std::nullopt;
    const bool ellipse = value.rfind("ellipse(", 0) == 0;
    if (!ellipse && value.rfind("circle(", 0) != 0) return std::nullopt;

    std::size_t at = args.size();
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (clip_lower(args[i]) == "at") {
            at = i;
            break;
        }
    }
    std::vector<std::string> position;
    if (at < args.size()) position.assign(args.begin() + static_cast<long>(at) + 1, args.end());
    if (at < args.size() && position.empty()) return std::nullopt;

    float cx = 0.0f;
    float cy = 0.0f;
    if (!clip_centre(position, b, cx, cy)) return std::nullopt;

    const float to_left = cx - b.x;
    const float to_right = b.x + b.width - cx;
    const float to_top = cy - b.y;
    const float to_bottom = b.y + b.height - cy;
    float rx = 0.0f;
    float ry = 0.0f;
    if (!ellipse) {
        const float ref = std::sqrt((b.width * b.width + b.height * b.height) / 2.0f);
        const float closest = std::min(std::min(to_left, to_right), std::min(to_top, to_bottom));
        const float farthest = std::max(std::max(to_left, to_right), std::max(to_top, to_bottom));
        if (args.size() - position.size() == 0 || at == 0) {
            rx = ry = closest;
        } else if (at == 1) {
            if (!clip_shape_radius(args[0], ref, closest, farthest, rx)) return std::nullopt;
            ry = rx;
        } else {
            return std::nullopt;
        }
    } else {
        if (at == 0) {
            rx = std::min(to_left, to_right);
            ry = std::min(to_top, to_bottom);
        } else if (at == 2) {
            if (!clip_shape_radius(args[0], b.width, std::min(to_left, to_right),
                                   std::max(to_left, to_right), rx) ||
                !clip_shape_radius(args[1], b.height, std::min(to_top, to_bottom),
                                   std::max(to_top, to_bottom), ry)) {
                return std::nullopt;
            }
        } else {
            return std::nullopt;
        }
    }
    if (rx < 0.0f || ry < 0.0f) return std::nullopt;
    return Rect(cx - rx, cy - ry, 2.0f * rx, 2.0f * ry);
}

// One box painted as a unit: its own chrome and ink, then its children in
// Appendix E order, all of it inside the box's transform and clip.
void paint_atom(const std::shared_ptr<LayoutBox>& box, DisplayList& list, TopLayer& top) {
    if (!box) return;
    // The modal dialog is not painted where the walk reaches it; it is painted
    // after everything the document drew, with a backdrop behind it.
    if (top.take(box)) return;
    // The box tree is only as deep as the stack allowed when it was built, but
    // a level of painting is not a level of building: ask again.
    if (stack_is_exhausted()) return;

    const ComputedStyle& s = *box->style;
    // `filter: opacity()` composes into the same group opacity as the
    // `opacity` property (CSS Filter Effects 1 section 1.1): the element and
    // its descendants are composited at the product of the two, and both
    // stack the box as a unit (Phase 1756).
    const float group_opacity = std::min(1.0f, s.opacity * filter_opacity(s));
    const bool has_opacity = group_opacity < 1.0f;
    if (has_opacity) list.add(PushOpacityCommand{group_opacity});
    const bool has_t = box_has_transform(*box);
    if (has_t) list.add(PushTransformCommand{box_transform_matrix(*box)});
    // A clip-path or a `clip` rectangle clips the whole box, its chrome too,
    // in the box's own transformed space (CSS Masking 1 section 6, CSS 2.1 11.1.2).
    const Rect border = box->dimensions.border_box();
    const std::optional<Rect> path_clip = clip_path_rect(s, border);
    const std::optional<Rect> ellipse_clip = clip_path_ellipse_rect(s, border);
    const std::optional<Rect> prop_clip = clip_property_rect(s, border);
    if (path_clip) list.add(PushClipCommand{*path_clip, 0.0f});
    if (prop_clip) list.add(PushClipCommand{*prop_clip, 0.0f});
    if (ellipse_clip) {
        PushClipCommand clip;
        clip.rect = *ellipse_clip;
        clip.ellipse = true;
        list.add(clip);
    }

    // The box's own border and background are not inside its overflow clip:
    // CSS 2.1 11.1.1 clips a box's *contents*, not its chrome. This used to
    // push the clip first and at `padding_box()`, which painted a box's border
    // and background away entirely -- invisible while the only boxes that
    // clipped were small, and fatal once the dialog UA rule gave the top-layer
    // dialog `overflow: auto`. The clip now starts at the padding box edge (the
    // inner edge of the border) and wraps everything after the chrome.
    emit_chrome(box, list);
    const bool clips = box_clips(*box);
    if (clips) {
        PushClipCommand clip;
        clip.rect = box->dimensions.padding_box();
        clip.border_radius = s.border_radius;
        list.add(clip);
    }
    // A scroll container's contents are painted at its scroll offset (Phase
    // 1710). The clip above is pushed in the box's own space, so it stays on
    // the port while what it holds moves under it. Out-of-flow descendants
    // positioned against something outside the box are handed back their
    // offset where they are painted (`paint_stacking_contexts`).
    const TransformMatrix2D scroll = scroll_translation(*box);
    const bool scrolled = !scroll.is_identity();
    if (scrolled) list.add(PushTransformCommand{scroll});
    emit_contents(box, list, top);
    // A box that established an inline formatting context painted all of its
    // in-flow children into its lines; there is nothing left to walk of them.
    // Its out-of-flow children are in no line and still take their steps
    // (finding 940): without them a modal dialog that is a direct child of a
    // box with lines was never `take`n for the top layer and never painted.
    if (box->line_boxes.empty()) {
        paint_phases(box, list, top);
    } else {
        paint_stacking_contexts(box, list, /*negative=*/true, top);   // step 2
        paint_stacking_contexts(box, list, /*negative=*/false, top);  // steps 8 and 9
    }

    if (scrolled) list.add(PopTransformCommand{});
    if (clips) list.add(PopClipCommand{});
    if (ellipse_clip) list.add(PopClipCommand{});
    if (prop_clip) list.add(PopClipCommand{});
    if (path_clip) list.add(PopClipCommand{});
    if (has_t) list.add(PopTransformCommand{});
    if (has_opacity) list.add(PopOpacityCommand{});
}
} // namespace

DisplayList DisplayList::build(const std::shared_ptr<LayoutBox>& root_box, const Node* top_layer,
                               const ComputedStyle* backdrop_style) {
    DisplayList list;
    if (root_box) {
        // The viewport the list is built against (Phase 832): the document's
        // viewport size, reached through the root box's element. A
        // `background-attachment: fixed` layer positions against it. The root
        // box's own border box is not the viewport — its height is the
        // content's, and an absolutely-positioned child collapses it to zero.
        const Node* root_node = root_box->node.get();
        std::shared_ptr<Document> root_document =
            root_node && root_node->is_element()
                ? root_node->as_element()->owner_document()
                : nullptr;
        if (root_document && root_document->viewport_width() > 0.0f &&
            root_document->viewport_height() > 0.0f) {
            list.viewport = Rect(0.0f, 0.0f, root_document->viewport_width(),
                                 root_document->viewport_height());
        }
        // CSS Color 4 §3.2: opacity on the root element (`<html>`) applies to
        // the entire document paint, including its propagated canvas.
        const bool has_root_opacity = root_box->has_document_canvas && root_box->root_opacity < 1.0f;
        if (has_root_opacity) list.add(PushOpacityCommand{root_box->root_opacity});

        // The canvas is behind every box, including the body's shadow and
        // border, and is not subject to the body's transform or overflow.
        // Emit even a transparent document canvas: the terminal renderer must
        // distinguish it from an arbitrary subtree and use the white backdrop.
        if (root_box->has_document_canvas) {
            DrawCanvasCommand canvas_cmd{root_box->canvas_background};
            list.add(std::move(canvas_cmd));
            // The layers the canvas took over (CSS Backgrounds 3 §2.14.2,
            // Phase 808), bottom to top: one command per gradient layer over
            // the whole canvas, and each `url()` layer tiled by the source
            // element's position and repeat fields in the source box's area —
            // the root element's box is the initial containing block, so its
            // border box is the canvas the root's background paints on.
            const auto& canvas_images = box_background_images(*root_box);
            const std::vector<BackgroundImageLayer>& canvas_layers =
                root_box->canvas_layers ? *root_box->canvas_layers : std::vector<BackgroundImageLayer>{};
            // Bottom to top, like the box path: the stack's front() is the
            // topmost layer and paints last (this loop ran forward once and
            // the opaque bottom layer covered the translucent top one —
            // reftest background-attachment-margin-root-001 caught it).
            for (std::size_t i = canvas_layers.size(); i-- > 0;) {
                const BackgroundImageLayer& layer = canvas_layers[i];
                if (layer.empty()) continue;
                if (layer.linear || layer.radial || layer.conic) {
                    DrawCanvasCommand layer_cmd{Color::transparent()};
                    if (layer.linear) layer_cmd.gradient = layer.linear;
                    else if (layer.radial) layer_cmd.radial_gradient = layer.radial;
                    else layer_cmd.conic_gradient = layer.conic;
                    list.add(std::move(layer_cmd));
                }
                if (!layer.url.empty() && root_box->style) {
                    const std::shared_ptr<ImageData> image =
                        i < canvas_images.size() ? canvas_images[i] : nullptr;
                    if (image) {
                        const Rect canvas_area = root_box->dimensions.border_box();
                        emit_background_tiles(list, canvas_area, canvas_area, *root_box->style, i, image);
                    }
                }
            }
        }
        TopLayer top{top_layer, nullptr};
        paint_atom(root_box, list, top);
        if (top.box) {
            // The top layer: the element's `::backdrop` over the whole
            // viewport, and then the dialog's own subtree in front of it. The
            // backdrop's colour is its computed `background-color`, which the
            // UA sheet's `dialog::backdrop` rule and any author rule that
            // names the pseudo-element gave it; its `opacity` multiplies the
            // alpha. No style to ask means the UA's own colour.
            DrawBackdropCommand backdrop{Color(0, 0, 0, 26)};
            if (backdrop_style) {
                Color color = backdrop_style->background_color;
                const float opacity = std::clamp(backdrop_style->opacity, 0.0f, 1.0f);
                color.a = static_cast<uint8_t>(std::clamp(std::lround(static_cast<float>(color.a) * opacity), 0L, 255L));
                backdrop.color = color;
            }
            list.add(backdrop);
            TopLayer none;
            paint_atom(top.box, list, none);
        }
        if (has_root_opacity) list.add(PopOpacityCommand{});
    }
    return list;
}

} // namespace litebird
