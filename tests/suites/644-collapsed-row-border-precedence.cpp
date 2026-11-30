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

    // Style outranks origin after equal widths: the lower-origin row's double
    // style beats the cell's solid style, and its color/style reach the cell.
    const std::string style_html =
        "<body style='margin:0'><table style='border-collapse:collapse'>"
        "<tr id='style-row' style='border-bottom:6px double #00ff00'>"
        "<td id='style-cell' style='width:40px;height:20px;padding:0;"
        "border-bottom:6px solid #ff0000'></td></tr>"
        "<tr><td style='width:40px;height:20px;padding:0'></td></tr>"
        "</table></body>";
    auto style_document = HtmlParser::parse(style_html);
    auto style_root = LayoutTree::build(style_document, resolver, 160.0f, 100.0f);
    assert(style_root);
    std::shared_ptr<LayoutBox> style_row;
    std::shared_ptr<LayoutBox> style_cell;
    std::function<void(const std::shared_ptr<LayoutBox>&)> find_style_boxes =
        [&](const std::shared_ptr<LayoutBox>& box) {
            if (!box) return;
            if (box->node && box->node->is_element()) {
                const auto id = box->node->as_element()->get_attribute("id");
                if (id == "style-row") style_row = box;
                if (id == "style-cell") style_cell = box;
            }
            for (const auto& child : box->children) find_style_boxes(child);
        };
    find_style_boxes(style_root);
    assert(style_row && style_cell);
    assert(style_cell->border_override && style_cell->border_override->bottom == 6.0f);
    assert(style_cell->border_paint_override.styles.bottom == BorderStyle::Double);
    assert(style_cell->border_paint_override.colors.bottom == Color(0, 255, 0));
    assert(style_row->border_override && style_row->border_override->bottom == 0.0f);
}
