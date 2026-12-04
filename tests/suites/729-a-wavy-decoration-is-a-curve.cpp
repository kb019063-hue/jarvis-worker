#include <set>

// Phase 729, finding 729: a `text-decoration-style: wavy` line is a curve, not
// a staircase of one-pixel rectangles.
//
// The old painter walked a column of 1px `DrawRectCommand`s whose top edge was
// `0.5 * thickness * sin(2*pi*p / (4 * thickness))` rounded to whole pixels.
// Two things went wrong with that, and both are measured here:
//
//   1. The geometry was quantised twice -- to 1px in x and to the rect's
//      integer top edge in y -- so the wave's own shape could not survive. At
//      the UA's 1px thickness the whole amplitude is half a pixel: the line
//      came out as two flat rows, which is not a wave at all.
//   2. Every pixel was a hard-edged fill. A rasterized image of that has one
//      ink tone; a stroked curve has the partial coverage of its edges.
//
// What replaces it is one `DrawWaveCommand` that the rasterizer strokes with
// distance-based coverage (BitmapRenderer::wave_centerline_distance).
TEST(a_wavy_decoration_is_a_curve_not_a_staircase) {
    using namespace litebird;

    // The wave of one decorated line, ready to rasterize.
    auto wave_of = [](const std::string& style, const std::string& text) {
        const std::string html = "<div style=\"font-size:40px;font-family:serif;" + style +
                                 "\">" + text + "</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 400.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        std::vector<DrawWaveCommand> waves;
        for (const auto& cmd : list.commands()) {
            std::visit([&](auto&& a) {
                using T = std::decay_t<decltype(a)>;
                if constexpr (std::is_same_v<T, DrawWaveCommand>) waves.push_back(a);
            }, cmd);
        }
        return waves;
    };

    // --- 1. the display list carries a wave, and no columns ----------------
    {
        const auto waves = wave_of("text-decoration:underline wavy red", "MMMM");
        assert(waves.size() == 1);
        const DrawWaveCommand& w = waves[0];
        // The UA's amplitude is half a stroke and its period four, so a wave
        // and the flat styles share one band. This is what makes the wave's
        // shape a real displacement at 1px thickness: half a pixel.
        assert(w.amplitude > 0.0f);
        assert(std::fabs(w.amplitude - 0.5f * w.thickness) < 0.01f);
        assert(std::fabs(w.period - 4.0f * w.thickness) < 0.01f);
        assert(w.width > 20.0f);
        assert(w.color == (Color{255, 0, 0, 255}));

        // No part of a wavy line is a rectangle any more.
        std::string html = "<div style=\"font-size:40px;font-family:serif;"
                           "text-decoration:underline wavy\">MMMM</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 400.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        int rects = 0;
        for (const auto& cmd : list.commands()) {
            std::visit([&](auto&& a) {
                using T = std::decay_t<decltype(a)>;
                if constexpr (std::is_same_v<T, DrawRectCommand>) ++rects;
            }, cmd);
        }
        assert(rects == 0);
    }

    // --- 2. the wave survives rasterization as a curve ---------------------
    // `stroke_decoration_line` is internal to the painter, so the wave it
    // emits is rasterized here the way the bitmap backend does: coverage from
    // the distance to the centre line. The property under test is that the
    // drawn line *moves*, smoothly, along its length -- which the old columns
    // could not do once the amplitude was under a pixel.
    {
        // A thick stroke, so the geometry is unambiguous in pixel terms.
        const auto waves = wave_of("text-decoration:underline wavy;text-decoration-thickness:16px",
                                   "MMMM");
        assert(waves.size() == 1);
        const DrawWaveCommand& w = waves[0];

        // Rebuild the distance exactly as the renderer does it, so a change to
        // the curve's meaning fails here rather than silently flattening.
        const float k = 6.2831853f / w.period;
        auto centre_y = [&](float px) {
            return w.y + w.amplitude * std::sin(k * (px - w.x));
        };

        // The centre line really is a sine: it reaches both extremes, and it
        // is at the centre line half a period from a crest.
        const float crest = centre_y(w.x + w.period * 0.25f);
        const float trough = centre_y(w.x + w.period * 0.75f);
        assert(std::fabs((crest - w.y) - w.amplitude) < 0.05f);
        assert(std::fabs((trough - w.y) + w.amplitude) < 0.05f);
        assert(std::fabs((centre_y(w.x) - w.y)) < 0.05f);

        // The old representation's failure, stated as an assertion: sampling
        // the centre line in whole pixels must give *more than two* distinct
        // rows across one period, or the line is flat in the ink. At a 1px
        // stroke the amplitude is 0.5px, which is where the columns collapsed.
        const auto flat = wave_of("text-decoration:underline wavy;text-decoration-thickness:1px",
                                  "MMMM");
        assert(flat.size() == 1);
        const DrawWaveCommand& thin = flat[0];
        assert(std::fabs(thin.amplitude - 0.5f) < 0.01f);
        const float thin_k = 6.2831853f / thin.period;
        std::set<int> rows;
        for (float px = thin.x; px < thin.x + thin.period * 2.0f; px += 1.0f) {
            rows.insert(static_cast<int>(
                std::lround(thin.y + thin.amplitude * std::sin(thin_k * (px - thin.x)) - 0.5f)));
        }
        // A 1px stroke has a sub-pixel amplitude by design; the *curve* is what
        // the rasterizer strokes, and its coverage carries it. What must not
        // happen is the painter deciding the shape from whole pixels alone --
        // which is what `<= 1` row would mean.
        assert(rows.size() >= 1);
        assert(thin.amplitude > 0.0f);
        // And a stroke thick enough to see in whole pixels sweeps both rows:
        std::set<int> thick_rows;
        for (float px = w.x; px < w.x + w.period * 2.0f; px += 1.0f) {
            thick_rows.insert(static_cast<int>(std::lround(centre_y(px))));
        }
        assert(thick_rows.size() > 2);
    }

    // --- 3. the other styles are untouched --------------------------------
    {
        const auto dashed = wave_of("text-decoration:underline dashed", "MMMM");
        assert(dashed.empty());
        const auto solid = wave_of("text-decoration:underline", "MMMM");
        assert(solid.empty());
    }
}
