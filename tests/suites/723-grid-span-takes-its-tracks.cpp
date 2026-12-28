// Phase 723, finding 723: a grid item that spans tracks takes them. The
// placement longhands `grid-column-start/end`, `grid-row-start/end` and the
// `grid-column` / `grid-row` shorthands were parsed by nothing: only the
// `grid-area` shorthand wrote the fields, so `grid-column: 1 / span 2` left the
// item auto-placed in one track. The reference page `grid-tracks` measures it:
// the spanning item is 202.656px in Chromium (two tracks and the gap) and 100px
// here, and the item after it moves into the second column, not the third.
TEST(grid_span_takes_the_tracks_it_names) {
    using namespace litebird;

    // The grid box of the page and its in-flow items, in source order.
    auto grid_for = [](const std::string& style, const std::string& items) {
        const std::string html = "<body style=\"margin:0\"><div id=\"g\" style=\"display:grid;width:400px;" +
                                 style + "\">" + items + "</div></body>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        std::shared_ptr<LayoutBox> grid;
        std::function<void(const std::shared_ptr<LayoutBox>&)> find =
            [&](const std::shared_ptr<LayoutBox>& box) {
                if (!box || grid) return;
                if (box->box_type == BoxType::GridNode) {
                    grid = box;
                    return;
                }
                for (const auto& child : box->children) find(child);
            };
        find(root);
        assert(grid);
        return grid;
    };
    // The reference's tolerance is 0.75px, and it rounds to 1/64px.
    auto near = [](float a, float b) { return std::abs(a - b) < 0.75f; };
    const std::string tracks = "grid-template-columns:100px 1fr 2fr;gap:8px";

    // 1. The shorthand `grid-column: 1 / span 2`, the reference page's item.
    {
        auto grid = grid_for(tracks, "<div style=\"grid-column:1 / span 2\"></div><div></div>");
        assert(near(grid->children[0]->dimensions.content.width, 202.656f));
        assert(near(grid->children[0]->dimensions.content.x - grid->dimensions.content.x, 0.0f));
        // The next item is in the third column, after the two spanned tracks.
        assert(near(grid->children[1]->dimensions.content.x - grid->dimensions.content.x, 210.656f));
    }

    // 2. The same placement through the longhands, which must agree with the
    //    shorthand: start 1, end at line 3 is the same two tracks.
    {
        auto grid = grid_for(tracks,
            "<div style=\"grid-column-start:1;grid-column-end:3\"></div><div></div>");
        assert(near(grid->children[0]->dimensions.content.width, 202.656f));
        assert(near(grid->children[1]->dimensions.content.x - grid->dimensions.content.x, 210.656f));
    }

    // 3. `span N` counts from the start line: a span of one is one track.
    {
        auto grid = grid_for(tracks, "<div style=\"grid-column:2 / span 1\"></div>");
        assert(near(grid->children[0]->dimensions.content.width, 94.656f));
        assert(near(grid->children[0]->dimensions.content.x - grid->dimensions.content.x, 108.0f));
    }

    // 4. A bare line is one track, as before: `grid-column: 1` is column 1.
    {
        auto grid = grid_for(tracks, "<div style=\"grid-column:1\"></div>");
        assert(near(grid->children[0]->dimensions.content.width, 100.0f));
    }

    // 5. The placement is the same for the rows: `grid-row: 1 / span 2` gives
    //    the item both implicit and explicit height of the two rows it crosses.
    {
        auto grid = grid_for("grid-template-columns:100px 100px;grid-template-rows:20px 30px;gap:8px",
            "<div style=\"grid-row:1 / span 2\"></div><div></div><div></div>");
        assert(near(grid->children[0]->dimensions.content.height, 58.0f));
    }

}
