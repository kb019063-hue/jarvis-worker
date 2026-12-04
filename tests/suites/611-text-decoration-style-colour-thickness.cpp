// Phase 611, finding 611: `text-decoration-style`, `-color` and `-thickness`
// reach the painter, and `text-decoration-line` is applied at all. Before this
// the three longhands were accepted and dropped, and the line longhand was
// accepted and dropped too: `text-decoration-line: underline` drew nothing.
TEST(text_decoration_style_colour_and_thickness_reach_the_painter) {
    using namespace litebird;

    // Every line of one decorated box, in the order it was painted. A 40px
    // serif face gives the default thickness max(1, 40 * 0.08) = 3.2px.
    struct Painted {
        std::vector<DrawRectCommand> rects;
    };
    auto waves_of = [](const std::string& style) {
        const std::string html = "<div id=d style=\"font-size:40px;font-family:serif;" + style +
                                 "\">MM</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 400.0f, 400.0f);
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
    auto paint = [](const std::string& style) {
        const std::string html = "<div id=d style=\"font-size:40px;font-family:serif;" + style +
                                 "\">MM</div>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 400.0f, 400.0f);
        assert(root);
        // Named, not iterated from a temporary (AddressSanitizer's
        // stack-use-after-scope in the sanitizer job, as in Phase 217).
        const DisplayList list = DisplayList::build(root);
        Painted out;
        for (const auto& cmd : list.commands()) {
            std::visit([&](auto&& a) {
                using T = std::decay_t<decltype(a)>;
                if constexpr (std::is_same_v<T, DrawRectCommand>) out.rects.push_back(a);
            }, cmd);
        }
        return out;
    };
    const float t = 3.2f;   // the UA thickness of a 40px line

    // --- text-decoration-line is applied ---------------------------------
    {
        assert(paint("text-decoration-line:underline").rects.size() == 1);
        assert(paint("text-decoration-line:none").rects.empty());
        // The longhand replaces the lines and keeps the rest of the shorthand.
        assert(paint("text-decoration:underline;text-decoration-line:none").rects.empty());
    }

    // --- text-decoration-style --------------------------------------------
    {
        // solid: one rectangle, as it always was.
        const auto solid = paint("text-decoration:underline solid").rects;
        assert(solid.size() == 1);
        assert(std::fabs(solid[0].rect.height - t) < 0.01f);

        // double: two lines of one thickness, a gap of one thickness between.
        const auto dbl = paint("text-decoration:underline double").rects;
        assert(dbl.size() == 2);
        assert(std::fabs(dbl[0].rect.height - t) < 0.01f);
        assert(std::fabs(dbl[1].rect.height - t) < 0.01f);
        assert(std::fabs((dbl[1].rect.y - dbl[0].rect.y) - 2.0f * t) < 0.01f);

        // dashed: dashes of three thicknesses, five thicknesses from one to the
        // next (three on, two off), and never more than the line is wide.
        const auto dash = paint("text-decoration:underline dashed").rects;
        assert(dash.size() >= 2);
        assert(std::fabs(dash[0].rect.width - 3.0f * t) < 0.01f);
        assert(std::fabs((dash[1].rect.x - dash[0].rect.x) - 5.0f * t) < 0.01f);
        for (const auto& r : dash) {
            assert(r.rect.width <= 3.0f * t + 0.01f);
            assert(std::fabs(r.rect.y - dash[0].rect.y) < 0.01f);
        }

        // dotted: round dots one thickness across, two thicknesses apart.
        const auto dots = paint("text-decoration:underline dotted").rects;
        assert(dots.size() >= 2);
        assert(std::fabs(dots[0].rect.width - t) < 0.01f);
        assert(std::fabs(dots[0].rect.height - t) < 0.01f);
        assert(std::fabs(dots[0].border_radius - t * 0.5f) < 0.01f);
        assert(std::fabs((dots[1].rect.x - dots[0].rect.x) - 2.0f * t) < 0.01f);

        // wavy: one `DrawWaveCommand` and no rectangles at all. Until Phase 729
        // this was a column of one-pixel rects; the rasterizer strokes the sine
        // itself now, so what is asserted is the geometry it is handed.
        assert(paint("text-decoration:underline wavy").rects.empty());
        const auto waves = waves_of("text-decoration:underline wavy");
        assert(waves.size() == 1);
        assert(std::fabs(waves[0].thickness - t) < 0.01f);
        assert(std::fabs(waves[0].amplitude - 0.5f * t) < 0.01f);
        assert(std::fabs(waves[0].period - 4.0f * t) < 0.01f);
        assert(waves[0].width > 0.0f);
    }

    // --- text-decoration-color --------------------------------------------
    {
        const Color red{255, 0, 0, 255}, blue{0, 0, 255, 255}, green{0, 128, 0, 255};
        // Unset is currentcolor: the line takes the element's own colour.
        assert(paint("color:red;text-decoration:underline").rects[0].color == red);
        // A colour of its own wins over the text colour.
        assert(paint("color:red;text-decoration:underline;text-decoration-color:blue")
                   .rects[0].color == blue);
        // currentcolor is resolved when painted, not when declared: the line
        // follows a `color` that is declared after it.
        assert(paint("text-decoration:underline;text-decoration-color:currentcolor;color:green")
                   .rects[0].color == green);
        // A colour written with a space inside a function, in the shorthand.
        assert(paint("text-decoration:underline rgb(0 0 255)").rects[0].color == blue);
        // And an invalid colour drops the declaration, leaving the colour unset.
        assert(paint("color:red;text-decoration:underline;text-decoration-color:nonsense")
                   .rects[0].color == red);
    }

    // --- text-decoration-thickness ----------------------------------------
    {
        assert(std::fabs(paint("text-decoration:underline;text-decoration-thickness:4px")
                             .rects[0].rect.height - 4.0f) < 0.01f);
        // Percentages and `em` are of the element's font size, 40px here.
        assert(std::fabs(paint("text-decoration:underline;text-decoration-thickness:10%")
                             .rects[0].rect.height - 4.0f) < 0.01f);
        assert(std::fabs(paint("text-decoration:underline;text-decoration-thickness:0.1em")
                             .rects[0].rect.height - 4.0f) < 0.01f);
        // auto and from-font are the UA thickness; a negative length is invalid.
        assert(std::fabs(paint("text-decoration:underline;text-decoration-thickness:auto")
                             .rects[0].rect.height - t) < 0.01f);
        assert(std::fabs(paint("text-decoration:underline;text-decoration-thickness:from-font")
                             .rects[0].rect.height - t) < 0.01f);
        assert(std::fabs(paint("text-decoration:underline;text-decoration-thickness:-2px")
                             .rects[0].rect.height - t) < 0.01f);
    }

    // --- the shorthand -----------------------------------------------------
    {
        // Its parts come in any order, and set all three longhands. `wavy` is a
        // `DrawWaveCommand` since Phase 729, so the colour and thickness are
        // read from the wave.
        const auto both = waves_of("color:green;text-decoration:underline wavy red 4px");
        assert(both.size() == 1);
        assert(both[0].color == (Color{255, 0, 0, 255}));
        assert(std::fabs(both[0].thickness - 4.0f) < 0.01f);
        const auto shape = waves_of("text-decoration:wavy underline 4px red");
        assert(shape.size() == 1);
        assert(shape[0].color == (Color{255, 0, 0, 255}));

        // A value with any part it cannot read is dropped whole.
        assert(paint("text-decoration:bogus underline").rects.empty());
        assert(paint("text-decoration:underline underline").rects.empty());

        // The shorthand resets the longhands it does not give: a second
        // declaration of `underline` makes the line solid, currentcolor and
        // auto thick again, whatever the first one set.
        const auto reset = paint("color:green;text-decoration:underline double red 4px;"
                                 "text-decoration:underline").rects;
        assert(reset.size() == 1);
        assert(reset[0].color == (Color{0, 128, 0, 255}));
        assert(std::fabs(reset[0].rect.height - t) < 0.01f);

        // none, initial and unset draw no line.
        assert(paint("text-decoration:underline;text-decoration:none").rects.empty());
        assert(paint("text-decoration:underline;text-decoration:initial").rects.empty());
        assert(paint("text-decoration:underline;text-decoration:unset").rects.empty());
    }

    std::printf("      [text-decoration] style, colour and thickness reach the painter\n");
    std::fflush(stdout);
}
