// Phase 1269, finding 1269: a relatively positioned `inline-block` is moved by
// its own insets, as every other relatively positioned box is (CSS 2.1
// §9.4.3). The engine moved a relatively positioned span's fragments and a
// floated box, and left an atomic inline where the line put it: an
// `inline-block` with `position: relative; left: 50px` read 0, where Chromium
// 158.0.8127.0 reads 50.
//
// Nothing below writes down the face's numbers: an inline-block stands on the
// line's baseline, which is the face's (finding 120), so the vertical cases are
// asserted as the *difference* an inset makes, and the horizontal ones are
// whole pixels of the box's own inset -- 50px, 10% of a 400px block, and -30px
// for `right: 30px` -- which no face can change.
TEST(a_relative_inline_block_takes_its_own_insets) {
    using namespace litebird;

    // A 400px block of `font: 16px/20px monospace` with a 20 by 10
    // inline-block in it, a word after it and a block under it, as the row's
    // page has. With `wrapper_style` the box sits inside a span of that style,
    // as a nested relative box does. Every position below is read from the
    // block, which is the line's containing box.
    auto measure = [](const std::string& box_style, const std::string& wrapper_style = "") {
        const std::string box = "<span id='b' style='display:inline-block;width:20px;height:10px;" +
                                box_style + "'></span>";
        const std::string inner =
            wrapper_style.empty() ? box : "<span id='o' style='" + wrapper_style + "'>" + box + "</span>";
        auto doc = HtmlParser::parse(
            "<!doctype html><style>html,body{margin:0}</style>"
            "<div id='d' style='font:16px/20px monospace;width:400px'>" + inner +
            "x</div><div id='e' style='height:1px'></div>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        std::map<std::string, Rect> found;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b) return;
                if (b->node && b->node->is_element()) {
                    Element& el = *b->node->as_element();
                    const std::string id = el.get_attribute("id");
                    if (!id.empty()) found[id] = b->dimensions.border_box();
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        return found;
    };

    // The insets are the inline-block's own: its left edge is where the line
    // puts it plus its inset.
    auto left_of = [&](const std::string& box_style, const std::string& wrapper_style = "") {
        const auto boxes = measure(box_style, wrapper_style);
        return boxes.at("b").x - boxes.at("d").x;
    };
    auto top_of = [&](const std::string& box_style) {
        const auto boxes = measure(box_style);
        return boxes.at("b").y - boxes.at("d").y;
    };

    assert(left_of("position:relative;left:50px") == 50.0f);
    // `left` and `right` are resolved against the containing block's width,
    // which is the block's 400px: 10% of it is 40.
    assert(left_of("position:relative;left:10%") == 40.0f);
    // `right` moves the box the other way, and a stated `left` wins over it.
    assert(left_of("position:relative;right:30px") == -30.0f);
    assert(left_of("position:relative;left:50px;right:30px") == 50.0f);
    // Without `position: relative` the insets move nothing (CSS 2.1 §9.4.3:
    // they have no effect on a box that is not relatively positioned).
    assert(left_of("left:50px") == 0.0f);
    assert(left_of("") == 0.0f);

    // A relative span around it moves the box too, and the two offsets add up:
    // the span's 20 and the box's 30 put the box 50 from the block's left edge,
    // which is Chromium's answer.
    assert(left_of("position:relative;left:30px", "position:relative;left:20px") == 50.0f);

    // The vertical half, as the difference the inset makes: the box stands on
    // the line's baseline, and `top` moves it down by its own pixels, `bottom`
    // up. The baseline itself is the face's (finding 120).
    const float flow_top = top_of("");
    assert(top_of("position:relative;top:5px") - flow_top == 5.0f);
    assert(top_of("position:relative;top:5px;bottom:4px") - flow_top == 5.0f);
    assert(top_of("position:relative;bottom:4px") - flow_top == -4.0f);

    // The flow keeps the place it gave the box: the moved box does not move the
    // line, so the block under it still starts at the line's bottom, and its
    // own size is the one its style asked for.
    const auto still = measure("");
    const auto moved = measure("position:relative;left:50px;top:40px");
    assert(moved.at("e").y == still.at("e").y);
    assert(still.at("e").y - still.at("d").y == 20.0f);
    assert(moved.at("e").y - moved.at("d").y == 20.0f);
    assert(moved.at("b").x - moved.at("d").x == 50.0f);
    assert((moved.at("b").y - moved.at("d").y) - (still.at("b").y - still.at("d").y) == 40.0f);
    assert(moved.at("b").width == still.at("b").width);
    assert(moved.at("b").height == still.at("b").height);
}
