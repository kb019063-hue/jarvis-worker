#pragma once

#include "litebird/render/PaintCommand.hpp"
#include <string>
#include <vector>

namespace litebird {

class BitmapRenderer {
public:
    BitmapRenderer(int width = 800, int height = 600);

    void clear(Color color);
    void render(const DisplayList& display_list);
    bool save_bmp(const std::string& filepath) const;
    Color get_pixel(int x, int y) const {
        if (x < 0 || x >= m_width || y < 0 || y >= m_height) return Color::transparent();
        return m_pixels[y * m_width + x];
    }

private:
    void execute_command(const PaintCommand& cmd);
    void set_pixel(int x, int y, Color color);
    /// How much of the device pixel survives every active overflow clip: 1
    /// when all of it does, 0 when none does, and a fraction on the curve of a
    /// rounded clip. Returns false and leaves `coverage` at 0 when the pixel
    /// is outside.
    bool clip_coverage(int x, int y, float& coverage) const;
    void fill_rect(int rx, int ry, int rw, int rh, Color color);
    void draw_char(int x, int y, char c, Color color, int scale = 2);

    TransformMatrix2D current_transform() const {
        return m_transform_stack.empty() ? TransformMatrix2D::identity() : m_transform_stack.back();
    }

    /// One overflow clip: the box that was clipped and, when it had one, the
    /// corner radius it was clipped to. The radius is not part of `Rect`, and a
    /// clip of a 40x40 box with `border-radius: 16px` is not a rectangle.
    struct ClipRegion {
        Rect rect;
        float radius = 0.0f;
        /// The ellipse inscribed in `rect` (Phase 1684), not the rectangle:
        /// `clip-path: circle()` and `ellipse()` reach the renderer this way.
        bool ellipse = false;
    };

    /// The band a `DrawBorderCommand` is painting, shaped by its corner
    /// radius: inside the outer rounded box and outside the inner one, which
    /// is the border box inset by the edge widths and rounded by the inner
    /// curve. While it is active every pixel the band painters set is trimmed
    /// to it, so `dotted`, `double` and the rest keep their own shape inside
    /// the curve instead of each needing a curved version. `active` is false
    /// for a square box, where the mask costs nothing.
    struct RingMask {
        bool active{false};
        float x{0.0f};
        float y{0.0f};
        float w{0.0f};
        float h{0.0f};
        float r_out{0.0f};
        /// The inner curve's box and radius: the border box inset by the edge
        /// widths, `0` wide or `0` tall when the edges meet in the middle.
        float ix{0.0f};
        float iy{0.0f};
        float iw{0.0f};
        float ih{0.0f};
        float r_in{0.0f};
    };

    struct OpacityLayer {
        std::vector<Color> saved_pixels;
        float opacity{1.0f};
        bool skipped{false};
    };

    /// A `background-clip: text` group (Phase 849): the commands until the
    /// matching pop rasterize into `saved_pixels`' place, which is composited
    /// through the glyph coverage of `runs`.
    struct TextClipLayer {
        std::vector<DrawTextCommand> runs;
        std::vector<Color> saved_pixels;
        bool skipped{false};
    };

    int m_width;
    int m_height;
    std::vector<Color> m_pixels;
    std::vector<TransformMatrix2D> m_transform_stack;
    std::vector<ClipRegion> m_clip_stack;
    RingMask m_ring_mask;
    std::vector<OpacityLayer> m_opacity_stack;
    std::vector<TextClipLayer> m_textclip_stack;
    int m_skip_depth{0};
};

} // namespace litebird
