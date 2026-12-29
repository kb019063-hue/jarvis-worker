// Phase 1554, finding 1554: a flex or grid item declared `inline-block`
// is blockified; it must keep the width its container assigned, and center
// text in that width rather than in a second shrink-to-fit box.
TEST(rust_book_flex_title_keeps_its_assigned_width) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html><meta charset="utf-8"><style>
html,body{margin:0;font:20px/40px monospace}
.bar{display:flex;width:400px;flex-wrap:wrap}
.left,.right{width:100px;height:40px;flex:0 0 100px}
.title{display:inline-block;font:inherit;font-weight:200;text-align:center;margin:0;flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.fixed{flex:0 0 auto}.declared{width:120px}.shrink{flex:0 1 auto;width:400px}
.rowreverse{flex-direction:row-reverse}.plain{display:inline-block}
.column{display:flex;flex-direction:column;width:400px}.column .title{flex:none}.notstretch{align-items:flex-start}
.grid{display:grid;grid-template-columns:100px 1fr 100px;width:400px}.grid .title{width:auto}.grid .left,.grid .right{width:auto}
.box{box-sizing:border-box;padding:0 10px;border-left:2px solid;border-right:2px solid}
.auto{flex:1 1 auto}.zero{flex:1 1 0}
</style>
<div class=bar><div class=left></div><h1 id=grow class=title>TITLE</h1><div class=right></div></div>
<div class=bar><div class=left></div><h1 id=fixed class="title fixed">TITLE</h1><div class=right></div></div>
<div class=bar><div class=left></div><h1 id=declared class="title declared">TITLE</h1><div class=right></div></div>
<div class=bar style="flex-wrap:nowrap"><div class=left></div><h1 id=shrink class="title shrink">TITLE</h1><div class=right></div></div>
<div class="bar rowreverse"><div class=left></div><h1 id=reverse class=title>TITLE</h1><div class=right></div></div>
<div><h1 id=plain class="title plain">TITLE</h1></div>
<div class=column><h1 id=column class=title>TITLE</h1></div>
<div class="column notstretch"><h1 id=notstretch class=title>TITLE</h1></div>
<div class=grid><div class=left></div><h1 id=grid class=title>TITLE</h1><div class=right></div></div>
<div class=bar><div class=left></div><h1 id=box class="title box">TITLE</h1><div class=right></div></div>
<div class=bar><div class=left></div><h1 id=auto class="title auto">TITLE</h1><div class=right></div></div>
<div class=bar><div class=left></div><h1 id=zero class="title zero">TITLE</h1><div class=right></div></div>
)HTML";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    auto doc = HtmlParser::parse(PAGE);
    auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
    auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
    assert(root);

    auto find = [&](const char* id) -> std::shared_ptr<LayoutBox> {
        std::shared_ptr<LayoutBox> found;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& box) {
                if (!box || found) return;
                if (box->node && box->node->is_element() &&
                    box->node->as_element()->get_attribute("id") == id) {
                    found = box;
                    return;
                }
                for (const auto& child : box->children) walk(child);
            };
        walk(root);
        assert(found);
        return found;
    };
    auto near = [](float got, float want) { return std::fabs(got - want) < 0.1f; };
    auto text = [&](const std::shared_ptr<LayoutBox>& box) -> Rect {
        assert(box->line_boxes.size() == 1);
        for (const auto& f : box->line_boxes[0].fragments) {
            if (f.is_text && f.text == "TITLE") return f.rect;
        }
        assert(false && "title text has no line fragment");
        return {};
    };
    auto check = [&](const char* id, float x, float width, float text_x) {
        auto box = find(id);
        auto el = doc->get_element_by_id(id);
        assert(el && el->has_layout_box());
        assert(near(el->bounding_box().x, x));
        assert(near(el->bounding_box().width, width));
        assert(near(box->dimensions.content.x, x + box->dimensions.border.left + box->dimensions.padding.left));
        assert(near(text(box).x, text_x));
        // Chromium 158: TITLE in monospace at 20px is 60.21875px; both
        // line fragments and Range use that advance in Litebird, while the
        // intrinsic box rounds to 60.205px.
        assert(near(text(box).width, 60.21875f));
        const auto js = page.js.eval(std::string("(function(){var el=document.getElementById('") +
            id + "'),r=el.getBoundingClientRect(),range=document.createRange();range.selectNodeContents(el);"
            "var t=range.getBoundingClientRect();return Math.abs(r.x-(" + std::to_string(x) +
            "))<0.05&&Math.abs(r.width-(" + std::to_string(width) + "))<0.05&&"
            "Math.abs(t.x-(" + std::to_string(text_x) + "))<0.05;})()");
        assert(js.to_string() == "true");
    };

    // The Rust Book's `.menu-title` is `inline-block; flex:1; text-align:center`.
    // The flex line gives it 200px, not the 60px width of its text.
    check("grow", 100, 200, 169.915f);
    check("declared", 100, 200, 169.915f);
    check("shrink", 100, 200, 169.915f);
    check("reverse", 100, 200, 169.915f);
    check("auto", 100, 200, 169.915f);
    check("zero", 100, 200, 169.915f);
    check("box", 100, 200, 169.915f);

    // The flex item is still intrinsic when it does not grow; ordinary inline
    // blocks and a column item not stretched keep their shrink-to-fit width.
    check("fixed", 100, 60.205f, 100);
    check("plain", 0, 60.205f, 0);
    check("notstretch", 0, 60.205f, 0);
    check("column", 0, 400, 169.915f);
    check("grid", 100, 200, 169.915f);
}
