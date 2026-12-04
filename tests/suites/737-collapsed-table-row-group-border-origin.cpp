// Phase 737: row-group borders share horizontal collapsed edges below cells
// and rows, carry their winning paint to cells, and are not painted twice.
std::shared_ptr<litebird::LayoutBox> collapsed_border_box_with_id(
    const std::shared_ptr<litebird::LayoutBox>& root, const std::string& id) {
    if (!root) return nullptr;
    if (root->node && root->node->is_element() &&
        root->node->as_element()->get_attribute("id") == id) {
        return root;
    }
    for (const auto& child : root->children) {
        if (auto found = collapsed_border_box_with_id(child, id)) return found;
    }
    return nullptr;
}

TEST(collapsed_table_row_group_border_origin_and_single_paint) {
    using namespace litebird;

    auto build = [](const std::string& html) {
        auto document = HtmlParser::parse(html);
        StyleResolver resolver;
        return LayoutTree::build(document, resolver, 160.0f, 100.0f);
    };

    // Width precedes origin: the 6px group border wins over both the 4px row
    // and the 2px cell border, and its colour/style are copied onto each cell.
    const auto wide_root = build(
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tbody id='wide-group' style='border-bottom:6px solid #00ff00'>"
        "<tr id='wide-row' style='border-bottom:4px solid #0000ff'>"
        "<td id='wide-cell' style='width:40px;height:20px;padding:0;"
        "border-bottom:2px solid #ff0000'></td></tr></tbody>"
        "<tbody><tr><td id='wide-next' style='width:40px;height:20px;padding:0'></td>"
        "</tr></tbody></table></body>");
    assert(wide_root);
    const auto wide_group = collapsed_border_box_with_id(wide_root, "wide-group");
    const auto wide_row = collapsed_border_box_with_id(wide_root, "wide-row");
    const auto wide_cell = collapsed_border_box_with_id(wide_root, "wide-cell");
    const auto wide_next = collapsed_border_box_with_id(wide_root, "wide-next");
    assert(wide_group && wide_row && wide_cell && wide_next);
    assert(wide_cell->border_override && wide_cell->border_override->bottom == 6.0f);
    assert(wide_cell->border_paint_override.styles.bottom == BorderStyle::Solid);
    assert(wide_cell->border_paint_override.colors.bottom == Color(0, 255, 0));
    assert(wide_next->border_override && wide_next->border_override->top == 6.0f);
    assert(wide_next->border_paint_override.styles.top == BorderStyle::Solid);
    assert(wide_next->border_paint_override.colors.top == Color(0, 255, 0));
    assert(wide_row->border_override && wide_row->border_override->bottom == 0.0f);
    assert(wide_row->border_paint_override.styles.bottom == BorderStyle::None);
    assert(wide_group->border_override && wide_group->border_override->bottom == 0.0f);
    assert(wide_group->border_paint_override.styles.bottom == BorderStyle::None);

    // A group's top border participates at the boundary where its row span
    // begins, including when the preceding group's bottom border also exists.
    const auto top_root = build(
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tbody id='prior-group' style='border-bottom:4px solid #0000ff'>"
        "<tr><td id='prior-cell' style='width:40px;height:20px;padding:0'>"
        "</td></tr></tbody>"
        "<tbody id='top-group' style='border-top:6px solid #00ff00'>"
        "<tr><td id='top-cell' style='width:40px;height:20px;padding:0;"
        "border-top:2px solid #ff0000'></td></tr></tbody></table></body>");
    assert(top_root);
    const auto prior_group = collapsed_border_box_with_id(top_root, "prior-group");
    const auto top_group = collapsed_border_box_with_id(top_root, "top-group");
    const auto prior_cell = collapsed_border_box_with_id(top_root, "prior-cell");
    const auto top_cell = collapsed_border_box_with_id(top_root, "top-cell");
    assert(prior_group && top_group && prior_cell && top_cell);
    assert(prior_cell->border_override && prior_cell->border_override->bottom == 6.0f);
    assert(prior_cell->border_paint_override.colors.bottom == Color(0, 255, 0));
    assert(top_cell->border_override && top_cell->border_override->top == 6.0f);
    assert(top_cell->border_paint_override.colors.top == Color(0, 255, 0));
    assert(prior_group->border_override && prior_group->border_override->bottom == 0.0f);
    assert(prior_group->border_paint_override.styles.bottom == BorderStyle::None);
    assert(top_group->border_override && top_group->border_override->top == 0.0f);
    assert(top_group->border_paint_override.styles.top == BorderStyle::None);

    // With equal width and style, row origin outranks row-group origin.
    const auto row_root = build(
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tbody id='row-group' style='border-bottom:4px solid #00ff00'>"
        "<tr id='origin-row' style='border-bottom:4px solid #0000ff'>"
        "<td id='origin-cell' style='width:40px;height:20px;padding:0'></td>"
        "</tr></tbody><tbody><tr><td id='origin-next' "
        "style='width:40px;height:20px;padding:0'></td></tr></tbody>"
        "</table></body>");
    assert(row_root);
    const auto row_group = collapsed_border_box_with_id(row_root, "row-group");
    const auto origin_row = collapsed_border_box_with_id(row_root, "origin-row");
    const auto origin_cell = collapsed_border_box_with_id(row_root, "origin-cell");
    const auto origin_next = collapsed_border_box_with_id(row_root, "origin-next");
    assert(row_group && origin_row && origin_cell && origin_next);
    assert(origin_cell->border_override && origin_cell->border_override->bottom == 4.0f);
    assert(origin_cell->border_paint_override.colors.bottom == Color(0, 0, 255));
    assert(origin_next->border_override && origin_next->border_override->top == 4.0f);
    assert(origin_next->border_paint_override.colors.top == Color(0, 0, 255));
    assert(origin_row->border_override && origin_row->border_override->bottom == 0.0f);
    assert(origin_row->border_paint_override.styles.bottom == BorderStyle::None);
    assert(row_group->border_override && row_group->border_override->bottom == 0.0f);
    assert(row_group->border_paint_override.styles.bottom == BorderStyle::None);

    // With only the cell and group competing, the equal-width/style cell edge
    // wins by origin and is likewise the only painted copy of the border.
    const auto cell_root = build(
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tbody id='cell-group' style='border-bottom:4px solid #00ff00'>"
        "<tr><td id='cell-wins' style='width:40px;height:20px;padding:0;"
        "border-bottom:4px solid #ff0000'></td></tr></tbody>"
        "<tbody><tr><td id='cell-next' style='width:40px;height:20px;padding:0'>"
        "</td></tr></tbody></table></body>");
    assert(cell_root);
    const auto cell_group = collapsed_border_box_with_id(cell_root, "cell-group");
    const auto cell_wins = collapsed_border_box_with_id(cell_root, "cell-wins");
    const auto cell_next = collapsed_border_box_with_id(cell_root, "cell-next");
    assert(cell_group && cell_wins && cell_next);
    assert(cell_wins->border_override && cell_wins->border_override->bottom == 4.0f);
    assert(cell_wins->border_paint_override.colors.bottom == Color(255, 0, 0));
    assert(cell_next->border_override && cell_next->border_override->top == 4.0f);
    assert(cell_next->border_paint_override.colors.top == Color(255, 0, 0));
    assert(cell_group->border_override && cell_group->border_override->bottom == 0.0f);
    assert(cell_group->border_paint_override.styles.bottom == BorderStyle::None);
}
