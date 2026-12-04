// Phase 774, finding 774: an absolutely positioned box that states no offset was
// placed at the top-left of its containing block, whatever the flow had already
// put before it. CSS 2.1 §10.6.4 places such a box at its *static position*,
// where it would have been had it been `static`, and §10.3.7 says the same
// across the horizontal axis. The corpus page that pinned this had its absolute
// box first in its containing block, where the static position and the origin
// are one point, so the defect passed it; `abspos-static.html` now carries the
// shapes that separate the two, and every number below is the Chromium 158
// value for the same page, graded by tools/reference/diff_reference.py.
//
// Each assertion reads `bounding_box()`, the element's border box, which is the
// edge §10.6.4 names: the static position is the top of the box's *margin* box,
// so a stated margin moves the border box down from it and nothing else does.
TEST(absolutely_positioned_boxes_with_no_offsets_take_their_static_position) {
    using namespace litebird;

    // Lays out one body and answers the border box of a named element.
    auto box_of = [](const std::string& body, const std::string& id) {
        const std::string html = "<body style=\"margin:0\">" + body + "</body>";
        auto doc = HtmlParser::parse(html);
        auto el = doc->get_element_by_id(id.c_str());
        assert(el);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        assert(el->has_layout_box());
        return el->bounding_box();
    };
    auto at = [](const Rect& r, float x, float y) {
        assert(std::abs(r.x - x) < 0.01f && std::abs(r.y - y) < 0.01f);
    };
    const std::string blk = "<div style=\"width:120px;height:40px\"></div>";
    const std::string abs_box = "position:absolute;width:60px;height:24px";

    // 1. After one block of 40px the cursor is 40px down, and that is where the
    //    box goes. Before this phase it was at the origin of the containing
    //    block, 0, whatever came before it.
    at(box_of(blk + "<div id=\"s\" style=\"" + abs_box + "\"></div>", "s"), 0.0f, 40.0f);

    // 2. The block's bottom margin is still pending when the box is reached.
    //    §8.3.1: the margins of an out-of-flow box collapse with nothing, so
    //    the pending 15px and the box's own 0px add — 55, not 40 (the cursor
    //    before the margin) and not 15 (a collapsed pair).
    at(box_of("<div style=\"width:120px;height:40px;margin-bottom:15px\"></div>"
              "<div id=\"s\" style=\"" + abs_box + "\"></div>", "s"),
       0.0f, 55.0f);

    // 3. The box's own top margin moves its border box down from the static
    //    position: 40 + 11 = 51.
    at(box_of(blk + "<div id=\"s\" style=\"" + abs_box + ";margin-top:11px\"></div>", "s"),
       0.0f, 51.0f);

    // 4. Border and padding do not move the border box off the static position
    //    plus the margin: 40 + 5 = 45. The 4px border and 6px padding are what
    //    the content box then sits inside, and are the reason the margin box
    //    and the border box have to be told apart.
    at(box_of(blk + "<div id=\"s\" style=\"" + abs_box +
                   ";margin-top:5px;border:4px solid #000;padding:6px\"></div>", "s"),
       0.0f, 45.0f);

    // 5. A float of 90px does not raise the cursor for a box that is out of the
    //    flow: §9.5.1 moves the boxes that follow a float, and this is not one
    //    of them. The block after the float is at 0..40, so the static position
    //    is 40 and not 90.
    at(box_of("<div style=\"float:left;width:40px;height:90px\"></div>" + blk +
              "<div id=\"s\" style=\"" + abs_box + "\"></div>", "s"),
       0.0f, 40.0f);

    // 6. The horizontal axis, and the case that separates the static position
    //    from the containing block. #p is position:relative with 25px of
    //    padding-left, so its padding box — the containing block — begins at
    //    its border edge, 0. The flow would have put the box at the parent's
    //    *content* edge, 25px in.
    at(box_of("<div id=\"p\" style=\"position:relative;width:300px;padding-left:25px\">"
              "<div id=\"s\" style=\"" + abs_box + "\"></div></div>", "s"),
       25.0f, 0.0f);

    // 7. The same question one level further out: #p is the positioned ancestor
    //    and so the containing block, but the parent is the plain div, and its
    //    35px margin-left is what the flow would have honoured.
    at(box_of("<div id=\"p\" style=\"position:relative;width:300px\">"
              "<div style=\"margin-left:35px;width:100px\">"
              "<div id=\"s\" style=\"" + abs_box + "\"></div></div></div>", "s"),
       35.0f, 0.0f);

    // 8. An absolute box inside an absolute box. The outer one is placed at its
    //    own static position, 40; the inner one's containing block is the outer
    //    one, and its static position is the outer one's content origin. The
    //    record the flow made is relative to the parent's content origin, which
    //    is why it is still right after the parent has been moved there.
    {
        const std::string body = blk +
            "<div id=\"o\" style=\"" + abs_box + "\">"
            "<div id=\"s\" style=\"position:absolute;width:20px;height:10px\"></div>"
            "</div>";
        at(box_of(body, "o"), 0.0f, 40.0f);
        at(box_of(body, "s"), 0.0f, 40.0f);
    }

    // 9 and 10 are the control this fix must not break: a box that *does* state
    //    an offset on an axis takes that offset, not the static position. #s9
    //    states top:0 and sits at the top of its containing block however much
    //    flow precedes it; #s10 states right:0 and is anchored to the right
    //    edge of the initial containing block, 800 - 60 = 740, while its
    //    unstated vertical axis still takes the static position, 40.
    at(box_of(blk + "<div id=\"s\" style=\"" + abs_box + ";top:0\"></div>", "s"), 0.0f, 0.0f);
    at(box_of(blk + "<div id=\"s\" style=\"" + abs_box + ";right:0\"></div>", "s"),
       740.0f, 40.0f);
}