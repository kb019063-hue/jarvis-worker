// Phase 1693: a hidden collapsed-border winner suppresses paint and takes no
// grid space, including on the table's outer perimeter.
TEST(collapsed_table_hidden_outer_border_takes_no_space) {
    using namespace litebird;

    const std::string html =
        "<!doctype html><html><head><style>"
        "html,body{margin:0;background:#fff}div{height:80px}"
        "table{border-collapse:collapse;border-spacing:0;table-layout:fixed;width:120px;"
        "border:0;border-top:6px solid #0000ff}"
        "td{width:120px;height:30px;padding:0;border:0;border-top:6px solid #ff0000;"
        "background:#ffee88}"
        "tbody.hidden{border-top:2px hidden}"
        "tbody.control{border-top:2px solid #00ff00}"
        "</style></head><body><div><table><tbody class='hidden'><tr><td></td></tr></tbody></table></div>"
        "<div><table><tbody class='control'><tr><td></td></tr></tbody></table></div></body></html>";
    auto document = HtmlParser::parse(html);
    auto resolver = DocumentStyles::build_resolver(
        *document, &document->stylesheet_cache(), 800.0f, 600.0f);
    auto root = LayoutTree::build(document, resolver, 800.0f, 600.0f);
    assert(root);

    BitmapRenderer bitmap(800, 600);
    bitmap.clear(Color::white());
    bitmap.render(DisplayList::build(root));
    const Color background{255, 238, 136, 255};
    const Color red{255, 0, 0, 255};

    // Chromium 158: the hidden row group suppresses both wider outer borders.
    // The cell background reaches y=0 and ends at y=29; the declared 2px
    // hidden width reserves no rows at y=30 or y=31.
    assert(bitmap.get_pixel(20, 0) == background);
    assert(bitmap.get_pixel(20, 29) == background);
    assert(bitmap.get_pixel(20, 30) == Color::white());
    assert(bitmap.get_pixel(20, 31) == Color::white());

    // The otherwise identical solid control keeps its six-pixel red band and
    // its thirty-pixel cell, so the test distinguishes suppression from a
    // missing table or a missing cell background.
    assert(bitmap.get_pixel(20, 80) == red);
    assert(bitmap.get_pixel(20, 85) == red);
    assert(bitmap.get_pixel(20, 86) == background);
    assert(bitmap.get_pixel(20, 115) == background);
    assert(bitmap.get_pixel(20, 116) == Color::white());
}
