// Phase 929, finding 929: CSS 2.1 §10.3.3 resolves an over-constrained
// in-flow block using its containing block's direction, and §17.5.2 lays the
// first table column on the inline-start side. These checks cover both `dir`
// and the CSS direction property, fixed margins, a child whose own direction
// differs from its containing block, and separated-table column spacing.
TEST(rtl_block_margins_and_table_columns_follow_containing_direction) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        document.body.style.margin = '0';
        document.body.innerHTML =
            '<div id="dir-attribute" dir="rtl" style="width:800px">' +
              '<div id="attribute-width" style="width:50px;height:10px"></div>' +
              '<div id="attribute-margins" style="direction:ltr;width:50px;height:10px;margin-left:20px;margin-right:30px"></div>' +
            '</div>' +
            '<div id="dir-style" style="direction:rtl;width:800px">' +
              '<div id="style-width" style="width:50px;height:10px"></div>' +
            '</div>' +
            '<div id="dir-ltr" style="direction:ltr;width:800px">' +
              '<div id="ltr-width" style="width:50px;height:10px"></div>' +
              '<div id="ltr-margins" style="width:50px;height:10px;margin-left:20px;margin-right:30px"></div>' +
            '</div>' +
            '<table id="table-rtl" dir="rtl" style="border-collapse:separate;border-spacing:2px;margin:0">' +
              '<tr><td id="rtl-first" style="width:50px;height:10px;padding:0;border:0"></td>' +
              '<td id="rtl-second" style="width:50px;height:10px;padding:0;border:0"></td></tr>' +
            '</table>' +
            '<table id="table-ltr" style="direction:ltr;border-collapse:separate;border-spacing:2px;margin:0">' +
              '<tr><td id="ltr-first" style="width:50px;height:10px;padding:0;border:0"></td>' +
              '<td id="ltr-second" style="width:50px;height:10px;padding:0;border:0"></td></tr>' +
            '</table>' +
            '<table id="table-rtl-style" style="direction:rtl;border-collapse:separate;border-spacing:2px;margin:0">' +
              '<tr><td id="rtl-style-first" style="width:50px;height:10px;padding:0;border:0"></td>' +
              '<td id="rtl-style-second" style="width:50px;height:10px;padding:0;border:0"></td></tr>' +
            '</table>';

        var failures = [];
        function eq(name, actual, expected) {
            if (Math.abs(actual - expected) > 0.02) {
                failures.push(name + ': got ' + actual + ', expected ' + expected);
            }
        }
        function left(id) {
            return document.getElementById(id).getBoundingClientRect().left;
        }

        // The over-constrained margin is assigned to the left in RTL. The
        // child's own `direction:ltr` must not override the containing block.
        eq('dir attribute width', left('attribute-width'), 750);
        eq('CSS direction width', left('style-width'), 750);
        eq('RTL uses containing direction for fixed margins', left('attribute-margins'), 720);

        // LTR remains left-aligned, and the fixed left margin stays specified.
        eq('LTR width control', left('ltr-width'), 0);
        eq('LTR margin control', left('ltr-margins'), 20);

        // In RTL the first source column is at the right; the 2px outside and
        // inter-column gaps remain symmetric. LTR retains source order.
        eq('RTL first cell', left('rtl-first'), 54);
        eq('RTL second cell', left('rtl-second'), 2);
        eq('LTR first cell', left('ltr-first'), 2);
        eq('LTR second cell', left('ltr-second'), 54);
        eq('CSS direction RTL first cell', left('rtl-style-first'), 54);
        eq('CSS direction RTL second cell', left('rtl-style-second'), 2);
        window.__failures = failures.join('\n');
    )JS");

    const std::string failures = js.eval("window.__failures").to_string();
    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());

    auto collapsed_document = HtmlParser::parse(
        "<body style='margin:0'><table dir='rtl' style='border-collapse:collapse;"
        "border:4px solid #00ff00'><tr>"
        "<td id='collapsed-rtl-first' style='width:40px;height:20px;padding:0;"
        "border:2px solid #ff0000;border-left-width:6px'></td>"
        "<td id='collapsed-rtl-second' style='width:40px;height:20px;padding:0;"
        "border:2px solid #0000ff'></td>"
        "</tr></table></body>");
    StyleResolver resolver;
    auto collapsed_root = LayoutTree::build(collapsed_document, resolver, 120.0f, 80.0f);
    auto find_box = [&](auto&& self, const std::shared_ptr<LayoutBox>& box,
                        const std::string& id) -> std::shared_ptr<LayoutBox> {
        if (!box) return nullptr;
        if (box->node && box->node->is_element() &&
            box->node->as_element()->get_attribute("id") == id) {
            return box;
        }
        for (const auto& child : box->children) {
            if (auto found = self(self, child, id)) return found;
        }
        return nullptr;
    };
    const auto collapsed_first = find_box(find_box, collapsed_root, "collapsed-rtl-first");
    const auto collapsed_second = find_box(find_box, collapsed_root, "collapsed-rtl-second");
    assert(collapsed_first && collapsed_second);
    assert(collapsed_first->border_override && collapsed_second->border_override);
    assert(collapsed_first->border_override->right == 4.0f);
    assert(collapsed_first->border_paint_override.colors.right == Color(0, 255, 0));
    assert(collapsed_second->border_override->left == 4.0f);
    assert(collapsed_second->border_paint_override.colors.left == Color(0, 255, 0));
    assert(collapsed_first->border_override->left == 6.0f);
    assert(collapsed_first->border_paint_override.colors.left == Color(255, 0, 0));
    assert(collapsed_second->border_override->right == 6.0f);
    assert(collapsed_second->border_paint_override.colors.right == Color(255, 0, 0));
}
