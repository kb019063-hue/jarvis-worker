// Phase 1546, finding 1546 (its second suite).
// Phase 1546, the second round (the landing session's trial, Virel, 28 December
// 2026, against Chromium 158.0.8127.0): the first item is the first in
// order-modified order, `row-reverse` takes it from the end, and an item that
// participates in baseline alignment (`align-self: baseline`) gives the box its
// baseline. Measured with a `X` inline-block before the box, on the line of a
// `16px/20px sans-serif` body, as the browser has them:
//   - `order:2` 28px then `order:1` 12px: the box is 1px below the `X`'s top,
//     20px high (the first item is the 12px one);
//   - the same two in `row-reverse`: 1px below, 20px high;
//   - `align-self:flex-end` 14px then `align-self:baseline` with 18px padding:
//     18px above the `X`'s top, 38px high (the baseline item decides).
TEST(an_inline_flex_box_takes_its_baseline_from_its_first_item_in_order) {
    using namespace litebird;

    struct Case { std::string html; float dy; float box_height; };
    const Case cases[] = {
        {"<span id=x style=\"display:inline-flex\"><span style=\"order:2;font-size:28px\">A</span><span style=\"order:1;font-size:12px\">B</span></span>", 1, 20},
        {"<span id=x style=\"display:inline-flex;flex-direction:row-reverse\"><span style=\"font-size:28px\">A</span><span style=\"font-size:12px\">B</span></span>", 1, 20},
        {"<span id=x style=\"display:inline-flex\"><span style=\"align-self:flex-end;height:14px\">A</span><span style=\"align-self:baseline;padding-top:18px\">B</span></span>", -18, 38},
    };

    for (const Case& c : cases) {
        TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
        const std::string source =
            "<!doctype html>\n<style>body { margin: 0; font: 16px/20px sans-serif; }</style>\n"
            "<div id=c style=\"line-height:20px\"><span id=ref style=\"display:inline-block\">X</span>" + c.html + "</div>\n"
            "</body></html>";
        page.load(source.c_str());

        const float ref_top = page.js.eval("document.getElementById('ref').getBoundingClientRect().top").to_number();
        const float box_top = page.js.eval("document.getElementById('x').getBoundingClientRect().top").to_number();
        const float box_h = page.js.eval("document.getElementById('x').getBoundingClientRect().height").to_number();
        const float dy = box_top - ref_top;
        if (dy < c.dy - 0.01f || dy > c.dy + 0.01f) {
            std::cerr << "box is " << dy << "px from the X's top, want " << c.dy << "px in: " << c.html << "\n";
            assert(false);
        }
        if (box_h < c.box_height - 0.01f || box_h > c.box_height + 0.01f) {
            std::cerr << "box height " << box_h << "px, want " << c.box_height << "px in: " << c.html << "\n";
            assert(false);
        }
    }
}
