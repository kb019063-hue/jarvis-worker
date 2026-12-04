// Phase 766, finding 766: bitmap images were nearest only. The bitmap
// renderer sampled one texel per device pixel via integer division, so a 2x2
// scaled to 4x4 came out in 2x2 blocks and a 4x4 to 2x2 aliased; rotation was
// ignored beyond its bbox. The renderer now bilinearly samples at the inverse-
// mapped device pixel centre, so 1:1 is exact and scaled draws blend, and the
// transform is honoured.
#include "litebird/render/BitmapRenderer.hpp"
#include "litebird/render/PaintCommand.hpp"
#include "litebird/layout/LayoutBox.hpp"
#include "litebird/dom/Document.hpp"

using namespace litebird;

static std::shared_ptr<ImageData> make_checker_2x2() {
    auto img = std::make_shared<ImageData>();
    img->width = 2;
    img->height = 2;
    img->pixels.resize(4);
    img->pixels[0] = Color(255, 0, 0, 255).to_argb();   // top-left red
    img->pixels[1] = Color(0, 255, 0, 255).to_argb();   // top-right green
    img->pixels[2] = Color(0, 0, 255, 255).to_argb();   // bottom-left blue
    img->pixels[3] = Color(255, 255, 0, 255).to_argb(); // bottom-right yellow
    return img;
}

static std::shared_ptr<ImageData> make_solid(int w, int h, Color c) {
    auto img = std::make_shared<ImageData>();
    img->width = w;
    img->height = h;
    img->pixels.assign(static_cast<size_t>(w * h), c.to_argb());
    return img;
}

static Color pixel_at(const BitmapRenderer& r, int x, int y) {
    return r.get_pixel(x, y);
}

TEST(bitmap_images_are_resampled_bilinearly) {
    // 1. 1:1 draw is exact: each texel reproduces at its device pixel.
    {
        BitmapRenderer r(8, 8);
        r.clear(Color::white());
        DisplayList list;
        auto img = make_checker_2x2();
        // Draw image at (1,1) size 2x2 -> device pixels (1,1)=red, (2,1)=green, etc.
        list.add(DrawImageCommand(Rect(1.0f, 1.0f, 2.0f, 2.0f), img));
        r.render(list);
        // Expect exact texels
        Color p00 = pixel_at(r, 1, 1);
        Color p10 = pixel_at(r, 2, 1);
        Color p01 = pixel_at(r, 1, 2);
        Color p11 = pixel_at(r, 2, 2);
        assert(p00.r == 255 && p00.g == 0 && p00.b == 0);
        assert(p10.r == 0 && p10.g == 255 && p10.b == 0);
        assert(p01.r == 0 && p01.g == 0 && p01.b == 255);
        assert(p11.r == 255 && p11.g == 255 && p11.b == 0);
    }

    // 2. Scaled 2x2 -> 4x4 at (0,0) is bilinear, not nearest blocks.
    //    Centre of the 4x4 should be a blend of the four colours, not one of them.
    {
        BitmapRenderer r(6, 6);
        r.clear(Color::white());
        DisplayList list;
        auto img = make_checker_2x2();
        list.add(DrawImageCommand(Rect(0.0f, 0.0f, 4.0f, 4.0f), img));
        r.render(list);
        // Device pixel (1,1) maps to source (0.5+? let's compute expectation)
        // With bilinear, the interior pixels are blends, not pure primary colours.
        // Nearest would give blocks: (0,0)=red, (1,0)=red, (2,0)=green, etc.
        // Check that (1,1) is not pure red and not pure green: it must be blended.
        Color c11 = pixel_at(r, 1, 1);
        // Nearest would be red (255,0,0). Bilinear at that position blends red with neighbours.
        // So it must not be exactly any source texel.
        bool is_pure_red = (c11.r == 255 && c11.g == 0 && c11.b == 0);
        bool is_pure_green = (c11.r == 0 && c11.g == 255 && c11.b == 0);
        bool is_pure_blue = (c11.r == 0 && c11.g == 0 && c11.b == 255);
        bool is_pure_yellow = (c11.r == 255 && c11.g == 255 && c11.b == 0);
        bool is_white = (c11.r == 255 && c11.g == 255 && c11.b == 255);
        assert(!is_pure_red && !is_pure_green && !is_pure_blue && !is_pure_yellow && !is_white);
        // The centre pixel (1,1) and (2,2) should differ from nearest edge blocks.
        // Also check (0,0) nearest to red but blended due to clamping: should have high red but not pure? At
        // corner the sample is near edge, still red-dominated but not necessarily pure due to 0.25 offset.
        // Instead, assert that opposite corners differ from each other and centre is mixed.
        Color c00 = pixel_at(r, 0, 0);
        Color c33 = pixel_at(r, 3, 3);
        // Corners should be dominated by their source but still near pure.
        assert(c00.r > 180); // red corner high red
        assert(c33.r > 180 && c33.g > 180); // yellow corner high red+green
        // Centre pixel (1,1) vs (2,2) should both be blended but different.
        Color c22 = pixel_at(r, 2, 2);
        assert(c11.r != c22.r || c11.g != c22.g || c11.b != c22.b);
        // Rough check: centre average should be around greyish (roughly 128)
        // (1,1) maps to src 0.375,0.375 => blend red(255,0,0) and neighbours => ~ 160,64,64? Just ensure not block.
        assert(c11.r > 80 && c11.r < 220);
    }

    // 3. Downscale 4x4 checker -> 2x2 still shows blended colours (bilinear), not aliased single cells.
    {
        auto src = std::make_shared<ImageData>();
        src->width = 4;
        src->height = 4;
        src->pixels.resize(16);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) {
                bool white = ((x + y) % 2 == 0);
                src->pixels[static_cast<size_t>(y * 4 + x)] = white ? Color(255, 255, 255, 255).to_argb()
                                                                    : Color(0, 0, 0, 255).to_argb();
            }
        BitmapRenderer r(4, 4);
        r.clear(Color::white());
        DisplayList list;
        list.add(DrawImageCommand(Rect(0.0f, 0.0f, 2.0f, 2.0f), src));
        r.render(list);
        Color d00 = pixel_at(r, 0, 0);
        // A pure nearest downscale would pick one checker cell (pure white or black).
        // Bilinear of 4 checker cells covering one device pixel should grey.
        assert(d00.r > 80 && d00.r < 180);
        assert(d00.g > 80 && d00.g < 180);
        assert(d00.b > 80 && d00.b < 180);
    }

    // 4. Transform: translate by (2,0) moves the image.
    {
        BitmapRenderer r(8, 4);
        r.clear(Color::white());
        DisplayList list;
        list.add(PushTransformCommand(TransformMatrix2D::translation(2.0f, 0.0f)));
        auto img = make_solid(2, 2, Color(255, 0, 0, 255));
        list.add(DrawImageCommand(Rect(0.0f, 0.0f, 2.0f, 2.0f), img));
        list.add(PopTransformCommand{});
        r.render(list);
        Color at_origin = pixel_at(r, 0, 0);
        Color at_translated = pixel_at(r, 2, 0);
        assert(at_origin.r == 255 && at_origin.g == 255 && at_origin.b == 255); // still white
        assert(at_translated.r == 255 && at_translated.g == 0 && at_translated.b == 0); // red moved
    }

    // 5. Border radius clips the image (existing behaviour preserved).
    {
        BitmapRenderer r(6, 6);
        r.clear(Color::white());
        DisplayList list;
        auto img = make_solid(4, 4, Color(0, 0, 255, 255));
        list.add(DrawImageCommand(Rect(1.0f, 1.0f, 4.0f, 4.0f), img, 2.0f));
        r.render(list);
        // Corner outside rounded rect should stay white.
        Color corner = pixel_at(r, 1, 1);
        Color centre = pixel_at(r, 3, 3);
        // centre must be blue, corner may be white due to clipping.
        assert(centre.b == 255);
        // If clipping is broken, corner would be blue too; we allow near-white but not blue.
        bool corner_is_blue = (corner.r == 0 && corner.g == 0 && corner.b == 255);
        // With radius 2, the 0.5px AA may give partially blue, but not full blue.
        assert(!corner_is_blue);
    }
}
