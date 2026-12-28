#pragma once

#include "litebird/render/ImageDecoder.hpp"
#include "litebird/render/Path2D.hpp"
#include "litebird/dom/Element.hpp"
#include <memory>
#include <string_view>

namespace litebird {

/// The box one SVG element draws, in its own user space.
///
/// `SVGGraphicsElement.getBBox()` (SVG 2 §8.10) is the box of the geometry an
/// element renders, with the element's own `transform` excluded and its
/// children's transforms included. That is not a layout box: an SVG element
/// has none. This is answered from the renderer's own geometry code, so the
/// box `getBBox()` reports and the box the painter draws cannot disagree.
///
/// `element` is a graphics element. A shape answers its own box; a container
/// the union of its children's, each mapped through that child's transform.
/// Anything that draws nothing where it stands (`defs`, `symbol`, `mask`,
/// `clipPath`, a gradient element, `title`, `desc`, `metadata`, `style`,
/// `script`) contributes nothing from inside a box walk either.
struct SvgUserBBox {
    float x{0.0f};
    float y{0.0f};
    float width{0.0f};
    float height{0.0f};
    /// False when the element draws nothing at all: an empty path, a zero
    /// `width`, a container with no drawn descendant. A box that is invalid is
    /// reported as all zeroes, which is what a browser answers.
    bool valid{false};
};

SvgUserBBox svg_element_bbox(const std::shared_ptr<Element>& element);
/// The box `getBoundingClientRect()` answers for SVG geometry: the axis-
/// aligned box of what the element draws, mapped to the page through the
/// root `<svg>`'s place on it (scroll not yet taken off). False when the
/// element draws nothing, has no viewport to be drawn in, or is the
/// outermost `<svg>` itself, whose box is its layout box.
struct SvgScreenBBox {
    float x{0.0f};
    float y{0.0f};
    float width{0.0f};
    float height{0.0f};
};
bool svg_element_screen_bbox(const std::shared_ptr<Element>& element, SvgScreenBBox& out);
/// SVG 2 §5.13.4's `getCTM()`: the matrix from the element's own user space to
/// its nearest `<svg>` ancestor's viewport coordinate system. The element's own
/// `transform` is excluded and every ancestor's is included, which is the
/// composition the painter walks, so a page that asks and the painter that
/// draws read one matrix.
///
/// `getScreenCTM()` adds the viewport's own position on the canvas, which this
/// holds as nothing: a page's client coordinates begin at the `<svg>` box, and
/// where that box sits is a question this engine has no layout answer to for an
/// element inside it. The gap is recorded rather than guessed at.
struct SvgCtm {
    float a{1.0f}, b{0.0f}, c{0.0f}, d{1.0f}, e{0.0f}, f{0.0f};
    /// The same mapping with every viewport on the way folded in rather than
    /// stopping at the nearest one: what `getScreenCTM()` places the root's
    /// box on top of, where `a`..`f` answer `getCTM()` (SVG 2 §8.2).
    float full_a{1.0f}, full_b{0.0f}, full_c{0.0f}, full_d{1.0f}, full_e{0.0f}, full_f{0.0f};
    /// False when the element is not inside an `<svg>` at all.
    bool valid{false};
    float viewport_width{0.0f};
    float viewport_height{0.0f};
    /// The `<svg>` whose coordinate system this is. `getScreenCTM()` offsets by
    /// that element's position on the page; an element inside an SVG has no
    /// layout box of its own for the offset to come from, but the root does.
    std::shared_ptr<Element> viewport_root;
};

SvgCtm svg_element_ctm(const std::shared_ptr<Element>& element);


class SvgRenderer {
public:
    static std::shared_ptr<ImageData> render(
        const std::shared_ptr<Element>& svg_element,
        float target_width = -1.0f,
        float target_height = -1.0f
    );
};

/// §4.12.5.1.7: SVG path data parsed into a `Path2D`, through the same walk of the
/// same grammar an SVG `d` attribute takes. Answers an empty path for empty data
/// (valid in SVG) and never null.
std::shared_ptr<Path2D> parse_svg_path_data(std::string_view d);

}  // namespace litebird
