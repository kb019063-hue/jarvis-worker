// Phase 1696, finding 1696.
// A flex container paints its items in `order`-modified document order (CSS Flexbox 1
// section 5.4), the order Phase 1667 places them in. Two overlapping items share a
// 50px strip, and the one painted last is on top. Measured against Chromium 158.0.8127.0
// with elementFromPoint at the strip, in a 300px wide row `display:flex`, each item
// 50px wide with `margin-right:-50px`:
//   - row 1: `a1` red with `order:1`, then `b1` blue with `order:0`: `a1` is on top;
//   - row 2: `c2` red with no `order`, then `d2` blue with `order:-1`: `c2` is on top.
// The engine painted both rows in document order (blue on top); the check reads the
// display list, not the hit test, which this engine does not implement.
TEST(a_flex_container_paints_its_items_in_order) {
    using namespace litebird;

    const std::string html =
        "<!doctype html><html><body style=\"margin:0;font:16px/20px serif\">"
        "<div style=\"display:flex;width:300px;height:40px\">"
        "<div id=a1 style=\"order:1;width:50px;height:40px;margin-right:-50px;background:#ff0000\"></div>"
        "<div id=b1 style=\"order:0;width:50px;height:40px;margin-right:-50px;background:#0000ff\"></div>"
        "</div>"
        "<div style=\"display:flex;width:300px;height:40px\">"
        "<div id=c2 style=\"width:50px;height:40px;margin-right:-50px;background:#ff0000\"></div>"
        "<div id=d2 style=\"order:-1;width:50px;height:40px;margin-right:-50px;background:#0000ff\"></div>"
        "</div></body></html>";

    auto doc = HtmlParser::parse(html);
    assert(doc);
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 300.0f, 200.0f);
    auto root = LayoutTree::build(doc, resolver, 300.0f, 200.0f);
    assert(root);
    const DisplayList list = DisplayList::build(root);

    // The colour of the last rectangle painted at each row's top edge: the one on top.
    const auto top_at = [&](float y) {
        Color top{};
        bool any = false;
        for (const auto& cmd : list.commands()) {
            const auto* rect = std::get_if<DrawRectCommand>(&cmd);
            if (rect && rect->rect.x == 0.0f && rect->rect.y == y) {
                top = rect->color;
                any = true;
            }
        }
        assert(any);
        return top;
    };

    const Color red{255, 0, 0};
    const Color blue{0, 0, 255};
    const Color row1 = top_at(0.0f);
    const Color row2 = top_at(40.0f);
    if (row1 != red || row2 != red) {
        std::cerr << "top of row 1 is painted " << (row1 == red ? "red" : "blue")
                  << ", want red; top of row 2 is painted " << (row2 == red ? "red" : "blue")
                  << ", want red (Chromium 158)\n";
        assert(false);
    }
    (void)blue;
}
