// CSS flex growth freezes maximum-clamped items and redistributes their share.
// Content-box widths were independently measured with Chromium 158.
TEST(flex_growth_honors_maximums) {
    using namespace litebird;
    auto test = [](const std::string& styles, const std::vector<float>& expected,
                   const std::string& container = "") {
        std::string html = "<!doctype html><body style='margin:0'><div style='display:flex;width:400px;height:10px;" + container + "'>";
        size_t start = 0;
        while (start <= styles.size()) {
            size_t end = styles.find('|', start);
            if (end == std::string::npos) end = styles.size();
            html += "<div style='height:10px;min-width:0;flex:1 1 0;" + styles.substr(start, end-start) + "'></div>";
            start = end + 1;
        }
        auto doc = HtmlParser::parse(html + "</div></body>");
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        std::vector<LayoutBox*> stack{root.get()};
        LayoutBox* flex = nullptr;
        while (!stack.empty()) {
            auto* box = stack.back(); stack.pop_back();
            if (box->box_type == BoxType::FlexNode) { assert(!flex); flex = box; }
            for (auto& child : box->children) stack.push_back(child.get());
        }
        assert(flex && flex->children.size() == expected.size());
        for (size_t i = 0; i < expected.size(); ++i)
            assert(std::abs(flex->children[i]->dimensions.content.width - expected[i]) < 0.02f);
    };
    test("max-width:100px|", {100,300});
    test("max-width:50px|max-width:100px|", {50,100,250});
    test("max-width:100px|max-width:150px", {100,150});
    test("flex-grow:2;max-width:100px|flex-grow:1", {100,290}, "gap:10px");
    test("flex-grow:.25;max-width:30px|flex-grow:.25", {30,100});
    test("flex-basis:200px;max-width:100px|", {100,300});
    test("min-width:150px|", {200,200});
    test("box-sizing:border-box;padding:10px;border:5px solid;max-width:100px|", {70,300});
    // The first cap freezes in round one; the second is only reached after
    // its share has been redistributed. Min-width wins over a smaller max.
    test("max-width:50px|max-width:140px|", {50,140,210});
    test("min-width:160px;max-width:80px|", {160,240});
    test("flex-grow:0;flex-basis:50px;max-width:30px|flex-grow:0;flex-basis:50px", {30,50});
    test("flex-basis:150px;max-width:160px|flex-basis:150px|flex-basis:150px",
         {160,230,400}, "flex-wrap:wrap;gap:10px");

}
