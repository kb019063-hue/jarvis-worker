// Phase 739, finding 739: Phase 723 left two things open. A `span N` with no
// start line was auto and took one track, and a `span N` on the end side was
// stored as a line counted from the start, so it was lost when the start was
// set after it. Here a span keeps its count on its own side, a span with no
// start takes the first free run of tracks, and the order of the longhands does
// not matter. Every position is derived by hand from a grid of 100px tracks with
// no gap, so the expected numbers are exact.
TEST(grid_span_with_no_start_takes_the_first_free_tracks) {
    using namespace litebird;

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
    auto x_of = [](const std::shared_ptr<LayoutBox>& grid, size_t i) {
        return grid->children[i]->dimensions.content.x - grid->dimensions.content.x;
    };
    auto y_of = [](const std::shared_ptr<LayoutBox>& grid, size_t i) {
        return grid->children[i]->dimensions.content.y - grid->dimensions.content.y;
    };
    auto w_of = [](const std::shared_ptr<LayoutBox>& grid, size_t i) {
        return grid->children[i]->dimensions.content.width;
    };
    auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
    const std::string three = "grid-template-columns:100px 100px 100px;grid-template-rows:20px 20px;";
    const std::string h = "height:20px;";

    // 1. A span with no start takes the first two tracks, and the next item
    //    is in the third.
    {
        auto grid = grid_for(three, "<div style=\"" + h + "grid-column:span 2\"></div><div style=\"" + h + "\"></div>");
        assert(near(x_of(grid, 0), 0.0f) && near(w_of(grid, 0), 200.0f) && near(y_of(grid, 0), 0.0f));
        assert(near(x_of(grid, 1), 200.0f) && near(y_of(grid, 1), 0.0f));
    }

    // 2. The span is placed after the items already in row 1: row 1 has one
    //    free track, so the span goes to the first run of two in row 2.
    {
        auto grid = grid_for(three,
                             "<div style=\"" + h + "\"></div><div style=\"" + h + "\"></div>"
                             "<div style=\"" + h + "grid-column:span 2\"></div><div style=\"" + h + "\"></div>");
        assert(near(x_of(grid, 2), 0.0f) && near(y_of(grid, 2), 20.0f) && near(w_of(grid, 2), 200.0f));
        assert(near(x_of(grid, 3), 200.0f) && near(y_of(grid, 3), 20.0f));
    }

    // 3. The end span set before the start: the span is still two tracks, from
    //    column 2, so it covers columns 2 and 3 of a 3-column grid.
    {
        auto grid = grid_for(three,
                             "<div style=\"" + h + "grid-column-end:span 2;grid-column-start:2\"></div>"
                             "<div style=\"" + h + "\"></div>");
        assert(near(x_of(grid, 0), 100.0f) && near(w_of(grid, 0), 200.0f) && near(y_of(grid, 0), 0.0f));
        assert(near(x_of(grid, 1), 0.0f) && near(y_of(grid, 1), 20.0f));
    }

    // 4. The same with the start first, and as the shorthand: `span 2 / 4`
    //    ends at line 4 and begins at line 2.
    {
        auto grid = grid_for(three, "<div style=\"" + h + "grid-column:span 2 / 4\"></div><div style=\"" + h + "\"></div>");
        assert(near(x_of(grid, 0), 100.0f) && near(w_of(grid, 0), 200.0f));
        assert(near(x_of(grid, 1), 0.0f) && near(y_of(grid, 1), 20.0f));
    }

    // 5. `grid-area` with a span on the column start: row 1, columns 2 to 4.
    {
        auto grid = grid_for(three, "<div style=\"" + h + "grid-area:1 / span 2 / 2 / 4\"></div>");
        assert(near(x_of(grid, 0), 100.0f) && near(w_of(grid, 0), 200.0f) && near(y_of(grid, 0), 0.0f));
    }

    // 6. A row span with no start: two rows down column 1 of a two-column
    //    grid. The next items fill row 1 of column 2, then row 2 of column 2
    //    is taken by the wrap to the next row.
    {
        auto grid = grid_for("grid-template-columns:100px 100px;grid-template-rows:20px 20px;",
                             "<div style=\"grid-row:span 2\"></div>"
                             "<div style=\"" + h + "\"></div><div style=\"" + h + "\"></div>");
        assert(near(x_of(grid, 0), 0.0f) && near(y_of(grid, 0), 0.0f));
        assert(near(grid->children[0]->dimensions.content.height, 40.0f));
        assert(near(x_of(grid, 1), 100.0f) && near(y_of(grid, 1), 0.0f));
        assert(near(x_of(grid, 2), 100.0f) && near(y_of(grid, 2), 20.0f));
    }

    // 7. Items are placed in document order, and a column-locked span shares
    //    that order with the automatic items (CSS Grid §8.5, step 4). The plain
    //    item takes row 1, column 1; the span goes to row 2 because its column
    //    is behind the cursor, and the last item follows it in row 2, column 3.
    //    Chromium lays out this case the same way.
    {
        auto grid = grid_for(three,
                             "<div style=\"" + h + "\"></div>"
                             "<div style=\"" + h + "grid-column:1 / span 2\"></div><div style=\"" + h + "\"></div>");
        assert(near(x_of(grid, 0), 0.0f) && near(y_of(grid, 0), 0.0f));
        assert(near(x_of(grid, 1), 0.0f) && near(w_of(grid, 1), 200.0f) && near(y_of(grid, 1), 20.0f));
        assert(near(x_of(grid, 2), 200.0f) && near(y_of(grid, 2), 20.0f));
    }
}
