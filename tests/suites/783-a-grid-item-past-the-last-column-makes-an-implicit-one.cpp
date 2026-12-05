// Phase 783, finding 783: a grid item past the last explicit column was clamped
// into it. `grid-column: 3` in a two-column grid put the item in column 2, on
// top of whatever was already there, and `grid-auto-columns` was parsed by
// nothing and stored nowhere, so an implicit column was as wide as the grid's
// free space. Each expected value below is the Chromium 158 value for the same
// page, graded by tools/reference/diff_reference.py over
// tests/reference/corpus/grid-implicit-columns.html.
TEST(a_grid_item_past_the_last_column_makes_an_implicit_one) {
    using namespace litebird;

    // Lays out the page and returns its first grid box. The grid is the only
    // child of the body, so its own content edge is the page's.
    auto grid_for = [](const std::string& style, const std::string& items) {
        const std::string html = "<html><head><style>html,body{margin:0;padding:0}</style></head>"
                                 "<body><div id=\"g\" style=\"display:grid;" +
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
    // The item's x, counted from the grid's own content edge.
    auto x_of = [](const std::shared_ptr<LayoutBox>& grid, size_t i) {
        return grid->children[i]->dimensions.content.x - grid->dimensions.content.x;
    };
    auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };

    // The page of the corpus: two explicit columns of 100px and an 8px gap, and
    // an item at column line 3. The implicit column is 60px, so the item is at
    // 100 + 8 + 100 + 8 = 216 and 60 wide. Before, it was at 108 and 100 wide,
    // in the second explicit column, on top of the first item.
    {
        auto grid = grid_for("width:400px;gap:8px;grid-template-columns:100px 100px;grid-auto-columns:60px",
                             "<div style=\"background:#333;height:20px\"></div>"
                             "<div style=\"background:#333;height:20px;grid-column:3\"></div>");
        assert(grid->children.size() == 2);
        assert(near(x_of(grid, 1), 216.0f));
        assert(near(grid->children[1]->dimensions.content.width, 60.0f));
    }

    // With no `grid-auto-columns` the implicit column is `auto`, a share of the
    // free space: 400 - 16 - 200 = 184, and the item takes its own 45px of it.
    {
        auto grid = grid_for("width:400px;gap:8px;grid-template-columns:100px 100px",
                             "<div style=\"width:45px\"></div><div style=\"grid-column:3;width:45px\"></div>");
        assert(near(x_of(grid, 1), 216.0f));
        assert(near(grid->children[1]->dimensions.content.width, 45.0f));
    }

    // §8.5 step 3 counts the columns before the automatic items are placed, so
    // they flow into the implicit ones instead of wrapping to a new row: three
    // automatic items in two columns of 100px with a 60px implicit one share one
    // row, and the fifth goes to the row below. Before, the third wrapped and
    // the item at column 4 was clamped into the last column.
    {
        auto grid = grid_for("width:400px;gap:8px;grid-template-columns:100px 100px;grid-auto-columns:60px",
                             "<div style=\"height:20px\"></div><div style=\"height:20px\"></div>"
                             "<div style=\"height:20px\"></div>"
                             "<div style=\"height:20px;grid-column:4\"></div>"
                             "<div style=\"height:20px\"></div>");
        for (size_t i = 0; i < 4; ++i) {
            assert(near(grid->children[i]->dimensions.content.y - grid->dimensions.content.y, 0.0f));
        }
        assert(near(x_of(grid, 0), 0.0f));
        assert(near(x_of(grid, 1), 108.0f));
        assert(near(x_of(grid, 2), 216.0f));
        assert(near(grid->children[2]->dimensions.content.width, 60.0f));
        assert(near(x_of(grid, 3), 284.0f));          // grid-column: 4, the next implicit column
        assert(near(grid->children[4]->dimensions.content.y - grid->dimensions.content.y, 28.0f));
        assert(near(x_of(grid, 4), 0.0f));
    }

    // A span wider than the grid makes the columns it needs: 100 + 8 + 30 + 8 + 30.
    {
        auto grid = grid_for("width:400px;gap:8px;grid-template-columns:100px 100px;grid-auto-columns:30px",
                             "<div style=\"grid-column:2 / span 3\"></div>");
        assert(near(grid->children[0]->dimensions.content.width, 176.0f));
    }

    // `grid-auto-columns` cycles over the implicit columns: 40, 20, then 40.
    // The grid has no width of its own here, so its content box is the 800px
    // viewport and the two explicit columns sit at the start of it.
    {
        auto grid = grid_for("grid-template-columns:80px 80px;grid-auto-columns:40px 20px;grid-template-rows:30px",
                             "<div style=\"height:20px;grid-column:3\"></div>"
                             "<div style=\"height:20px;grid-column:4\"></div>"
                             "<div style=\"height:20px;grid-column:5\"></div>");
        assert(near(x_of(grid, 0), 160.0f));         // 80 + 80
        assert(near(grid->children[0]->dimensions.content.width, 40.0f));
        assert(near(x_of(grid, 1), 200.0f));         // + 40, no gap
        assert(near(grid->children[1]->dimensions.content.width, 20.0f));
        assert(near(x_of(grid, 2), 220.0f));         // + 20
        assert(near(grid->children[2]->dimensions.content.width, 40.0f));
    }

    // §11.3 grows a track only when there is free space to give, so in a 120px
    // grid two 100px columns and a 60px implicit one keep their lengths and the
    // tracks overflow the content box, rather than each becoming 40px.
    {
        auto grid = grid_for("width:120px;grid-template-columns:100px 100px;grid-auto-columns:60px",
                             "<div style=\"height:20px;grid-column:2\"></div>");
        assert(near(x_of(grid, 0), 100.0f));
        assert(near(grid->children[0]->dimensions.content.width, 100.0f));
    }

    // An `fr` track and an implicit column share what is left: 300 - 16 = 284,
    // the implicit column takes its 60px and the two fr tracks 112px each.
    {
        auto grid = grid_for("width:300px;gap:8px;grid-template-columns:1fr 1fr;grid-auto-columns:60px",
                             "<div style=\"grid-column:1\"></div><div style=\"grid-column:3\"></div>");
        assert(near(grid->children[0]->dimensions.content.width, 112.0f));
        assert(near(x_of(grid, 1), 240.0f));
        assert(near(grid->children[1]->dimensions.content.width, 60.0f));
    }

    // A grid with no column template is all implicit and holds one item per row:
    // five items in no template make five rows of one column each (§8.1). The
    // column is as wide as the grid's content box, because an `auto` track is
    // sized by its content and the items fill it, and each row is its item's own
    // height with the 8px gap between them.
    {
        auto grid = grid_for("width:400px;gap:8px",
                             "<div style=\"height:20px\"></div><div style=\"height:20px\"></div>"
                             "<div style=\"height:20px\"></div><div style=\"height:20px\"></div>"
                             "<div style=\"height:20px\"></div>");
        for (size_t i = 0; i < 5; ++i) {
            assert(near(x_of(grid, i), 0.0f));
            assert(near(grid->children[i]->dimensions.content.width, 400.0f));
            assert(near(grid->children[i]->dimensions.content.y - grid->dimensions.content.y,
                        static_cast<float>(i) * 28.0f));
        }
        assert(near(grid->dimensions.content.height, 132.0f));
    }

    // Two definite-width items in the same implicit column retain their widths
    // and share the column start, even though the track itself can stretch.
    {
        auto grid = grid_for("grid-template-columns:100px",
                             "<div style=\"height:20px;width:30px\"></div>"
                             "<div style=\"height:20px;width:70px;grid-column:2\"></div>"
                             "<div style=\"height:20px;width:40px;grid-column:2\"></div>");
        assert(near(x_of(grid, 0), 0.0f));
        assert(near(x_of(grid, 1), 100.0f));
        assert(near(grid->children[1]->dimensions.content.width, 70.0f));
        assert(near(x_of(grid, 2), 100.0f));
        assert(near(grid->children[2]->dimensions.content.width, 40.0f));
    }

    // A value the grammar refuses is a dropped declaration, and `initial` and
    // `unset` restore `auto`, as for grid-auto-rows.
    {
        auto refused = grid_for("width:400px;grid-template-columns:100px 100px;grid-auto-columns:repeat(2,60px)",
                                "<div style=\"grid-column:3\"></div>");
        assert(near(refused->children[0]->dimensions.content.width, 200.0f));
        auto reset = grid_for("width:400px;grid-template-columns:100px 100px;grid-auto-columns:60px;grid-auto-columns:initial",
                              "<div style=\"grid-column:3\"></div>");
        assert(near(reset->children[0]->dimensions.content.width, 200.0f));
        auto unset = grid_for("width:400px;grid-template-columns:100px 100px;grid-auto-columns:60px;grid-auto-columns:unset",
                              "<div style=\"grid-column:3\"></div>");
        assert(near(unset->children[0]->dimensions.content.width, 200.0f));
    }

    // An invalid declaration leaves the value it had, and the columns keep it.
    {
        auto kept = grid_for("width:400px;grid-template-columns:100px 100px;grid-auto-columns:60px;grid-auto-columns:nonsense",
                             "<div style=\"grid-column:3\"></div>");
        assert(near(kept->children[0]->dimensions.content.width, 60.0f));
    }

    // The implicit column is there for an item that spans into it, and a
    // negative line past the start is still refused (§7.6 counts backwards from
    // the explicit grid, and nothing changed there).
    {
        auto span = grid_for("width:400px;gap:8px;grid-template-columns:100px 100px;grid-auto-columns:25px",
                             "<div style=\"grid-column:1 / span 3\"></div><div></div>");
        assert(near(span->children[0]->dimensions.content.width, 241.0f));
        auto negative = grid_for("width:400px;grid-template-columns:100px 100px;grid-auto-columns:25px",
                                 "<div style=\"grid-column:-3\"></div><div></div>");
        assert(near(x_of(negative, 0), 0.0f));
    }
    // An auto track's minimum contribution is found before the fr fraction.
    // Chromium puts the 50px item at x=750 in the 800px container.
    {
        auto grid = grid_for("width:800px;grid-template-columns:1fr 1fr",
                             "<div style=\"height:20px;width:50px;grid-column:1\"></div>"
                             "<div style=\"height:20px;width:50px;grid-column:3\"></div>");
        assert(near(x_of(grid, 1), 750.0f));
        assert(near(grid->children[1]->dimensions.content.width, 50.0f));
    }

    // Row-locked items can extend the implicit grid; they do not advance the
    // separate cursor for the following automatic item.
    {
        auto grid = grid_for("width:400px;gap:8px;grid-template-columns:100px;grid-auto-columns:60px",
                             "<div style=\"height:20px;grid-row:1\"></div>"
                             "<div style=\"height:20px;grid-row:1\"></div>"
                             "<div style=\"height:20px\"></div>");
        assert(near(x_of(grid, 1), 108.0f));
        assert(near(grid->children[1]->dimensions.content.width, 60.0f));
        assert(near(x_of(grid, 2), 0.0f));
        assert(near(grid->children[2]->dimensions.content.y - grid->dimensions.content.y, 28.0f));
    }

    // §5.4 permits a UA track limit. A hostile line or span must not allocate
    // a billion columns, and placement at the limit must still be deterministic.
    {
        auto far = grid_for("width:100px;grid-template-columns:10px;grid-auto-columns:10px",
                            "<div style=\"height:20px;grid-column:1000000000\"></div>");
        assert(near(x_of(far, 0), 9990.0f));
        assert(near(far->children[0]->dimensions.content.width, 10.0f));
        auto span = grid_for("width:100px;grid-template-columns:10px;grid-auto-columns:10px",
                             "<div style=\"height:20px;grid-column:span 1000000000\"></div>");
        assert(near(span->children[0]->dimensions.content.width, 10000.0f));
    }

}