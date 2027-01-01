// Phase 1761, finding 1761: a run of text in a vertical writing mode goes down
// the page, so each glyph is drawn a quarter turn clockwise — its advance down
// the column and its ascent facing right — the pen advancing from the run's top
// by the advances the line was measured with (CSS Writing Modes 3 §5.1, §2.1).
// Phase 1733 placed the columns and left the glyphs upright, painted across the
// column they belong to; this suite is the turn.
//
// The turn is exact: every glyph's coverage mask is the one the horizontal run
// draws, read at (r, c) instead of (c, r), so a turned glyph is the upright one
// transposed. That is what the first checks below assert — the same glyph in
// both modes, its ink taller than wide in one and wider than tall in the other —
// and the Chromium 158.0.8127.0 readings the phase holds the box to (that `abc`
// is 20 by 28.91 and its text rect `1,0,19,28.91`) are what says the column and
// the turn stand where the browser puts them.
TEST(a_vertical_boxes_glyphs_are_turned) {
    using namespace litebird;
    auto render = [](const std::string& html, int w, int h) -> BitmapRenderer {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, static_cast<float>(w),
                                                               static_cast<float>(h));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(w), static_cast<float>(h));
        assert(root);
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(w, h);
        bmp.clear(Color::white());
        bmp.render(list);
        return bmp;
    };
    // The ink of a page: the box that holds every pixel darker than the paper.
    struct Ink {
        int left{-1}, top{-1}, right{-1}, bottom{-1};
        int width() const { return right - left + 1; }
        int height() const { return bottom - top + 1; }
        bool found() const { return left >= 0; }
    };
    auto ink_of = [](const BitmapRenderer& bmp, int x0, int y0, int x1, int y1) {
        Ink ink;
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                const Color c = bmp.get_pixel(x, y);
                if (c.r >= 200 && c.g >= 200 && c.b >= 200) continue;
                if (ink.left < 0 || x < ink.left) ink.left = x;
                if (ink.right < x) ink.right = x;
                if (ink.top < 0 || y < ink.top) ink.top = y;
                if (ink.bottom < y) ink.bottom = y;
            }
        }
        return ink;
    };
    auto page = [](const std::string& body) {
        return "<!doctype html><html><head><style>"
               "html,body{margin:0;padding:0;background:#fff;color:#000;"
               "font:16px/20px monospace}</style></head><body>" + body + "</body></html>";
    };
    // The commands a page paints, so that the turn is read as well as seen.
    auto commands_of = [](const std::string& html, int w, int h) {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, static_cast<float>(w),
                                                               static_cast<float>(h));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(w), static_cast<float>(h));
        assert(root);
        return DisplayList::build(root);
    };

    // One glyph, the same in both modes: `l`'s ink is 7 wide and 13 tall upright
    // and 13 wide and 7 tall turned — the transpose that says the mask was read
    // the other way round, not a different glyph drawn.
    const std::string upright_l = page("<div id=t>l</div>");
    const std::string turned_l = page("<div id=t style=\"writing-mode:vertical-rl\">l</div>");
    const Ink up = ink_of(render(upright_l, 800, 60), 0, 0, 60, 60);
    const Ink turn = ink_of(render(turned_l, 800, 60), 0, 0, 60, 60);
    assert(up.found() && turn.found());
    assert(up.width() == turn.height());      // 7 either way
    assert(up.height() == turn.width());      // 13 either way
    assert(up.height() > up.width());         // upright: tall
    assert(turn.width() > turn.height());     // turned: wide

    // `abc` in `vertical-rl`: the run is 28.9 long down the page (Chromium's
    // 28.91) and the ink stays inside the 20px column the box gave it, which is
    // what the phase before this one could not say: the text was painted across
    // the column and out of the box.
    const Ink abc = ink_of(render(page("<div style=\"writing-mode:vertical-rl\">abc</div>"), 800, 80),
                           0, 0, 200, 80);
    assert(abc.found());
    assert(abc.left >= 0 && abc.right <= 19);          // inside the 20px column
    assert(abc.top == 1 && abc.bottom == 27);          // Chromium's text rect is 1,0,19,28.91
    const Ink abc_upright = ink_of(render(page("<div>abc</div>"), 800, 80), 0, 0, 200, 80);
    assert(abc_upright.found());
    assert(abc_upright.width() == abc.height());       // the run and the column measure each other
    assert(abc_upright.height() == abc.width());

    // `vertical-lr` turns the same way: the glyph's ascent faces right in both
    // modes, and only the columns' stacking side differs.
    const Ink lr = ink_of(render(page("<div style=\"writing-mode:vertical-lr\">l</div>"), 800, 60), 0, 0, 60, 60);
    assert(lr.found());
    assert(lr.width() == turn.width() && lr.height() == turn.height());
    assert(lr.left == turn.left && lr.top == turn.top);

    // Eight columns, each holding its own runs: the ink reaches into the eighth
    // column of the 160px box and no further, and the first column is not empty.
    const Ink columns = ink_of(
        render(page("<div style=\"writing-mode:vertical-rl;height:60px\">"
                    "one two three four five six seven eight</div>"), 800, 120),
        0, 0, 400, 120);
    assert(columns.found());
    assert(columns.left >= 0 && columns.right <= 159);
    assert(columns.left <= 19 && columns.right >= 140);
    assert(columns.top >= 0 && columns.bottom <= 59);
    const Ink before_last = ink_of(
        render(page("<div style=\"writing-mode:vertical-rl;height:60px\">"
                    "one two three four five six seven eight</div>"), 800, 120),
        140, 0, 160, 60);
    assert(before_last.found());

    // The turn rides on the command, so a painter that ignores it is told: the
    // run of the mode's box says `runs_down`, its `position.x` is the line's
    // ascent edge (the column's far side, 20), and the horizontal run's says
    // neither.
    bool saw_turned = false;
    bool saw_upright = false;
    // The lists are named: a range-for over a temporary's `commands()` walks a
    // vector whose owner is already gone (AddressSanitizer's
    // stack-use-after-scope, which sent this suite back from its first lot).
    const DisplayList turned_list =
        commands_of(page("<div style=\"writing-mode:vertical-rl\">abc</div>"), 800, 80);
    const DisplayList upright_list = commands_of(page("<div>abc</div>"), 800, 80);
    for (const auto& cmd : turned_list.commands()) {
        if (const auto* dt = std::get_if<DrawTextCommand>(&cmd)) {
            if (dt->text == "abc") saw_turned = dt->runs_down && std::abs(dt->position.x - 20.0f) < 0.01f;
        }
    }
    for (const auto& cmd : upright_list.commands()) {
        if (const auto* dt = std::get_if<DrawTextCommand>(&cmd)) {
            if (dt->text == "abc") {
                saw_upright = !dt->runs_down && std::abs(dt->position.x) < 0.01f;
            }
        }
    }
    assert(saw_turned && saw_upright);
}
