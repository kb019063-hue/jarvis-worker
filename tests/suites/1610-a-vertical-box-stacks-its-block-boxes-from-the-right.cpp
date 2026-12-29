// Phase 1610, finding 1610: a `vertical-rl` box stacks the block boxes of its
// flow from its block-start edge, the right one, and `vertical-lr` from the
// left; each of them sits at the box's inline start, the top (CSS Writing Modes
// 3 §3.1, §6.5). This engine stacked every box down the page in both modes, so a
// 40px box and a 30px box inside a 300px `vertical-rl` box were at 0 and 0,
// 0 and 20, where Chromium 158 puts them at 260 and 230, both at the top.
//
// Every reading below was taken through the same script from Chromium
// 158.0.8127.0 (`/tmp/vm5/p{,c}.js`). The box this phase covers states both of
// its sizes and holds no float: a box in the mode whose block size is `auto`
// still takes the width its containing block gives it here (Chromium shrinks it
// to its content -- 40, not 800), which is row 990's next phase along with the
// text of such a box, whose lines the inline formatting context still sets along
// the horizontal axis.
TEST(a_vertical_box_stacks_its_block_boxes_from_the_right) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        function host(css) {
            var d = document.createElement('div');
            d.setAttribute('style', css);
            document.body.appendChild(d);
            return d;
        }
        function kid(h, css) {
            var d = document.createElement('div');
            d.setAttribute('style', css);
            h.appendChild(d);
            return d;
        }
        var cases = {};
    )JS");
    js.eval("document.body.setAttribute('style', 'margin:0;padding:0;font:10px/12px monospace');");

    // A box's own frame minus its host's, so the reading does not depend on
    // where on the page the host sits: `x,y,w,h` of the box in its host.
    auto rel = [&](const char* host_name, const char* kid_name) {
        return js.eval(std::string("(function () { var h = cases.") + host_name +
                       ", k = cases." + kid_name + ";"
                       " var a = h.getBoundingClientRect(), b = k.getBoundingClientRect();"
                       " var r = function (v) { return Math.round(v * 100) / 100; };"
                       " return r(b.x - a.x) + ',' + r(b.y - a.y) + ',' + r(b.width) + ',' + r(b.height);"
                       " })()").to_string();
    };
    auto used_margins = [&](const char* kid_name) {
        return js.eval(std::string("(function () { var cs = getComputedStyle(cases.") + kid_name + ");"
                       " return cs.marginLeft + '/' + cs.marginRight + '/' + cs.marginTop + '/' + cs.marginBottom;"
                       " })()").to_string();
    };
    auto make_host = [&](const char* name, const char* css) {
        js.eval(std::string("cases.") + name + " = host('" + css + "');");
    };
    auto make_kid = [&](const char* host_name, const char* kid_name, const char* kid_css) {
        js.eval(std::string("cases.") + kid_name + " = kid(cases." + host_name + ", '" + kid_css + "');");
    };

    // `vertical-rl`: the block axis runs right to left, so the first box of the
    // flow meets the right edge and the next stands to its left, both at the
    // inline start -- the top -- whatever their heights are.
    make_host("rl_host", "width:300px;height:100px;writing-mode:vertical-rl");
    make_kid("rl_host", "rl_a", "width:40px;height:20px");
    make_kid("rl_host", "rl_b", "width:30px;height:10px");
    assert(rel("rl_host", "rl_a") == "260,0,40,20");
    assert(rel("rl_host", "rl_b") == "230,0,30,10");

    // `vertical-lr` is the same stack from the other edge.
    make_host("lr_host", "width:300px;height:100px;writing-mode:vertical-lr");
    make_kid("lr_host", "lr_a", "width:40px;height:20px");
    make_kid("lr_host", "lr_b", "width:30px;height:10px");
    assert(rel("lr_host", "lr_a") == "0,0,40,20");
    assert(rel("lr_host", "lr_b") == "40,0,30,10");

    // `block-size` and `inline-size` name the same two axes through the
    // cascade (Phase 1584): a 120 by 80 box in the mode is 120 wide and 80
    // high, and its 40px child meets its block-start edge at 80.
    make_host("logical_host", "block-size:120px;inline-size:80px;writing-mode:vertical-rl");
    make_kid("logical_host", "logical_a", "width:40px;height:20px");
    assert(rel("logical_host", "logical_a") == "80,0,40,20");

    // A margin on the block-start side is the one that side names -- the right
    // margin in `vertical-rl` -- and the horizontal margins are not solved
    // against the containing block, as the inline axis's are (CSS Writing
    // Modes 3 §7.1): the used margins are the declared 10, not a leftover.
    make_host("margin_host", "width:300px;height:100px;writing-mode:vertical-rl");
    make_kid("margin_host", "margin_a", "width:40px;height:20px;margin:10px");
    assert(rel("margin_host", "margin_a") == "250,10,40,20");
    assert(used_margins("margin_a") == "10px/10px/10px/10px");

    // Padding and border travel with the box: its margin box is what the
    // cursor advances by, so a 40px content box with 5px of padding and a 2px
    // border on each side is 54 across and meets the edge at 300 - 54.
    make_host("chrome_host", "width:300px;height:100px;writing-mode:vertical-rl");
    make_kid("chrome_host", "chrome_a", "width:40px;height:20px;padding:5px;border:2px solid #000");
    assert(rel("chrome_host", "chrome_a") == "246,0,54,34");

    // An `auto` horizontal margin is a block-axis margin and is 0, where on the
    // inline axis it would centre the box: Chromium puts this one at 260 with
    // both used margins 0, not at 130 with 130 each.
    make_host("auto_host", "width:300px;height:100px;writing-mode:vertical-rl");
    make_kid("auto_host", "auto_a", "width:40px;height:20px;margin-left:auto;margin-right:auto");
    assert(rel("auto_host", "auto_a") == "260,0,40,20");
    assert(used_margins("auto_a") == "0px/0px/0px/0px");

    // A box nested in a box of the mode is placed in the inner one's flow, from
    // the inner one's edge: the 50px box meets 200 at 150, and its two 15px
    // boxes stack leftward from 180.
    make_host("outer_host", "width:200px;height:90px;writing-mode:vertical-rl");
    make_kid("outer_host", "outer_a", "width:50px;height:40px;writing-mode:vertical-rl");
    js.eval("cases.inner_a = kid(cases.outer_a, 'width:20px;height:15px');"
            "cases.inner_b = kid(cases.outer_a, 'width:15px;height:15px');");
    assert(rel("outer_host", "outer_a") == "150,0,50,40");
    assert(rel("outer_a", "inner_a") == "30,0,20,15");
    assert(rel("outer_a", "inner_b") == "15,0,15,15");

    // The horizontal page is untouched: the same two boxes in a
    // `horizontal-tb` host are at the left, one under the other.
    make_host("plain_host", "width:300px;height:100px");
    make_kid("plain_host", "plain_a", "width:40px;height:20px");
    js.eval("cases.plain_b = kid(cases.plain_host, 'width:30px;height:10px');");
    assert(rel("plain_host", "plain_a") == "0,0,40,20");
    assert(rel("plain_host", "plain_b") == "0,20,30,10");
}
