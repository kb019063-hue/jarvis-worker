// Phase 758, finding 758: an explicit grid row that no item reaches was not part
// of the grid. The row count came from the placed items, so `grid-template-rows:
// 20px 20px` with one item made a 20px grid, where Chromium makes 40px; and an
// empty grid with explicit rows was 0px. Each expected height below is the
// Chromium 158 value for the same page, graded by tools/reference/diff_reference.py.
TEST(explicit_grid_row_is_part_of_the_height) {
    using namespace litebird;

    // Lays out the page and returns its first grid box.
    auto grid_named = [](const std::string& html_body, const std::string&) {
        const std::string html = "<body style=\"margin:0\">" + html_body + "</body>";
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        std::shared_ptr<LayoutBox> found;
        std::function<void(const std::shared_ptr<LayoutBox>&)> find =
            [&](const std::shared_ptr<LayoutBox>& box) {
                if (!box || found) return;
                if (box->box_type == BoxType::GridNode) {
                    found = box;
                    return;
                }
                for (const auto& child : box->children) find(child);
            };
        find(root);
        assert(found);
        return found;
    };
    auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
    const std::string cols = "width:300px;grid-template-columns:100px 100px 100px;";

    // 1. Two explicit rows of 20px, one item in the first: the grid is 40px.
    {
        auto grid = grid_named("<div id=\"g\" style=\"display:grid;" + cols +
                                   "grid-template-rows:20px 20px;\"><div style=\"height:20px\"></div></div>",
                               "");
        assert(near(grid->dimensions.content.height, 40.0f));
    }

    // 2. Three explicit rows, the last 30px, with a 4px gap, one item: 20 + 4 +
    //    20 + 4 + 30 = 78px. The item's row is still the first.
    {
        auto grid = grid_named("<div id=\"g\" style=\"display:grid;" + cols +
                                   "grid-template-rows:20px 20px 30px;gap:4px;\"><div style=\"height:10px\"></div></div>",
                               "");
        assert(near(grid->dimensions.content.height, 78.0f));
    }

    // 3. An empty grid with two explicit rows is 40px, not 0px.
    {
        auto grid = grid_named("<div id=\"g\" style=\"display:grid;width:300px;grid-template-columns:100px 100px;grid-template-rows:20px 20px\"></div>",
                               "");
        assert(near(grid->dimensions.content.height, 40.0f));
    }

    // 4. A row no item reaches is part of the height: three rows of 10px, two items
    //    in the first, so the third row is empty and the grid is 30px (Chromium 30px).
    {
        auto grid = grid_named("<div id=\"g\" style=\"display:grid;" + cols +
                                   "grid-template-rows:10px 10px 10px;\"><div style=\"height:10px\"></div><div style=\"height:10px\"></div></div>",
                               "");
        assert(near(grid->dimensions.content.height, 30.0f));
    }

    // 5. A span across an explicit row, with a 6px gap: three 20px rows and two
    //    gaps are 20 + 6 + 20 + 6 + 20 = 72px.
    {
        auto grid = grid_named("<div id=\"g\" style=\"display:grid;width:300px;grid-template-columns:100px 100px;grid-template-rows:20px 20px 20px;row-gap:6px\">"
                               "<div style=\"grid-row:1 / span 2;height:20px\"></div></div>",
                               "");
        assert(near(grid->dimensions.content.height, 72.0f));
    }

    // 6. Placed rows past the explicit ones still count: three items in two
    //    columns make two rows, the first explicit (20px) and the second too.
    {
        auto grid = grid_named("<div id=\"g\" style=\"display:grid;width:300px;grid-template-columns:100px 100px;grid-template-rows:20px 20px;grid-auto-rows:10px\">"
                               "<div style=\"height:20px\"></div><div style=\"height:20px\"></div><div style=\"height:20px\"></div></div>",
                               "");
        assert(near(grid->dimensions.content.height, 40.0f));
    }
}
