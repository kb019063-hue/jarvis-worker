// Phase 1283: row and row-group perimeter candidates, and the segments of
// one line divide where the crossing band ends. The band rectangles a
// resolved edge becomes reach outward over the perpendicular band local to
// that segment — not over the widest band anywhere on the line — and at a
// corner where a row's horizontal and vertical bands meet at equal width
// and origin the horizontal runs through. Every pixel below is Chromium
// 158.0.0's answer on the same page, taken through the shot probe.
TEST(row_perimeter_bands_measure_their_crossing) {
    using namespace litebird;

    const Color white{255, 255, 255, 255};
    const Color bg{255, 238, 136, 255};        // #ffee88
    const Color red{204, 34, 34, 255};         // #cc2222
    const Color blue{34, 68, 170, 255};        // #2244aa
    const Color green{0, 170, 0, 255};         // #00aa00
    const Color yellow{255, 204, 0, 255};      // #ffcc00
    const Color black{0, 0, 0, 255};
    const Color grey{136, 136, 136, 255};      // #888888

    // --- The row's own four sides (probe p2row) ----------------------------
    // Two rows: the first's top and left are 6px, the second's bottom and
    // right are 6px, every cell a 2px grey. Chromium: the red top keeps the
    // top-left corner square over the blue left (equal width, equal origin,
    // the horizontal runs through); the red top stops at x=108 because the
    // right line's band at this row is the 3px black, not the 6px yellow
    // further down; the yellow right starts at y=46 over the grey interior
    // line; the green bottom starts at x=18 for the same 3px reason.
    const std::string row_html = R"(
        <body style='margin:0'>
        <table id='rt' style='border-collapse:collapse;margin:16px;
              border:3px solid #000000'>
          <tr class='r0' style='border-top:6px solid #cc2222;
              border-left:6px solid #2244aa'>
            <td style='width:40px;height:24px;padding:0;
                border:2px solid #888888;background:#ffee88'></td>
            <td style='width:40px;height:24px;padding:0;
                border:2px solid #888888;background:#ffee88'></td></tr>
          <tr class='r1' style='border-bottom:6px solid #00aa00;
              border-right:6px solid #ffcc00'>
            <td style='width:40px;height:24px;padding:0;
                border:2px solid #888888;background:#ffee88'></td>
            <td style='width:40px;height:24px;padding:0;
                border:2px solid #888888;background:#ffee88'></td></tr>
        </table></body>
    )";
    auto row_doc = HtmlParser::parse(row_html);
    StyleResolver resolver;
    auto row_root = LayoutTree::build(row_doc, resolver, 240.0f, 160.0f);
    assert(row_root);
    BitmapRenderer row_bitmap(240, 160);
    row_bitmap.clear(white);
    row_bitmap.render(DisplayList::build(row_root));

    // The corner: the horizontal top band owns the square [16,22)x[16,22).
    assert(row_bitmap.get_pixel(18, 18) == red);
    assert(row_bitmap.get_pixel(18, 24) == blue);   // below the top band
    // The top band's right end: the crossing is row 0's 3px black side, so
    // the band reaches x=109 and paints through 108; x=109 stays unpainted.
    assert(row_bitmap.get_pixel(108, 18) == red);
    assert(row_bitmap.get_pixel(109, 18) == white);
    // The yellow right band runs through the grey interior line from y=46,
    // cutting the row-0 black side off at y=46.
    assert(row_bitmap.get_pixel(106, 45) == black);
    assert(row_bitmap.get_pixel(106, 46) == yellow);
    assert(row_bitmap.get_pixel(103, 46) == grey);  // grey clipped at x=104
    assert(row_bitmap.get_pixel(104, 46) == yellow);
    // The green bottom band starts at x=18: the left line's band at this
    // row is the 3px black, not the 6px blue above it.
    assert(row_bitmap.get_pixel(16, 72) == white);
    assert(row_bitmap.get_pixel(18, 72) == green);
    // The blue left band runs to y=47; row 1's black side starts at y=48.
    assert(row_bitmap.get_pixel(16, 46) == blue);
    assert(row_bitmap.get_pixel(18, 48) == black);

    // --- The interior column's own top segment (probe p5vend) --------------
    // The first column's cells carry 2px tops, the second's 6px blue tops
    // and a 3px green left. Chromium: the blue top segment starts at x=60 —
    // the interior line's far edge from its own side, so it runs over the
    // green — and the green interior band begins at y=26, under the blue.
    const std::string vend_html = R"(
        <body style='margin:0'>
        <table id='vt' style='border-collapse:collapse;margin:20px'>
          <tr><td class='a' style='width:40px;height:30px;padding:0;
                  background:#ffee88;border-top:2px solid #cc2222;
                  border-bottom:2px solid #cc2222'></td>
              <td style='width:40px;height:30px;padding:0;background:#ffee88;
                  border-top:6px solid #0000ff;border-bottom:6px solid #0000ff;
                  border-left:3px solid #00aa00'></td></tr>
          <tr><td class='a' style='width:40px;height:30px;padding:0;
                  background:#ffee88;border-top:2px solid #cc2222;
                  border-bottom:2px solid #cc2222'></td>
              <td style='width:40px;height:30px;padding:0;background:#ffee88;
                  border-top:6px solid #0000ff;border-bottom:6px solid #0000ff;
                  border-left:3px solid #00aa00'></td></tr>
        </table></body>
    )";
    auto vend_doc = HtmlParser::parse(vend_html);
    auto vend_root = LayoutTree::build(vend_doc, resolver, 240.0f, 160.0f);
    assert(vend_root);
    BitmapRenderer vend_bitmap(240, 160);
    vend_bitmap.clear(white);
    vend_bitmap.render(DisplayList::build(vend_root));
    const Color p5blue{0, 0, 255, 255};   // #0000ff
    // The blue top segment covers the interior line from x=60; the red 2px
    // segment of the first column paints only y=22..23.
    assert(vend_bitmap.get_pixel(59, 20) == white);
    assert(vend_bitmap.get_pixel(60, 20) == p5blue);
    assert(vend_bitmap.get_pixel(30, 23) == red);
    assert(vend_bitmap.get_pixel(30, 24) == bg);
    // The green interior band begins at y=26, below the blue it crosses.
    assert(vend_bitmap.get_pixel(61, 25) == p5blue);
    assert(vend_bitmap.get_pixel(61, 26) == green);

    // --- Adjacent top segments meet at the crossing (probe p7overlap) ------
    // Both cells' tops are 6px, the interior line is the second cell's 2px
    // green left: the segments divide at the crossing band's far edge from
    // the left segment — red through x=61, blue from x=62.
    const std::string over_html = R"(
        <body style='margin:0'>
        <table id='ot' style='border-collapse:collapse;margin:20px'>
          <tr><td style='width:40px;height:30px;padding:0;background:#ffee88;
                  border-top:6px solid #cc2222'></td>
              <td style='width:40px;height:30px;padding:0;background:#ffee88;
                  border-top:6px solid #0000ff;
                  border-left:2px solid #00aa00'></td></tr>
          <tr><td style='width:40px;height:30px;padding:0;background:#ffee88'></td>
              <td style='width:40px;height:30px;padding:0;background:#ffee88'></td></tr>
        </table></body>
    )";
    auto over_doc = HtmlParser::parse(over_html);
    auto over_root = LayoutTree::build(over_doc, resolver, 240.0f, 160.0f);
    assert(over_root);
    BitmapRenderer over_bitmap(240, 160);
    over_bitmap.clear(white);
    over_bitmap.render(DisplayList::build(over_root));
    assert(over_bitmap.get_pixel(50, 20) == red);
    assert(over_bitmap.get_pixel(61, 20) == red);
    assert(over_bitmap.get_pixel(62, 20) == p5blue);
    assert(over_bitmap.get_pixel(61, 26) == green);   // the 2px interior line
}
