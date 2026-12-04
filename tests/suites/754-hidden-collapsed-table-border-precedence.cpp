// Phase 754: CSS hidden borders suppress wider visible borders before width
// or origin decides which collapsed edge wins.
std::shared_ptr<litebird::LayoutBox> hidden_collapsed_border_box_with_id(
    const std::shared_ptr<litebird::LayoutBox>& root, const std::string& id) {
    if (!root) return nullptr;
    if (root->node && root->node->is_element() &&
        root->node->as_element()->get_attribute("id") == id) {
        return root;
    }
    for (const auto& child : root->children) {
        if (auto found = hidden_collapsed_border_box_with_id(child, id)) return found;
    }
    return nullptr;
}

TEST(collapsed_table_hidden_border_suppresses_wider_candidates) {
    using namespace litebird;

    auto build = [](const std::string& html) {
        auto document = HtmlParser::parse(html);
        StyleResolver resolver;
        return LayoutTree::build(document, resolver, 160.0f, 100.0f);
    };
    auto assert_white = [](const std::shared_ptr<LayoutBox>& root) {
        BitmapRenderer bitmap(160, 100);
        bitmap.clear(Color::white());
        bitmap.render(DisplayList::build(root));
        for (int y = 0; y < 100; ++y) {
            for (int x = 0; x < 160; ++x) {
                assert(bitmap.get_pixel(x, y) == Color::white());
            }
        }
    };

    // A narrower row-origin hidden border suppresses the wider cell-origin
    // solid border; the hidden style reaches both cells on the shared edge.
    const auto horizontal_root = build(
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tr id='hidden-row' style='border-bottom:2px hidden #00ff00'>"
        "<td id='wide-bottom' style='width:40px;height:20px;padding:0;"
        "border-bottom:6px solid #ff0000'></td></tr>"
        "<tr><td id='next-top' style='width:40px;height:20px;padding:0'></td>"
        "</tr></table></body>");
    assert(horizontal_root);
    const auto hidden_row = hidden_collapsed_border_box_with_id(horizontal_root, "hidden-row");
    const auto wide_bottom = hidden_collapsed_border_box_with_id(horizontal_root, "wide-bottom");
    const auto next_top = hidden_collapsed_border_box_with_id(horizontal_root, "next-top");
    assert(hidden_row && wide_bottom && next_top);
    assert(hidden_row->style->border_style.bottom == BorderStyle::Hidden);
    assert(hidden_row->style->border_width.bottom == 2.0f);
    assert(wide_bottom->border_override);
    assert(wide_bottom->border_paint_override.styles.bottom == BorderStyle::Hidden);
    assert(next_top->border_override);
    assert(next_top->border_paint_override.styles.top == BorderStyle::Hidden);
    assert(hidden_row->border_override && hidden_row->border_override->bottom == 0.0f);
    assert(hidden_row->border_paint_override.styles.bottom == BorderStyle::None);
    assert_white(horizontal_root);

    // The same hidden-first rule applies to vertical cell/cell conflicts.
    const auto vertical_root = build(
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tr><td id='wide-right' style='width:40px;height:20px;padding:0;"
        "border-right:6px solid #ff0000'></td>"
        "<td id='hidden-left' style='width:40px;height:20px;padding:0;"
        "border-left:2px hidden #00ff00'></td></tr></table></body>");
    assert(vertical_root);
    const auto wide_right = hidden_collapsed_border_box_with_id(vertical_root, "wide-right");
    const auto hidden_left = hidden_collapsed_border_box_with_id(vertical_root, "hidden-left");
    assert(wide_right && hidden_left);
    assert(wide_right->border_override);
    assert(wide_right->border_paint_override.styles.right == BorderStyle::Hidden);
    assert(hidden_left->border_override);
    assert(hidden_left->border_paint_override.styles.left == BorderStyle::Hidden);
    assert_white(vertical_root);
}
