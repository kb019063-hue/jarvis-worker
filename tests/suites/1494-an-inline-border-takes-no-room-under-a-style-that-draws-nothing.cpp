// Phase 1494, finding 1494: an inline box's border takes the room its used width
// gives it, and a width under a style that draws nothing takes none, as on a block.
// The engine read the raw `border-width` of an inline, so the initial `medium` (3px)
// stood under a styleless edge: `all: initial`, `all: unset` and `all: revert` on a
// span, and a span with `border-width: 3px` and no style, were 6px wider and 6px taller
// than Chromium 158 draws them. Each span is measured against a plain one in the same
// line: a border's width and height are the difference (Chromium 158 gives these
// rectangles, docs/phases/1494-...md). The relative form holds whatever font the
// engine measures the text in.
TEST(an_inline_border_takes_no_room_under_a_style_that_draws_nothing) {
    using namespace litebird;
    TestPage page(TestPage::Built(
        [](Document& d) { d.set_viewport_size(800.0f, 600.0f); }));
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>body{margin:0}</style></head><body>
<div><span id="base">hhh</span></div>
<div><span id="b0" style="border:3px solid red">hhh</span></div>
<div><span id="b1" style="border:1px solid red">hhh</span></div>
<div><span id="b2" style="border:3px dotted red">hhh</span></div>
<div><span id="b3" style="border-width:3px;border-style:none;padding:5px">hhh</span></div>
<div><span id="b4" style="border:0.5px solid red">hhh</span></div>
<div><span id="b5" style="border-left:4px solid blue;border-right:2px solid blue">hhh</span></div>
<div><span id="b6" style="border:3px none red;padding:2px">hhh</span></div>
<div><span id="b7" style="border:4px double red">hhh</span></div>
<div><span id="b8" style="border-top:6px solid red">hhh</span></div>
<div><span id="i1" style="font-size:30px;all:revert">hhh</span></div>
<div><span id="i2" style="font-size:30px;all:unset">hhh</span></div>
<div><span id="i3" style="font-size:30px;all:initial">hhh</span></div>
<div><span id="i4" style="border:3px solid red;all:unset">hhh</span></div>
<div><span id="i5" style="border:3px solid red;all:initial">hhh</span></div>
<div><span id="i6" style="border:3px solid red;all:revert">hhh</span></div>
<div><span id="i7" style="border-width:3px;all:revert">hhh</span></div>
<div><span id="i8" style="border:3px solid red;padding:4px;all:unset">hhh</span></div>
<div><span id="i9" style="border:3px solid red;padding:4px">hhh</span></div>
</body></html>)HTML");
    const std::string lines = page.js.eval(R"JS(
        var base = document.getElementById('base').getBoundingClientRect();
        var keys = ['b0','b1','b2','b3','b4','b5','b6','b7','b8','i1','i2','i3','i4','i5','i6','i7','i8','i9'];
        var out = [];
        for (var n = 0; n < keys.length; n++) {
            var r = document.getElementById(keys[n]).getBoundingClientRect();
            out.push(keys[n] + ' dw=' + (r.width - base.width) + ' dh=' + (r.height - base.height));
        }
        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(b0 dw=6 dh=6
b1 dw=2 dh=2
b2 dw=6 dh=6
b3 dw=10 dh=10
b4 dw=2 dh=2
b5 dw=6 dh=0
b6 dw=4 dh=4
b7 dw=8 dh=8
b8 dw=0 dh=6
i1 dw=0 dh=0
i2 dw=0 dh=0
i3 dw=0 dh=0
i4 dw=0 dh=0
i5 dw=0 dh=0
i6 dw=0 dh=0
i7 dw=0 dh=0
i8 dw=0 dh=0
i9 dw=14 dh=14)TXT";
    if (lines != expected) std::fprintf(stderr, "FAILURES:\n%s\n--- expected:\n%s\n", lines.c_str(), expected.c_str());
    assert(lines == expected);
}
