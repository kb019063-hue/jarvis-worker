// Phase 1733, finding 1733: in a vertical writing mode the inline axis is the
// page's vertical one, so a line of text is a column — it meets the block-start
// edge, the runs inside it advance down the page, and the box's two sizes come
// from the columns: its inline size (height) is the longest column's advance and
// its block size (width) the thickness of all of them (CSS Writing Modes 3
// §5.1, §2.1, §7.3). This engine laid every line out across the page, so `abc`
// in `vertical-rl` was 800 by 20 inside an 800px body where Chromium
// 158.0.8127.0 makes it 20 by 28.91.
//
// Every reading below was taken through the same script from Chromium
// 158.0.8127.0 (`/tmp/ifc2/q.html`, `q.js`), in an 800px body with
// `font: 16px/20px monospace`: the first column is one `line-height` thick, the
// text wraps into further columns inside a stated `height`, and a stated
// `width` is the block size the columns stand in.
//
// The one difference the assertions allow for is the face's advance: the
// monospace face here puts `abc` at 28.9 and Chromium's at 28.91, three glyphs
// of 0.004 — the same 0.01 that a horizontal `inline-block` of the same text
// answers (the first host below), so it is the face and not the axis.
TEST(a_vertical_boxes_lines_are_columns) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        function host(css, text, html) {
            var d = document.createElement('div');
            d.setAttribute('style', css);
            if (html === undefined) { d.textContent = text; }
            else { d.innerHTML = html; }
            document.body.appendChild(d);
            return d;
        }
    )JS");
    js.eval("document.body.setAttribute('style', 'margin:0;padding:0;width:800px;"
            "font:16px/20px monospace');");
    int made = 0;
    auto build = [&](const char* css, const char* text) {
        const std::string name = "h" + std::to_string(made++);
        js.eval("var " + name + " = host('" + std::string(css) + "', '" + std::string(text) + "');");
        return name;
    };
    auto build_html = [&](const char* css, const char* html) {
        const std::string name = "h" + std::to_string(made++);
        js.eval("var " + name + " = host('" + std::string(css) + "', '', '" + std::string(html) + "');");
        return name;
    };
    // The box's width and height, to two places, as Chromium reports them.
    auto width = [&](const std::string& name) {
        return js.eval("Math.round(" + name + ".getBoundingClientRect().width * 100) / 100").to_number();
    };
    auto height = [&](const std::string& name) {
        return js.eval("Math.round(" + name + ".getBoundingClientRect().height * 100) / 100").to_number();
    };
    auto top = [&](const std::string& name) {
        return js.eval("Math.round(" + name + ".getBoundingClientRect().y * 100) / 100").to_number();
    };
    // Where the columns stand: the left edge of each line's run, rounded, as a
    // comma-separated list. Chromium's are the same numbers a pixel further in,
    // its run's ink starting one pixel inside the column it was given.
    auto columns = [&](const std::string& name, int want) {
        return js.eval("(function () { var el = " + name +
                       "; var r = document.createRange(); r.selectNodeContents(el);"
                       " var out = []; var rs = r.getClientRects();"
                       " for (var i = 0; i < rs.length && out.length < " + std::to_string(want) +
                       "; ++i) { out.push(Math.round(rs[i].x)); }"
                       " return out.join(','); })()").to_string();
    };
    auto near = [](double got, double want) { return std::abs(got - want) < 0.05; };

    // One line of text is one column: 20 wide, one `line-height`, and as tall as
    // its run — 28.9 against Chromium's 20 by 28.91 — and it meets the top of
    // the box at 0.
    auto rl = build("writing-mode:vertical-rl", "abc");
    assert(near(width(rl), 20.0));
    assert(near(height(rl), 28.91));
    assert(near(top(rl), 0.0));
    auto lr = build("writing-mode:vertical-lr", "abc");
    assert(near(width(lr), 20.0));
    assert(near(height(lr), 28.91));

    // A stated `width` is the block size, and the column stands inside it at the
    // block-start edge; padding and border add to the frame around it.
    auto stated = build("writing-mode:vertical-rl;width:40px", "abc");
    assert(near(width(stated), 40.0));
    assert(near(height(stated), 28.91));
    auto padded = build("writing-mode:vertical-rl;padding:7px;border:3px solid", "abc");
    assert(near(width(padded), 40.0));   // 7 + 20 + 7 + 3 + 3
    assert(near(height(padded), 48.91)); // 7 + 28.9 + 7 + 3 + 3

    // A stated `height` is the inline size the text is broken at, and the
    // columns that make stand beside each other from the right in `vertical-rl`
    // and from the left in `vertical-lr`: eight columns of 20 make 160 wide and
    // 60 tall, the third holding the rest of its word (Chromium's own breaks).
    auto rl_wrapped = build("writing-mode:vertical-rl;height:60px",
                            "one two three four five six seven eight");
    assert(near(width(rl_wrapped), 160.0));
    assert(near(height(rl_wrapped), 60.0));
    assert(columns(rl_wrapped, 3) == "140,120,100");
    auto lr_wrapped = build("writing-mode:vertical-lr;height:60px",
                            "one two three four five six seven eight");
    assert(near(width(lr_wrapped), 160.0));
    assert(near(height(lr_wrapped), 60.0));
    assert(columns(lr_wrapped, 3) == "0,20,40");

    // Four words in a 40-tall box: 80 by 40, four columns from the right.
    auto four = build("writing-mode:vertical-rl;height:40px", "aaa bbb ccc ddd");
    assert(near(width(four), 80.0));
    assert(near(height(four), 40.0));
    assert(columns(four, 4) == "60,40,20,0");

    // A `<br>` starts a new column, so two lines are 40 wide and one line tall.
    auto two = build_html("writing-mode:vertical-rl", "abc<br>def");
    assert(near(width(two), 40.0));
    assert(near(height(two), 28.91));

    // A stated `height` longer than the text is kept: the box is 100 tall and
    // the column is 20 wide. Chromium agrees (20 by 100).
    auto tall = build("writing-mode:vertical-rl;height:100px", "abc");
    assert(near(width(tall), 20.0));
    assert(near(height(tall), 100.0));

    // A word with no break opportunity does not wrap however short the box is:
    // 20 by 60, its run overflowing the column it was given.
    auto word = build("writing-mode:vertical-rl;height:60px", "abcdefghijklmnop");
    assert(near(width(word), 20.0));
    assert(near(height(word), 60.0));

    // `min-width` is a floor under the block size the columns ask for, and
    // `max-width` a ceiling that a one-column box is already under — Chromium
    // gives 100 by 28.91 and 20 by 375.69, and the long string there does not
    // wrap because the inline size is `auto`.
    auto min_w = build("writing-mode:vertical-rl;min-width:100px", "abc");
    assert(near(width(min_w), 100.0));
    assert(near(height(min_w), 28.91));
    auto max_w = build("writing-mode:vertical-rl;max-width:30px",
                       "one two three four five six seven eight");
    assert(near(width(max_w), 20.0));
    assert(near(height(max_w), 375.69));

    // No content, no columns: 0 by 0.
    auto empty = build("writing-mode:vertical-rl", "");
    assert(near(width(empty), 0.0));
    assert(near(height(empty), 0.0));

    // The horizontal mode is untouched: `abc` still fills the 800px body and is
    // one line tall, as it was before this phase.
    auto flat = build("writing-mode:horizontal-tb", "abc");
    assert(near(width(flat), 800.0));
    assert(near(height(flat), 20.0));

    // The measure the face gives, so that the axis is the only thing asserted:
    // `abc` is 28.9 wide in a horizontal `inline-block` and 28.9 *tall* in a
    // column (Chromium: 28.91 both ways). It is laid out last because an
    // `inline-block` sits on the body's own line and would move the boxes above.
    auto horizontal = build("display:inline-block", "abc");
    assert(near(width(horizontal), 28.91));
    assert(near(height(horizontal), 20.0));
}
