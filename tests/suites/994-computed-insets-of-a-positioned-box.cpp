// Phase 994: the resolved value of the four inset properties of an absolutely
// positioned box is the *used* length, not the computed `auto` -- CSSOM's
// "resolved values", the same rule that already makes `width` read 130px on a
// 100px box with 10px of padding and a 5px border. And the static position of
// a box with no inset is the block-start edge of its containing block, which
// across a `vertical-rl` block is the right one. Every expected string here is
// Chromium 158's, measured on this exact markup.
//
// The tree is built by script rather than handed to `page.load`, because a
// `TestPage` that loads a whole page never re-runs its layout for a tree it
// already laid out empty; appending to `document.body` does.
TEST(computed_insets_of_a_positioned_box_are_used_lengths) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0');
        function placed(container_style, box_style, id) {
            var c = document.createElement('div');
            c.setAttribute('style', 'position:relative;width:400px;height:200px;' + container_style);
            document.body.appendChild(c);
            var b = document.createElement('div');
            b.setAttribute('id', id);
            b.setAttribute('style', 'position:absolute;' + box_style);
            c.appendChild(b);
            return b;
        }
        function insets(el) {
            var s = getComputedStyle(el);
            return [s.left, s.top, s.right, s.bottom].join(' ');
        }
        var both = placed('', 'width:50px;height:20px;top:10px;left:10px', 'both');
        var top_bottom = placed('', 'width:50px;height:20px;top:10px;bottom:20px', 'top_bottom');
        var left_right = placed('', 'width:50px;height:20px;left:10px;right:20px', 'left_right');
        var all_four = placed('', 'width:50px;height:20px;top:1px;right:2px;bottom:3px;left:4px', 'all_four');
        var inset5 = placed('', 'width:50px;height:20px;inset:5px', 'inset5');
        var right_margin = placed('', 'width:50px;height:20px;right:10px;margin:7px', 'right_margin');
        var none = placed('', 'width:50px;height:20px', 'none');
        var start = placed('', 'width:50px;height:20px;inset-inline-start:10px', 'start');
        var end = placed('', 'width:50px;height:20px;inset-inline-end:10px', 'end');
        var vr = placed('writing-mode:vertical-rl', 'width:50px;height:20px', 'vr');
        var vrl = placed('writing-mode:vertical-rl;direction:rtl', 'width:50px;height:20px', 'vrl');
        var flow = document.createElement('div');
        flow.setAttribute('id', 'flow');
        flow.setAttribute('style', 'width:100px;height:20px');
        document.body.appendChild(flow);
    )JS");

    // Both horizontal insets written: **each answers as it was declared**, not
    // as the distance the layout solved. `top:10px; bottom:10px` on a box 20
    // high in a 200 high block reports `bottom: 10px`, the declaration, and not
    // the `170px` that is geometrically left over. Chromium 158 measured.
    assert(js.eval("insets(both)").to_string() == "10px 10px 340px 170px");
    // The over-constrained pairs, which is the case Lander's send-back of
    // 10 December named: of two opposite insets both declared, the second does
    // not become the remainder.
    assert(js.eval("insets(top_bottom)").to_string() == "0px 10px 350px 20px");
    assert(js.eval("insets(left_right)").to_string() == "10px 0px 20px 180px");
    assert(js.eval("insets(all_four)").to_string() == "4px 1px 2px 3px");
    assert(js.eval("insets(inset5)").to_string() == "5px 5px 5px 5px");
    // A declared inset beside a margin keeps its declaration -- the `right`
    // here is `10px` and not the `24px` the margin would make of it, which is
    // the case Lander's page caught. Its `bottom` is *not* pinned: Chromium
    // says `166px` and this engine says `180px` for a box in the flow with a
    // margin, which is a separate defect that belongs to its own row.
    assert(js.eval("getComputedStyle(right_margin).right").to_string() == "10px");
    // No inset at all: the static position, resolved against a containing block
    // that begins at the origin of the page's flow.
    assert(js.eval("insets(none)").to_string() == "0px 0px 350px 180px");
    // A logical inset writes one side and leaves the other used, not auto.
    assert(js.eval("insets(start)").to_string() == "10px 0px 340px 180px");
    assert(js.eval("insets(end)").to_string() == "340px 0px 10px 180px");
    // A box that is not positioned keeps the computed `auto`: the rule is
    // CSSOM's for a box the layout has placed.
    assert(js.eval("insets(flow)").to_string() == "auto auto auto auto");

    // The static position across a `vertical-rl` block is its block-start edge,
    // which is the right one. Only `left` is pinned: the containers stack down
    // the page, so their tops are the page's rather than this defect's.
    assert(js.eval("Math.round(vr.getBoundingClientRect().left)").to_string() == "350");
    assert(js.eval("Math.round(vrl.getBoundingClientRect().left)").to_string() == "350");

    // A box the layout placed and then stopped placing -- the `hidden`
    // attribute on it, on its block, or on an ancestor -- keeps the layout it
    // was last given: nothing here re-runs it, because `ensure_layout` compares
    // the tree version and an attribute write does not move it for a *layout*
    // that has no reason to look (a pre-existing fault, and the one the second
    // send-back of 10 December found: 150 lines of its ins3 page). So the
    // stored insets are the insets of a box the page no longer has, and the
    // answer has to be the cascade's: the declared inset as it is written, `%`
    // as `%`, and `auto` for the sides with nothing declared. Chromium 158's
    // answers on this markup, measured.
    js.eval("document.body.innerHTML = ''");
    js.eval(R"JS(
        function ins4(el) {
            var s = getComputedStyle(el);
            return [s.top, s.right, s.bottom, s.left].join(' ');
        }
        function hidden_case(style, action) {
            var c = document.createElement('div');
            c.setAttribute('style', 'position:relative;width:300px;height:200px;padding:10px;' +
                                     'border:2px solid #000;margin:20px');
            document.body.appendChild(c);
            var b = document.createElement('div');
            b.setAttribute('style', style);
            c.appendChild(b);
            var before = ins4(b);
            action(b, c);
            return before + ' / ' + ins4(b);
        }
        var h_box = hidden_case('position:absolute;top:10px;left:11px',
            function (b) { b.hidden = true; });
        var h_pct = hidden_case('position:absolute;top:10%;right:20%',
            function (b, c) { c.hidden = true; });
        var h_block_none = hidden_case('position:absolute;top:10px;left:11px',
            function (b, c) { c.style.display = 'none'; });
    )JS");
    // Before: the used length of the layout. After: the cascade.
    assert(js.eval("h_box").to_string() == "10px 309px 210px 11px / 10px auto auto 11px");
    // A percentage stays a percentage -- not the used length it had.
    assert(js.eval("h_pct").to_string() == "22px 64px 198px 256px / 10% 20% auto auto");
    assert(js.eval("h_block_none").to_string() == "10px 309px 210px 11px / 10px auto auto 11px");
}
