// Phase 1667, finding 1667.
// The flex items of a row are placed in `order`-modified document order
// (CSS Flexbox 1 §5.4), and `row-reverse` reverses that list. Measured against
// Chromium 158.0.8127.0 in a 300px wide row `display:flex` of `div`s, each
// `height:10px`, in a `16px/20px serif` body, as the browser has them:
//   - `order:2` 50px then `order:1` 30px: the 50px item is at x=30 and the
//     30px item at x=0;
//   - `order:1` 50px, `order:1` 30px, then a plain 20px: 20, 70, 0;
//   - `row-reverse`, `order:-1` 50px, a plain 30px, `order:1` 20px: 250, 220, 200.
TEST(a_flex_container_places_its_items_in_document_order) {
    using namespace litebird;

    struct Item { std::string id; float left; };
    struct Case { std::string html; std::vector<Item> items; };
    const Case cases[] = {
        {"<div id=f style=\"display:flex;width:300px\"><div id=a style=\"order:2;width:50px;height:10px\"></div><div id=b style=\"order:1;width:30px;height:10px\"></div></div>",
         {{"a", 30}, {"b", 0}}},
        {"<div id=f style=\"display:flex;width:300px\"><div id=a style=\"order:1;width:50px;height:10px\"></div><div id=b style=\"order:1;width:30px;height:10px\"></div><div id=c style=\"width:20px;height:10px\"></div></div>",
         {{"a", 20}, {"b", 70}, {"c", 0}}},
        {"<div id=f style=\"display:flex;width:300px;flex-direction:row-reverse\"><div id=a style=\"order:-1;width:50px;height:10px\"></div><div id=b style=\"width:30px;height:10px\"></div><div id=c style=\"order:1;width:20px;height:10px\"></div></div>",
         {{"a", 250}, {"b", 220}, {"c", 200}}},
    };

    for (const Case& c : cases) {
        TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
        const std::string source =
            "<!doctype html>\n<style>body { margin: 0; font: 16px/20px serif; }</style>\n" +
            c.html + "\n</body></html>";
        page.load(source.c_str());

        for (const Item& item : c.items) {
            const std::string script =
                "document.getElementById('" + item.id + "').getBoundingClientRect().left";
            const float left = page.js.eval(script.c_str()).to_number();
            if (left < item.left - 0.01f || left > item.left + 0.01f) {
                std::cerr << "item " << item.id << " is at x=" << left << ", want x=" << item.left
                          << " in: " << c.html << "\n";
                assert(false);
            }
        }
    }
}
