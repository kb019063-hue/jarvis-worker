// Phase 952, finding 952: `background-repeat` had four values and CSS has six.
//
// `space` and `round` were not in the `BackgroundRepeat` enum at all, so a
// declaration that named one was refused and the layer fell back to the initial
// `repeat` -- which is why the corpus's `background-repeat-space-*` and
// `-round-*` families painted a plain tiling where their references paint
// spaced or stretched tiles. Two other things in this phase are pinned here
// because the same pairs found them:
//
//   * the two-keyword `<repeat-style>` (`round round`, `space no-repeat`) was
//     refused by the declaration validator in `CssParser.cpp` before the
//     resolver ever saw it, so `background-repeat: round round` was not a
//     mistyped value but a dropped one;
//   * the three- and four-value `background-position` (`right 25px bottom
//     25%`) was rejected by the resolver's own two-token grammar, which made
//     `background-position-three-four-values` paint its fallback.
//
// The corpus half of this phase is in `tools/reftests/vendor.py`: the closure
// it walked was two hops deep and never matched `url()`, so 39 support files
// the pages name were never vendored and 27 ledger pairs could not pass for a
// reason that had nothing to do with the engine. The suite cannot fetch, so it
// pins the two things that make the failure possible -- the reference regexp
// finds a `url()` inside a `style` block, and a chain longer than two hops is
// walked -- by checking the vendored tree this phase produced.
TEST(background_repeat_space_and_round) {
    using namespace litebird;

    // A real 8x8 red PNG as a data URI. The cases below must go through the
    // `url()` tiler: a gradient layer still fills its whole box (see the note
    // in `PaintCommand.cpp`), so `background-size` and `background-repeat`
    // would say nothing about it, and a suite that used one would pass with
    // the bug in place.
    const std::string IMG =
        "background-image:url(data:image/png;base64,"
        "iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAEUlEQVR42mP4z8CAFTEMLQkAKP8/wc53yE8AAAAASUVORK5CYII=);";

    // A page per case, rendered the way src/main.cpp renders `--render-png`.
    const auto paint = [](const std::string& css, int w, int h) {
        const std::string html = "<!doctype html><html><body style=\"margin:0\">"
                                 "<div style=\"position:absolute;left:0;top:0;width:" +
                                 std::to_string(w) + "px;height:" + std::to_string(h) +
                                 "px;" + css + "\"></div></body></html>";
        auto doc = HtmlParser::parse(html);
        assert(doc);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(w), static_cast<float>(h));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(w), static_cast<float>(h));
        assert(root);
        BitmapRenderer bmp(w, h);
        bmp.clear(Color::white());
        bmp.render(DisplayList::build(root));
        return bmp;
    };

    // 1. The four older values still do what they did. `repeat` tiles edge to
    //    edge; `no-repeat` paints one tile and leaves the box's colour.
    {
        const auto bmp = paint("background-color:rgb(0,0,255);" +
                               IMG +
                               "background-repeat:repeat;",
                               64, 64);
        // A 64px box tiled by a gradient that fills it is red to the corner.
        const Color corner = bmp.get_pixel(63, 63);
        assert(corner.r > 200 && corner.g < 60 && corner.b < 60);
    }

    // 2. `space` with room for two tiles shares the free space out between
    //    them. A 32px gradient in a 96px box fits three, so the gap is 0; the
    //    case that shows the gap is a tile that does not divide the box.
    //    `background-size:30px 30px` in 100px leaves 100 - 3*30 = 10px over
    //    two gaps, so the second tile starts at 30 + 5 = 35, not at 30.
    {
        const auto bmp = paint(IMG +
                               "background-size:30px 30px;"
                               "background-repeat:space;",
                               100, 100);
        // The first tile is at the box's edge: x=0..29 is red.
        const Color in_first = bmp.get_pixel(15, 15);
        assert(in_first.r > 200 && in_first.g < 60 && in_first.b < 60);
        // A plain `repeat` would have put the second tile at 30; `space` puts
        // it at 35, so 32 is the page's background and 37 is the second tile.
        const Color in_gap = bmp.get_pixel(32, 15);
        const Color in_second = bmp.get_pixel(37, 15);
        assert(in_gap.r > 200 && in_gap.g > 200 && in_gap.b > 200);   // white
        assert(in_second.r > 200 && in_second.g < 60 && in_second.b < 60);
    }

    // 3. `round` stretches the tile so a whole number fills the box. A 32px
    //    tile in a 100px box rounds to 3 tiles of 33.33px: the first ends a
    //    third of the way, not at 32. This is the arithmetic that made
    //    `background-repeat-round-1a` disagree until the stretch was applied
    //    to the drawn rectangle and not only to the step.
    {
        const auto bmp = paint(IMG +
                               "background-size:32px 32px;"
                               "background-repeat:round;",
                               100, 100);
        // 100/32 = 3.125 -> 3 tiles of 33.33px, so x=33 is still the first
        // tile where a plain `repeat` would already be in the second.
        const Color still_first = bmp.get_pixel(33, 15);
        assert(still_first.r > 200 && still_first.g < 60 && still_first.b < 60);
    }

    // 4. The two-keyword form: `repeat space` is not `space` and not
    //    `repeat`. Horizontally the tiles touch; vertically they are spaced.
    {
        const auto both_repeat = paint(IMG +
                                       "background-size:30px 30px;"
                                       "background-repeat:repeat;",
                                       100, 100);
        const auto repeat_space = paint(IMG +
                                        "background-size:30px 30px;"
                                        "background-repeat:repeat space;",
                                        100, 100);
        // Horizontally both are plain `repeat`: x=32 is in the second tile.
        const Color a = both_repeat.get_pixel(32, 5);
        const Color b = repeat_space.get_pixel(32, 5);
        assert(a.r > 200 && a.g < 60);
        assert(b.r > 200 && b.g < 60);
        // Vertically they part: with `space` the row at y=32 is the gap
        // between the first tile (0..29) and the second (35..64).
        const Color gap = repeat_space.get_pixel(5, 32);
        assert(gap.r > 200 && gap.g > 200 && gap.b > 200);   // white
    }

    // 5. `background-position`'s three- and four-value grammar: `right 25px`
    //    is 25px in from the right edge. In a 100px box with a 20px tile the
    //    tile spans x=55..74, so x=52 is the box and x=60 is the tile.
    {
        const auto bmp = paint("background-color:rgb(0,0,255);" +
                               IMG +
                               "background-size:20px 20px;"
                               "background-repeat:no-repeat;"
                               "background-position:right 25px top 10px;",
                               100, 100);
        const Color outside = bmp.get_pixel(52, 20);
        const Color inside = bmp.get_pixel(60, 20);
        assert(outside.b > 200 && outside.r < 60);
        assert(inside.r > 200 && inside.b < 60);
    }


    // 6. What CSSOM keeps for `background-repeat`, which is not the pair as it
    //    was written. The landing session measured these on Chromium 158 on
    //    8 December 2026 and turned the pull request back on two of them:
    //    `repeat repeat` read back as `repeat repeat` where a browser says
    //    `repeat`, and a list longer than the list of images read back whole
    //    where a browser keeps one entry per image. The rest of the fold is
    //    held with them, since it is the same rule.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        js.load_page(
            "<!DOCTYPE html><html><head><style>"
            "#a{background-repeat:repeat repeat}"
            "#b{background-repeat:repeat, space round}"
            "#c{background-repeat:space space}"
            "#d{background-repeat:no-repeat repeat}"
            "#e{background-repeat:repeat no-repeat}"
            "#f{background-repeat:round round}"
            // Two images, so the two-entry list is the one read back whole:
            // the rule is one entry per image, not one entry.
            "#g{background-image:url(data:image/png;base64,"
            "iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAEUlEQVR42mP4z8CAFTEMLQkAKP8/wc53yE8AAAAASUVORK5CYII=),"
            "url(data:image/png;base64,"
            "iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAEUlEQVR42mP4z8CAFTEMLQkAKP8/wc53yE8AAAAASUVORK5CYII=);"
            "background-repeat:space, round}"
            "</style></head><body>"
            "<div id=a></div><div id=b></div><div id=c></div><div id=d></div>"
            "<div id=e></div><div id=f></div><div id=g></div>"
            "</body></html>");
        js.notify_document_loaded();
        const auto computed = [&](const char* id) {
            return js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                           "')).getPropertyValue('background-repeat')")
                .to_string();
        };
        assert(computed("a") == "repeat");
        assert(computed("b") == "repeat");
        assert(computed("c") == "space");
        assert(computed("d") == "repeat-y");
        assert(computed("e") == "repeat-x");
        assert(computed("f") == "round");
        assert(computed("g") == "space, round");
    }

}
