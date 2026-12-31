// Phase 1648, finding 1648: in a vertical writing mode `width` is the block
// size, so an `auto` one is the extent of the content the box holds and not a
// fill of the containing block; `height`, the inline size, is the extent the
// content needs across the axis the lines stack on (CSS Writing Modes 3 §7.3,
// §2.1). This engine filled the width and stacked the children down the page, so
// a `vertical-rl` div holding one 40 by 20 box was 800 by 20 inside an 800px
// body, where Chromium 158 makes it 40 by 20.
//
// Phase 1610 gave the mode its block cursor -- children stack from the right in
// `vertical-rl`, from the left in `vertical-lr` -- but only for a box that
// stated both of its sizes, because an `auto` block size left no edge to stack
// from. This suite is the other half: the sizes the content gives the box, and
// the cursor that starts at the edge those sizes make.
//
// Every reading below was taken through the same script from Chromium
// 158.0.8127.0 (`/tmp/as/p{,c}.js`, `/tmp/as3/p{,c}.js`), in an 800px body.
TEST(a_vertical_boxs_size_is_its_contents) {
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
    )JS");
    js.eval("document.body.setAttribute('style', 'margin:0;padding:0;width:800px');");
    int made = 0;
    auto build = [&](const char* host_css, std::vector<const char*> kids) {
        const std::string name = "h" + std::to_string(made++);
        js.eval("var " + name + " = host('" + std::string(host_css) + "');");
        for (const char* kid_css : kids) {
            js.eval("kid(" + name + ", '" + std::string(kid_css) + "');");
        }
        return name;
    };
    auto frame = [&](const std::string& name) {
        return js.eval("(function () { var r = " + name + ".getBoundingClientRect();"
                       " var q = function (v) { return Math.round(v * 100) / 100; };"
                       " return q(r.width) + 'x' + q(r.height); })()").to_string();
    };
    auto kid_frame = [&](const std::string& name, int index) {
        return js.eval("(function () { var h = " + name + ", c = h.children[" +
                       std::to_string(index) + "];"
                       " var a = h.getBoundingClientRect(), b = c.getBoundingClientRect();"
                       " var q = function (v) { return Math.round(v * 100) / 100; };"
                       " return q(b.x - a.x) + ',' + q(b.y - a.y) + ',' + q(b.width) + ',' + q(b.height);"
                       " })()").to_string();
    };
    auto left = [&](const std::string& name) {
        return js.eval("Math.round(" + name + ".getBoundingClientRect().x * 100) / 100").to_string();
    };
    auto used_margins = [&](const std::string& name) {
        return js.eval("(function () { var cs = getComputedStyle(" + name + ");"
                       " return cs.marginLeft + '/' + cs.marginRight; })()").to_string();
    };

    // The block size is what the box holds, and the inline size the tallest of
    // them: 40 by 20 for one 40 by 20 box, and 70 by 20 for a 40 and a 30 side
    // by side, the first meeting the right edge at 30 and the second at 0.
    auto one = build("writing-mode:vertical-rl", {"width:40px;height:20px"});
    assert(frame(one) == "40x20");
    assert(kid_frame(one, 0) == "0,0,40,20");
    auto two = build("writing-mode:vertical-rl", {"width:40px;height:20px", "width:30px;height:10px"});
    assert(frame(two) == "70x20");
    assert(kid_frame(two, 0) == "30,0,40,20");
    assert(kid_frame(two, 1) == "0,0,30,10");

    // `vertical-lr` is the same box, its children meeting the left edge: 0 and
    // 40.
    auto lr = build("writing-mode:vertical-lr", {"width:40px;height:20px", "width:30px;height:10px"});
    assert(frame(lr) == "70x20");
    assert(kid_frame(lr, 0) == "0,0,40,20");
    assert(kid_frame(lr, 1) == "40,0,30,10");

    // One size stated, the other taken from the content: `height: 100px` is the
    // inline size and the block size is still the content's 40; `width: 300px`
    // is the block size, its children at 260 and 230, and the inline size is
    // the content's 20.
    auto tall = build("writing-mode:vertical-rl;height:100px", {"width:40px;height:20px"});
    assert(frame(tall) == "40x100");
    assert(kid_frame(tall, 0) == "0,0,40,20");
    auto wide = build("writing-mode:vertical-rl;width:300px",
                      {"width:40px;height:20px", "width:30px;height:10px"});
    assert(frame(wide) == "300x20");
    assert(kid_frame(wide, 0) == "260,0,40,20");
    assert(kid_frame(wide, 1) == "230,0,30,10");

    // Margins are part of the extent, on both axes: a 40 by 20 box with 5px of
    // margin and a 30 by 10 one make the host 50 + 30 = 80 across and 30 tall,
    // and the margined box sits 5 in from the top and 5 from the right.
    auto margined = build("writing-mode:vertical-rl",
                          {"width:40px;height:20px;margin:5px", "width:30px;height:10px"});
    assert(frame(margined) == "80x30");
    assert(kid_frame(margined, 0) == "35,5,40,20");
    assert(kid_frame(margined, 1) == "0,0,30,10");

    // Padding and border are the box's own, outside the content's extent: 40
    // and 20 of content with 7px of padding and a 3px border on each side is
    // 60 by 40, and the child meets the content box's right edge at 10.
    auto chrome = build("writing-mode:vertical-rl;padding:7px;border:3px solid #000",
                        {"width:40px;height:20px"});
    assert(frame(chrome) == "60x40");
    assert(kid_frame(chrome, 0) == "10,10,40,20");

    // A box whose content states no width has no block size at all -- 0 -- and
    // its inline size is still the tallest child's margin box: 60, not 85.
    auto narrow = build("writing-mode:vertical-rl", {"height:60px", "height:25px"});
    assert(frame(narrow) == "0x60");
    assert(kid_frame(narrow, 0) == "0,0,0,60");
    assert(kid_frame(narrow, 1) == "0,0,0,25");

    // The horizontal margins of the box itself are on its containing block's
    // inline axis: a stated pair is kept -- 10 each, where CSS 2.1 §10.3.3's
    // leftover would have put 750 on the end one -- and an `auto` pair takes
    // the free space, 380 each in the 800px body, centred there.
    auto kept = build("writing-mode:vertical-rl;margin:0 10px", {"width:40px;height:20px"});
    assert(frame(kept) == "40x20");
    assert(left(kept) == "10");
    assert(used_margins(kept) == "10px/10px");
    auto centred = build("writing-mode:vertical-rl;margin:0 auto", {"width:40px;height:20px"});
    assert(frame(centred) == "40x20");
    assert(left(centred) == "380");
    assert(used_margins(centred) == "380px/380px");

    // ... and the box's own two bounds clamp the block size it takes from the
    // content: `min-width: 100px` holds a 40 wide content open to 100 (its
    // child at 60), and `max-width: 30px` squeezes it to 30 (its child at -10).
    auto at_least = build("writing-mode:vertical-rl;min-width:100px", {"width:40px;height:20px"});
    assert(frame(at_least) == "100x20");
    assert(kid_frame(at_least, 0) == "60,0,40,20");
    auto at_most = build("writing-mode:vertical-rl;max-width:30px", {"width:40px;height:20px"});
    assert(frame(at_most) == "30x20");
    assert(kid_frame(at_most, 0) == "-10,0,40,20");
}
