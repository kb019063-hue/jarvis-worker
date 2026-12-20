// Phase 1210, finding 1210: collapsed-table border origins are measured.
// The resolver ranks cell over row over row-group over column over
// column-group over table at equal width and style, ties fall to tree order,
// every resolved edge becomes one band rectangle in the table's paint list,
// and the table's own outer border is reserved as a half it never paints.
// The cells keep the resolved widths and styles for geometry while their own
// DrawBorder is neutralised (styles all None, edge colours intact), so no
// box's chrome eats a band another origin owns. Verified against Chromium
// 158.0.0 through the four reftests of tests/render/reftests.json this phase
// added: the corner keeps the cell's red under a row's green top, adjacent
// top segments meet at the crossing band's far edge, an uncovered perimeter
// segment paints the table's band, and a row's top band covers a column's
// corner.
TEST(collapsed_table_border_origins_are_measured) {
    using namespace litebird;

    // --- The origin ladder reaches the table, and the reserve ---------------
    // The table's black 6px border, a column's red 6px right border, one cell
    // covering the first column only: on the vertical sides the column beats
    // the table at equal width, the uncovered top segment resolves to the
    // table, and every outer side keeps only its outside half in the table's
    // box while its styles go None.
    const std::string ladder_html = R"(
        <body style='margin:0'>
        <table id='t' style='border-collapse:collapse;width:200px;
              table-layout:fixed;border:6px solid #000000'>
          <colgroup><col style='width:100px;border-right:6px solid #ff0000'>
                    <col style='width:100px;border-right:6px solid #ff0000'></colgroup>
          <tr><td id='c' style='height:60px;padding:0'></td></tr>
        </table></body>
    )";
    auto ladder_doc = HtmlParser::parse(ladder_html);
    StyleResolver resolver;
    auto ladder_root = LayoutTree::build(ladder_doc, resolver, 240.0f, 120.0f);
    assert(ladder_root);
    auto table = find_box_by_id(ladder_root, "t");
    auto cell = find_box_by_id(ladder_root, "c");
    assert(table && cell);

    // The grid is the declared 200px; the box is the grid plus the two
    // reserved outside halves of 6px/2 each: 206.
    assert(table->dimensions.border_box().width == 206.0f);
    assert(table->dimensions.content.width == 200.0f);
    // Each outer side reserves its winner's half and paints nothing itself.
    assert(table->dimensions.border.top == 3.0f);
    assert(table->dimensions.border.left == 3.0f);
    assert(table->dimensions.border.right == 3.0f);
    assert(table->border_paint_override.styles.top == BorderStyle::None);
    assert(table->border_paint_override.styles.left == BorderStyle::None);
    assert(table->border_paint_override.styles.right == BorderStyle::None);

    // The bands are the table's, and they carry the pixels Chromium paints:
    // the table's black over the segment no cell touches, the column's red
    // crossing the top and owning the right side at equal width.
    auto bands = LayoutBox::collapsed_bands_of(table.get());
    assert(bands && !bands->empty());
    const Color black{0, 0, 0, 255};
    const Color red{255, 0, 0, 255};
    const Color white{255, 255, 255, 255};
    auto covers = [](const Rect& r, float x, float y) {
        return r.x <= x && x < r.x + r.width && r.y <= y && y < r.y + r.height;
    };
    bool top_black = false, cross_red = false, right_red = false;
    for (const auto& band : *bands) {
        if (!band.vertical && band.color == black && covers(band.rect, 150, 2))
            top_black = true;
        if (band.vertical && band.color == red && covers(band.rect, 102, 2))
            cross_red = true;
        if (band.vertical && band.color == red && covers(band.rect, 202, 40))
            right_red = true;
    }
    assert(top_black);
    assert(cross_red);
    assert(right_red);

    // The painted page is that same model, pixel for pixel.
    BitmapRenderer ladder_bitmap(240, 120);
    ladder_bitmap.clear(white);
    ladder_bitmap.render(DisplayList::build(ladder_root));
    assert(ladder_bitmap.get_pixel(150, 2) == black);   // uncovered top = table
    assert(ladder_bitmap.get_pixel(102, 2) == red);     // column crosses it
    assert(ladder_bitmap.get_pixel(202, 40) == red);    // column owns the side
    assert(ladder_bitmap.get_pixel(2, 40) == black);    // table owns the left
    assert(ladder_bitmap.get_pixel(50, 40) == white);   // interior unpainted

    // --- The cells keep the resolution but paint no chrome ------------------
    // The cell's own box carries the resolved widths and styles suites 543
    // and table-completeness read, is marked band-owned, and its DrawBorder
    // survives in the list with the winner's colours but all-None styles.
    assert(cell->border_override);
    assert(cell->collapsed_border_owned);
    assert(cell->border_paint_override.colors.right == red);
    auto ladder_list = DisplayList::build(ladder_root);
    bool owned_command_seen = false;
    for (const auto& cmd : ladder_list.commands()) {
        const auto* border = std::get_if<DrawBorderCommand>(&cmd);
        if (!border || !border->edge_colors) continue;
        const Rect cell_box = cell->dimensions.border_box();
        if (border->rect.x != cell_box.x || border->rect.width != cell_box.width)
            continue;
        owned_command_seen = true;
        assert(border->styles.top == BorderStyle::None);
        assert(border->styles.bottom == BorderStyle::None);
        assert(border->styles.left == BorderStyle::None);
        assert(border->styles.right == BorderStyle::None);
        assert(border->edge_colors->right == red);
    }
    assert(owned_command_seen);

    // --- The corners: descendant over ancestor, row over column ------------
    // Chromium's answers, reftest-measured: the cell's red left band keeps the
    // corner square over its row's green top, while a row's green top covers
    // a column's red corner because columns paint before rows.
    const std::string corner_html = R"(
        <body style='margin:0'>
        <table id='ct' style='border-collapse:collapse;width:200px;
              table-layout:fixed'>
          <colgroup><col style='width:100px'></colgroup>
          <tr id='cr' style='border-top:6px solid #008000'>
            <td id='cc' style='height:60px;padding:0;
                border-left:6px solid #ff0000'></td>
            <td style='height:60px;padding:0'></td></tr>
        </table></body>
    )";
    auto corner_doc = HtmlParser::parse(corner_html);
    auto corner_root = LayoutTree::build(corner_doc, resolver, 240.0f, 120.0f);
    assert(corner_root);
    BitmapRenderer corner_bitmap(240, 120);
    corner_bitmap.clear(white);
    corner_bitmap.render(DisplayList::build(corner_root));
    const Color green{0, 128, 0, 255};
    // The descendant cell's band paints after its ancestor row's: red corner.
    assert(corner_bitmap.get_pixel(2, 2) == red);
    assert(corner_bitmap.get_pixel(6, 2) == green);
    assert(corner_bitmap.get_pixel(2, 30) == red);

    const std::string col_html = R"(
        <body style='margin:0'>
        <table id='xt' style='border-collapse:collapse;width:200px;
              table-layout:fixed'>
          <colgroup><col style='width:100px;border-left:6px solid #ff0000'>
                    <col style='width:100px'></colgroup>
          <tr style='border-top:6px solid #008000'>
            <td style='height:60px;padding:0'></td>
            <td style='height:60px;padding:0'></td></tr>
        </table></body>
    )";
    auto col_doc = HtmlParser::parse(col_html);
    auto col_root = LayoutTree::build(col_doc, resolver, 240.0f, 120.0f);
    assert(col_root);
    BitmapRenderer col_bitmap(240, 120);
    col_bitmap.clear(white);
    col_bitmap.render(DisplayList::build(col_root));
    // Columns paint before rows: the row's green keeps the corner square and
    // the column's red band begins below it.
    assert(col_bitmap.get_pixel(2, 2) == green);
    assert(col_bitmap.get_pixel(150, 2) == green);
    assert(col_bitmap.get_pixel(2, 6) == red);
    assert(col_bitmap.get_pixel(2, 30) == red);
    assert(col_bitmap.get_pixel(30, 6) == white);
}
