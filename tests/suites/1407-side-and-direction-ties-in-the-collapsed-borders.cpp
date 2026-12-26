// Phase 1407: side/direction ties in the collapsed borders are the edge
// grid's own question. Where two bands of equal width, style and box meet,
// Chromium's TableCollapsedEdge finds a tie and the edge grid's paint order
// decides the square: for each row line the vertical edges in column order
// interleaved with that line's horizontal segments, so the vertical band
// paints after the segment to its left and before the one to its right.
// Measured against Chromium 158.0.0 (probes T1-T6, P1-P5, zero differing
// pixels): at the table's leading edge the horizontal band covers the tie,
// at the trailing edge the vertical band does, an interior crossing keeps
// the vertical band running through the line when it wins the joints by
// box order, and direction:rtl mirrors which physical corner is leading.
// The two reftests tests/render/reftests.json added hold the pixels:
// collapsed_table_corner_ties_follow_the_edge_grid_order and
// collapsed_table_vertical_band_runs_through_the_row_top_at_the_crossing.
TEST(side_and_direction_ties_in_the_collapsed_borders) {
    using namespace litebird;

    const Color black{0, 0, 0, 255};
    const Color red{255, 0, 0, 255};
    const Color green{0, 128, 0, 255};
    const Color white{255, 255, 255, 255};
    auto covers = [](const Rect& r, float x, float y) {
        return r.x <= x && x < r.x + r.width && r.y <= y && y < r.y + r.height;
    };
    StyleResolver resolver;

    // --- The corner ties: same box, opposite edges, grid order ------------
    // Two cells, both tops red, the outer sides black. Each corner is one
    // box's two edges meeting, so CompareForPaint ties and the grid order
    // paints the vertical band last at the trailing edge (black square)
    // and last-before-the-horizontal at the leading edge (red square).
    const std::string corner_html = R"(
        <body style='margin:0'>
        <table id='t' style='border-collapse:collapse;width:204px;
              table-layout:fixed'>
          <colgroup><col style='width:100px'></colgroup>
          <tr><td style='height:40px;padding:0;
                border-top:4px solid #ff0000;
                border-left:4px solid #000000'></td>
              <td style='height:40px;padding:0;
                border-top:4px solid #ff0000;
                border-right:4px solid #000000'></td></tr>
        </table></body>
    )";
    auto corner_doc = HtmlParser::parse(corner_html);
    auto corner_root = LayoutTree::build(corner_doc, resolver, 240.0f, 120.0f);
    assert(corner_root);
    auto corner_table = find_box_by_id(corner_root, "t");
    assert(corner_table);

    // The trailing vertical band reaches up over the corner square; its
    // rectangle starts at the top line's edge minus the crossing half.
    auto bands = LayoutBox::collapsed_bands_of(corner_table.get());
    assert(bands && bands->size() == 4);
    bool trailing_v_covers = false;
    for (const auto& band : *bands) {
        if (band.vertical && band.color == black && covers(band.rect, 201, 2))
            trailing_v_covers = true;
    }
    assert(trailing_v_covers);

    BitmapRenderer corner_bitmap(240, 120);
    corner_bitmap.clear(white);
    corner_bitmap.render(DisplayList::build(corner_root));
    // The leading corner square is the horizontal band, the trailing one
    // the vertical band — Chromium identical (probe T3/T1).
    assert(corner_bitmap.get_pixel(2, 2) == red);
    assert(corner_bitmap.get_pixel(0, 6) == black);
    assert(corner_bitmap.get_pixel(201, 2) == black);
    assert(corner_bitmap.get_pixel(203, 6) == black);
    assert(corner_bitmap.get_pixel(150, 2) == red);
    assert(corner_bitmap.get_pixel(150, 8) == white);

    // --- direction:rtl mirrors which physical corner is leading -----------
    // The grid's first column is the rightmost in RTL, so the tie now goes
    // the other way round: red at the physical right, black at the left.
    const std::string rtl_html = R"(
        <body style='margin:0'>
        <table id='rt' style='border-collapse:collapse;width:204px;
              table-layout:fixed;direction:rtl'>
          <colgroup><col style='width:100px'></colgroup>
          <tr><td style='height:40px;padding:0;
                border-top:4px solid #ff0000;
                border-right:4px solid #000000'></td>
              <td style='height:40px;padding:0;
                border-top:4px solid #ff0000;
                border-left:4px solid #000000'></td></tr>
        </table></body>
    )";
    auto rtl_doc = HtmlParser::parse(rtl_html);
    auto rtl_root = LayoutTree::build(rtl_doc, resolver, 240.0f, 120.0f);
    assert(rtl_root);
    BitmapRenderer rtl_bitmap(240, 120);
    rtl_bitmap.clear(white);
    rtl_bitmap.render(DisplayList::build(rtl_root));
    assert(rtl_bitmap.get_pixel(1, 2) == black);
    assert(rtl_bitmap.get_pixel(0, 6) == black);
    assert(rtl_bitmap.get_pixel(201, 2) == red);
    assert(rtl_bitmap.get_pixel(203, 6) == black);
    assert(rtl_bitmap.get_pixel(150, 2) == red);

    // --- The interior crossing won by box order ---------------------------
    // Two rows, each row's top green 6px, the right cells' left red 6px.
    // At the interior crossing the vertical band wins both joints by box
    // order (the row element precedes its cell in the tree), so it runs
    // through the line while the row's top stops at its edges — Chromium
    // identical (probe P2/P3).
    const std::string cross_html = R"(
        <body style='margin:0'>
        <table id='x' style='border-collapse:collapse;width:200px;
              table-layout:fixed'>
          <colgroup><col style='width:100px'></colgroup>
          <tr style='border-top:6px solid #008000'>
            <td style='height:40px;padding:0'></td>
            <td style='height:40px;padding:0;
                border-left:6px solid #ff0000'></td></tr>
          <tr style='border-top:6px solid #008000'>
            <td style='height:40px;padding:0'></td>
            <td style='height:40px;padding:0;
                border-left:6px solid #ff0000'></td></tr>
        </table></body>
    )";
    auto cross_doc = HtmlParser::parse(cross_html);
    auto cross_root = LayoutTree::build(cross_doc, resolver, 240.0f, 120.0f);
    assert(cross_root);
    BitmapRenderer cross_bitmap(240, 120);
    cross_bitmap.clear(white);
    cross_bitmap.render(DisplayList::build(cross_root));
    assert(cross_bitmap.get_pixel(99, 50) == red);
    assert(cross_bitmap.get_pixel(96, 50) == green);
    assert(cross_bitmap.get_pixel(104, 50) == green);
    assert(cross_bitmap.get_pixel(99, 44) == red);
    assert(cross_bitmap.get_pixel(99, 56) == red);
}
