// Phase 1481: the resolver's user-agent sheet carried an invented
// `body { color: #222222; }` — Chromium's user-agent sheet sets no colour at
// all, so the browser's body text and every `currentcolor` edge answer the
// initial black. The object model's own sheet has no such rule, so
// `getComputedStyle` answered `rgb(0, 0, 0)` while the paint drew `#222222`:
// one engine, two cascades, two colours, and the painted one was the wrong
// one. Measured on 28 December 2026 against Chromium 158.0.0
// (`build/reference`) on the page of the first block below — the ring
// painted `(34, 34, 34)` here and `(0, 0, 0)` in the browser, the text ink
// differing with it, 1,920 differing pixels of 480,000; after the removal
// the ring band is the browser's black and the only pixels that still differ
// are the glyph anti-aliasing of the text, a rasterization matter of its own
// (422 pixels, every one inside the text band, none on the ring).
TEST(the_user_agent_body_colour_is_the_initial_black) {
    using namespace litebird;

    constexpr int kW = 800;
    constexpr int kH = 600;
    const Color white(255, 255, 255, 255);

    auto doc = HtmlParser::parse(
        "<!doctype html><style>html,body{margin:0;background:#ffffff}"
        "#r{position:absolute;left:20px;top:20px;width:60px;height:30px;"
        "border-width:7px;border-style:solid}"
        "#i{position:absolute;left:20px;top:90px;color:inherit}"
        "</style>"
        "<div id=r></div><span id=i>inherited</span>");
    StyleResolver resolver = DocumentStyles::build_resolver(
        *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
    auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
    assert(root);
    // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
    const DisplayList list = DisplayList::build(root);
    BitmapRenderer bmp(kW, kH);
    bmp.clear(white);
    bmp.render(list);

    const Color black(0, 0, 0, 255);

    // A ring whose colour no declaration gives is `currentcolor` against the
    // body's colour — the initial black, the browser's answer, not the
    // sheet's invented `#222222` floor. `left/top` place the border box, so
    // the bands run x 20..27 and x 87..94, y 20..27 and y 57..64.
    assert(bmp.get_pixel(23, 42) == black);   // left band, mid-height
    assert(bmp.get_pixel(57, 23) == black);   // top band, mid-width
    assert(bmp.get_pixel(57, 60) == black);   // bottom band
    assert(bmp.get_pixel(90, 42) == black);   // right band

    // The `color` the body computes is the initial one: what the span's
    // `inherit` finds, what a `currentcolor` edge resolves against, and what
    // the object model has answered all along.
    std::shared_ptr<Element> span;
    const auto find = [&](const auto& self, const std::shared_ptr<Node>& n) -> void {
        if (!span && n->is_element()) {
            const auto e = std::static_pointer_cast<Element>(n);
            if (e->get_attribute("id") == "i") { span = e; return; }
        }
        for (const auto& c : n->children()) self(self, c);
    };
    find(find, doc);
    assert(span);
    const ComputedStyle style = resolver.resolve_style(span, nullptr);
    assert(style.color == black);
    assert(style.border_color.top == black);
}
