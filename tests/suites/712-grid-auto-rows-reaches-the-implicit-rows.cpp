// Phase 712, finding 712: grid-auto-rows reaches the implicit rows. The value
// was parsed by nothing and stored nowhere, so an implicit row was as tall as
// its content: a grid of two 24px implicit rows and a 6px gap was 6px tall.
TEST(grid_auto_rows_sizes_the_implicit_rows) {
    using namespace litebird;

    // The grid box of the page, and its in-flow items in source order.
    auto grid_for = [](const std::string& style, const std::string& items) {
        const std::string html = "<body style=\"margin:0\"><div id=\"g\" style=\"display:grid;width:300px;" +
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
    auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
    const std::string three_empty = "<div></div><div></div><div></div><div></div><div></div>";

    // The page of the reference corpus: two implicit rows of 24px, a 6px gap,
    // the second row's first item at y = 30 and the grid 54px tall.
    {
        auto grid = grid_for("grid-template-columns:repeat(3,1fr);gap:6px;grid-auto-rows:24px", three_empty);
        assert(near(grid->dimensions.content.height, 54.0f));
        assert(grid->children.size() == 5);
        for (const auto& item : grid->children) assert(near(item->dimensions.content.height, 24.0f));
        assert(near(grid->children[3]->dimensions.content.y - grid->dimensions.content.y, 30.0f));
    }

    // A fixed row is its length even when its item is taller: the item overflows
    // and the row does not grow to it.
    {
        auto grid = grid_for("grid-template-columns:100px;grid-auto-rows:24px", "<div style=\"height:40px\"></div>");
        assert(near(grid->dimensions.content.height, 24.0f));
        assert(near(grid->children[0]->dimensions.content.height, 40.0f));
    }

    // minmax(24px, auto) is at least 24px and grows to its content.
    {
        auto tall = grid_for("grid-template-columns:100px;grid-auto-rows:minmax(24px,auto)",
                             "<div style=\"height:40px\"></div>");
        assert(near(tall->dimensions.content.height, 40.0f));
        auto short_item = grid_for("grid-template-columns:100px;grid-auto-rows:minmax(24px,auto)",
                                   "<div style=\"height:10px\"></div>");
        assert(near(short_item->dimensions.content.height, 24.0f));
    }

    // The list cycles over the implicit rows: 20, 30, 20, 30.
    {
        auto grid = grid_for("grid-template-columns:100px;grid-auto-rows:20px 30px",
                             "<div></div><div></div><div></div><div></div>");
        assert(grid->children.size() == 4);
        assert(near(grid->children[1]->dimensions.content.y - grid->dimensions.content.y, 20.0f));
        assert(near(grid->children[2]->dimensions.content.y - grid->dimensions.content.y, 50.0f));
        assert(near(grid->children[3]->dimensions.content.y - grid->dimensions.content.y, 70.0f));
        assert(near(grid->dimensions.content.height, 100.0f));
    }

    // Explicit rows keep their own size; the implicit row after them takes grid-auto-rows.
    {
        auto grid = grid_for("grid-template-columns:100px;grid-template-rows:10px;grid-auto-rows:24px",
                             "<div></div><div></div>");
        assert(near(grid->children[0]->dimensions.content.height, 10.0f));
        assert(near(grid->children[1]->dimensions.content.height, 24.0f));
    }

    // A value the grammar refuses is a dropped declaration, and `initial` is auto.
    {
        auto refused = grid_for("grid-template-columns:100px;grid-auto-rows:repeat(2,24px)",
                                "<div></div><div></div>");
        assert(near(refused->dimensions.content.height, 0.0f));
        auto reset = grid_for("grid-template-columns:100px;grid-auto-rows:24px;grid-auto-rows:initial",
                              "<div></div><div></div>");
        assert(near(reset->dimensions.content.height, 0.0f));
    }

    // align-content: stretch grows auto rows, and leaves fixed implicit rows alone.
    {
        auto fixed = grid_for("height:200px;align-content:stretch;grid-template-columns:100px;grid-auto-rows:24px",
                              "<div></div><div></div>");
        assert(near(fixed->children[0]->dimensions.content.height, 24.0f));
        assert(near(fixed->children[1]->dimensions.content.height, 24.0f));
        auto automatic = grid_for("height:200px;align-content:stretch;grid-template-columns:100px",
                                  "<div></div><div></div>");
        assert(near(automatic->children[0]->dimensions.content.height, 100.0f));
        assert(near(automatic->children[1]->dimensions.content.height, 100.0f));
    }
}
