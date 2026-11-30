// Phase 644, finding 644: cell-origin borders beat equal row-origin borders,
// wider row borders win, and the losing row edge is not painted a second time.
TEST(collapsed_table_row_border_origin_and_single_paint) {
    using namespace litebird;

    const std::string html =
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tr id='top' style='border-bottom:4px solid #00ff00'>"
        "<td id='cell' style='width:40px;height:20px;padding:0;"
        "border-bottom:4px solid #ff0000'></td></tr>"
        "<tr><td style='width:40px;height:20px;padding:0'></td></tr>"
        "</table></body>";
    auto document = HtmlParser::parse(html);
    StyleResolver resolver;
    auto root = LayoutTree::build(document, resolver, 160.0f, 100.0f);
    assert(root);

    std::shared_ptr<LayoutBox> row;
    std::shared_ptr<LayoutBox> cell;
    std::function<void(const std::shared_ptr<LayoutBox>&)> find =
        [&](const std::shared_ptr<LayoutBox>& box) {
            if (!box) return;
            if (box->node && box->node->is_element()) {
                const auto id = box->node->as_element()->get_attribute("id");
                if (id == "top") row = box;
                if (id == "cell") cell = box;
            }
            for (const auto& child : box->children) find(child);
        };
    find(root);
    assert(row && cell);

    // Equal width and style: cell origin wins. The row participates in
    // resolution but its shared bottom edge must not emit a second band.
    assert(cell->border_override && cell->border_override->bottom == 4.0f);
    assert(cell->border_paint_override.styles.bottom == BorderStyle::Solid);
    assert(cell->border_paint_override.colors.bottom == Color(255, 0, 0));
    assert(row->border_override && row->border_override->bottom == 0.0f);
    assert(row->border_paint_override.styles.bottom == BorderStyle::None);

    BitmapRenderer bitmap(160, 100);
    bitmap.clear(Color::white());
    bitmap.render(DisplayList::build(root));
    assert(bitmap.get_pixel(10, 20) == Color(255, 0, 0));
    assert(bitmap.get_pixel(10, 23) == Color(255, 0, 0));
    assert(bitmap.get_pixel(10, 24) == Color::white());
}
