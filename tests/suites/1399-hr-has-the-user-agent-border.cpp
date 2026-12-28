// Phase 1399, finding 1399: the HTML user-agent sheet gives `hr` a 1px inset
// border; the layout sheet used by painting did not. Pin the used border,
// zero-content box size, and the inset's two tones after the UA rule is added.
TEST(hr_has_the_standard_user_agent_border) {
    using namespace litebird;

    auto doc = HtmlParser::parse(R"HTML(<!doctype html>
<body id="body" style="margin:0;color:red">
  <hr id="rule" style="margin:0;width:40px">
</body>)HTML");
    auto hr = doc->get_element_by_id("rule");
    assert(hr);

    StyleResolver resolver;
    auto root = LayoutTree::build(doc, resolver, 100.0f, 40.0f);
    assert(root);
    assert(hr->has_layout_box());

    const ComputedStyle* hr_style = nullptr;
    std::function<void(const std::shared_ptr<LayoutBox>&)> find_style =
        [&](const std::shared_ptr<LayoutBox>& box) {
            if (!box || hr_style) return;
            if (box->node && box->node->is_element() &&
                box->node->as_element()->get_attribute("id") == "rule") {
                hr_style = box->style.get();
                return;
            }
            for (const auto& child : box->children) find_style(child);
        };
    find_style(root);
    assert(hr_style);

    // HTML's default rule is `border-style: inset; border-width: 1px;
    // color: gray`. The body deliberately has a different inherited color:
    // the hr's own UA color must win, and its border's initial currentColor
    // must resolve from that value.
    assert(hr_style->border_style.top == BorderStyle::Inset);
    assert(hr_style->border_style.right == BorderStyle::Inset);
    assert(hr_style->border_style.bottom == BorderStyle::Inset);
    assert(hr_style->border_style.left == BorderStyle::Inset);
    assert(hr_style->border_width.top == 1.0f);
    assert(hr_style->border_width.right == 1.0f);
    assert(hr_style->border_width.bottom == 1.0f);
    assert(hr_style->border_width.left == 1.0f);
    const auto is_gray = [](const Color& color) {
        return color.r == 128 && color.g == 128 && color.b == 128;
    };
    assert(is_gray(hr_style->color));
    assert(is_gray(hr_style->border_color.top));
    assert(is_gray(hr_style->border_color.right));
    assert(is_gray(hr_style->border_color.bottom));
    assert(is_gray(hr_style->border_color.left));

    const Rect box = hr->bounding_box();
    assert(box.width == 42.0f);
    assert(box.height == 2.0f);

    // The inset's top edge is halfway to black and its bottom edge halfway to
    // white (Phase 512). On `gray`, that is #404040 above #bfbfbf. Test the
    // middle of each edge so corner ownership is not part of this task.
    BitmapRenderer bitmap(100, 40);
    bitmap.clear(Color::white());
    bitmap.render(DisplayList::build(root));
    const int center_x = static_cast<int>(box.x + box.width / 2.0f);
    const int top_y = static_cast<int>(box.y);
    const int bottom_y = static_cast<int>(box.y + box.height - 1.0f);
    const Color top = bitmap.get_pixel(center_x, top_y);
    const Color bottom = bitmap.get_pixel(center_x, bottom_y);
    assert(top.r == 64 && top.g == 64 && top.b == 64);
    assert(bottom.r == 191 && bottom.g == 191 && bottom.b == 191);
}
