// Phase 784: table-origin and cell-origin borders resolve once at collapsed
// table outer edges, with the winning band centred on the table grid line.
std::shared_ptr<litebird::LayoutBox> collapsed_outer_border_box_with_id(
    const std::shared_ptr<litebird::LayoutBox>& root, const std::string& id) {
    if (!root) return nullptr;
    if (root->node && root->node->is_element() &&
        root->node->as_element()->get_attribute("id") == id) {
        return root;
    }
    for (const auto& child : root->children) {
        if (auto found = collapsed_outer_border_box_with_id(child, id)) return found;
    }
    return nullptr;
}

TEST(collapsed_table_and_cell_borders_resolve_at_outer_edges) {
    using namespace litebird;

    auto build = [](const std::string& html) {
        auto document = HtmlParser::parse(html);
        StyleResolver resolver;
        return LayoutTree::build(document, resolver, 120.0f, 80.0f);
    };
    auto assert_pixel = [](BitmapRenderer& bitmap, int x, int y, Color expected) {
        assert(bitmap.get_pixel(x, y) == expected);
    };

    // Width wins before origin: the 4px table edge beats the 2px cell edge.
    // Its colour and width reach the cell, which paints the complete centred
    // outer border while the table reserves (but does not repaint) its outside
    // half.
    const auto table_wins_root = build(
        "<body style='margin:0'><table id='table-wins' "
        "style='border-collapse:collapse;border:4px solid #00ff00'>"
        "<tr><td id='table-wins-cell' style='width:40px;height:20px;padding:0;"
        "border:2px solid #ff0000'></td></tr></table></body>");
    assert(table_wins_root);
    const auto table_wins = collapsed_outer_border_box_with_id(table_wins_root, "table-wins");
    const auto table_wins_cell =
        collapsed_outer_border_box_with_id(table_wins_root, "table-wins-cell");
    assert(table_wins && table_wins_cell);
    assert(table_wins->border_override);
    assert(table_wins->dimensions.border == EdgeSizes(2.0f));
    assert(table_wins->border_paint_override.styles.top == BorderStyle::None);
    assert(table_wins_cell->border_override);
    assert(table_wins_cell->border_override->top == 4.0f);
    assert(table_wins_cell->border_override->right == 4.0f);
    assert(table_wins_cell->border_override->bottom == 4.0f);
    assert(table_wins_cell->border_override->left == 4.0f);
    assert(table_wins_cell->border_paint_override.colors.top == Color(0, 255, 0));
    assert(table_wins_cell->border_paint_override.colors.left == Color(0, 255, 0));
    assert(table_wins_cell->dimensions.border == EdgeSizes(4.0f));

    BitmapRenderer table_wins_bitmap(120, 80);
    table_wins_bitmap.clear(Color::white());
    table_wins_bitmap.render(DisplayList::build(table_wins_root));
    const Rect table_bounds = table_wins->dimensions.border_box();
    const int table_left = static_cast<int>(table_bounds.x);
    const int table_top = static_cast<int>(table_bounds.y);
    const int table_right = static_cast<int>(table_bounds.right());
    const int table_bottom = static_cast<int>(table_bounds.bottom());
    const int cell_left = static_cast<int>(table_wins_cell->dimensions.content.x);
    const int cell_top = static_cast<int>(table_wins_cell->dimensions.content.y);
    const int cell_right = static_cast<int>(table_wins_cell->dimensions.content.right());
    const int cell_bottom = static_cast<int>(table_wins_cell->dimensions.content.bottom());
    assert_pixel(table_wins_bitmap, table_left + 1, cell_top + 5, Color(0, 255, 0));
    assert_pixel(table_wins_bitmap, cell_left + 5, table_top + 1, Color(0, 255, 0));
    assert_pixel(table_wins_bitmap, cell_right + 3, cell_top + 5, Color(0, 255, 0));
    assert_pixel(table_wins_bitmap, cell_left + 5, cell_bottom + 3, Color(0, 255, 0));
    assert_pixel(table_wins_bitmap, cell_left + 5, cell_top, Color::white());
    assert_pixel(table_wins_bitmap, table_right, cell_top + 5, Color::white());
    assert_pixel(table_wins_bitmap, cell_left + 5, table_bottom, Color::white());

    // With equal width and style, the higher-origin cell border wins. The
    // table's green edge is not painted as a second band.
    const auto cell_wins_root = build(
        "<body style='margin:0'><table id='cell-wins' "
        "style='border-collapse:collapse;border:4px solid #00ff00'>"
        "<tr><td id='cell-wins-cell' style='width:40px;height:20px;padding:0;"
        "border:4px solid #ff0000'></td></tr></table></body>");
    assert(cell_wins_root);
    const auto cell_wins = collapsed_outer_border_box_with_id(cell_wins_root, "cell-wins");
    const auto cell_wins_cell =
        collapsed_outer_border_box_with_id(cell_wins_root, "cell-wins-cell");
    assert(cell_wins && cell_wins_cell);
    assert(cell_wins_cell->border_override && cell_wins_cell->border_override->top == 4.0f);
    assert(cell_wins_cell->border_paint_override.colors.top == Color(255, 0, 0));
    assert(cell_wins_cell->border_paint_override.styles.top == BorderStyle::Solid);
    BitmapRenderer cell_wins_bitmap(120, 80);
    cell_wins_bitmap.clear(Color::white());
    cell_wins_bitmap.render(DisplayList::build(cell_wins_root));
    assert_pixel(cell_wins_bitmap, 10, 1, Color(255, 0, 0));
    assert_pixel(cell_wins_bitmap, 10, 4, Color::white());

    // A wider cell edge wins independently of origin and supplies the outside
    // half too; the narrower table edge cannot leave a differently coloured
    // strip beside it.
    const auto wider_cell_root = build(
        "<body style='margin:0'><table id='wider-cell' "
        "style='border-collapse:collapse;border:2px solid #00ff00'>"
        "<tr><td id='wider-cell-box' style='width:40px;height:20px;padding:0;"
        "border:6px solid #ff0000'></td></tr></table></body>");
    assert(wider_cell_root);
    const auto wider_cell = collapsed_outer_border_box_with_id(wider_cell_root, "wider-cell");
    const auto wider_cell_box =
        collapsed_outer_border_box_with_id(wider_cell_root, "wider-cell-box");
    assert(wider_cell && wider_cell_box);
    assert(wider_cell_box->border_override && wider_cell_box->border_override->top == 6.0f);
    assert(wider_cell_box->border_paint_override.colors.top == Color(255, 0, 0));
    assert(wider_cell->dimensions.border.top == 3.0f);
    BitmapRenderer wider_cell_bitmap(120, 80);
    wider_cell_bitmap.clear(Color::white());
    wider_cell_bitmap.render(DisplayList::build(wider_cell_root));
    assert_pixel(wider_cell_bitmap, 10, 1, Color(255, 0, 0));
    assert_pixel(wider_cell_bitmap, 10, 5, Color(255, 0, 0));
    assert_pixel(wider_cell_bitmap, 10, 6, Color::white());
}
