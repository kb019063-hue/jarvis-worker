// Phase 1150, finding 1150: a logical margin or padding is laid out as the
// physical side it names, by the writing mode and direction of the box.
//
// CSS Logical 1 §4: `margin-block`, `margin-inline`, `padding-block`,
// `padding-inline` and their `-start`/`-end` longhands are spellings of the
// physical sides. Before the phase the computed style knew them (finding 809
// gives the aliases their shared computed side) and the layout did not: the
// box stood where it stood, and an author `margin-block: 0` lost to the
// user-agent sheet's physical margin, which the cascade says it must beat.
//
// Chromium 158, measured on 16 December 2026 with the control page `lg` of
// note 7751186837 in #1130 (each case in a 400px block with `overflow:
// hidden`, one 20px line) and with the `ls` cases of the same note. The
// values below are that page's answers, the asked column of the task file.
TEST(logical_margins_and_paddings_are_laid_out) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>html,body{margin:0;padding:0}.w{width:400px;position:relative;overflow:hidden;line-height:20px;font-size:16px}</style>
<div class="w" id="w1"><div style="padding-inline-start: 5px"><span>x</span></div></div>
<div class="w" id="w2"><div style="padding-inline: 5px 7px"><span>x</span></div></div>
<div class="w" id="w3"><div style="margin-block: 3px"><span>x</span></div></div>
<div class="w" id="w4"><div style="margin-block-start: 3px"><span>x</span></div></div>
<div class="w" id="w5"><div style="margin-inline-start: 9px"><span>x</span></div></div>
<div class="w" id="w6"><div style="padding-block: 4px"><span>x</span></div></div>
<div class="w" id="w7"><p style="margin-block: 3px"><span>x</span></p></div>
<div class="w" id="w8"><p style="margin-block-start: 0"><span>x</span></p></div>
<div class="w" id="w9"><p class="mb0"><span>x</span></p></div>
<div class="w" id="w10"><blockquote style="margin-inline: 0"><span>x</span></blockquote></div>
<div class="w" id="w11"><h1 style="margin-block: 0"><span>x</span></h1></div>
<div class="w" id="w12"><ul id="u12" style="padding-inline-start: 5px"><li id="l12">x</li></ul></div>
<div class="w" id="w13"><ul id="u13" style="margin-block: 3px"><li id="l13">x</li></ul></div>
<div class="w" id="w14"><ul id="u14" style="padding-inline-start: 0"><li id="l14">x</li></ul></div>
<style>.mb0 { margin-block: 0 }</style>
</body></html>)HTML");

    JsInterpreter& js = page.js;
    auto num = [&js](const std::string& expr) { return js.eval(expr).to_number(); };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << "logical box " << what << ": got " << got << "px, want " << want << "px\n";
            assert(false);
        }
    };
    // The place of a node inside the wrapper around its case, the way the
    // control script measures it: its coordinate less the wrapper's.
    auto left_in = [&num](const char* wrapper, const std::string& node) {
        return num("(function(){var w=document.getElementById('" + std::string(wrapper) + "');" +
                   "return (" + node + ").getBoundingClientRect().left - w.getBoundingClientRect().left})()");
    };
    auto top_in = [&num](const char* wrapper, const std::string& node) {
        return num("(function(){var w=document.getElementById('" + std::string(wrapper) + "');" +
                   "return (" + node + ").getBoundingClientRect().top - w.getBoundingClientRect().top})()");
    };

    // `div padding-inline-start: 5px`: its text begins at 5.
    assert_near(left_in("w1", "document.getElementById('w1').firstElementChild.firstElementChild"),
                5, "text left: the div's padding-inline-start");
    // `div padding-inline: 5px 7px`: the same for the two-value shorthand.
    assert_near(left_in("w2", "document.getElementById('w2').firstElementChild.firstElementChild"),
                5, "text left: the div's padding-inline");
    // `div margin-block: 3px`: its top, and the height of the block around it.
    assert_near(top_in("w3", "document.getElementById('w3').firstElementChild"), 3, "div top");
    assert_near(num("document.getElementById('w3').getBoundingClientRect().height"), 26, "div whole");
    // `div margin-block-start: 3px`: only the top side.
    assert_near(top_in("w4", "document.getElementById('w4').firstElementChild"), 3, "div top");
    assert_near(num("document.getElementById('w4').getBoundingClientRect().height"), 23, "div whole");
    // `div margin-inline-start: 9px`: its left and width.
    assert_near(left_in("w5", "document.getElementById('w5').firstElementChild"), 9, "div left");
    assert_near(num("document.getElementById('w5').firstElementChild.getBoundingClientRect().width"),
                391, "div width");
    // `div padding-block: 4px`: its height, and the text 4px down.
    assert_near(num("document.getElementById('w6').firstElementChild.getBoundingClientRect().height"),
                28, "div height");
    assert_near(top_in("w6", "document.getElementById('w6').firstElementChild.firstElementChild"),
                4, "text top");
    // `p margin-block: 3px`: its top beats the sheet's own margin; whole 26.
    assert_near(top_in("w7", "document.getElementById('w7').firstElementChild"), 3, "p top");
    assert_near(num("document.getElementById('w7').getBoundingClientRect().height"), 26, "p whole");
    // `p margin-block-start: 0`: the top is zero and the bottom stays.
    assert_near(top_in("w8", "document.getElementById('w8').firstElementChild"), 0, "p top");
    // `.mb0 { margin-block: 0 }` in a rule of a sheet: the same by the cascade.
    assert_near(top_in("w9", "document.getElementById('w9').firstElementChild"), 0, "p top");
    assert_near(num("document.getElementById('w9').getBoundingClientRect().height"), 20, "p whole");
    // `h1 margin-block: 0`: its top is 0 where the sheet's 16px stood.
    assert_near(top_in("w11", "document.getElementById('w11').firstElementChild"), 0, "h1 top");

    // The `ls` lines the row owns (note 7751186837 in #1130): on a list the
    // page's logical declaration beats the layout sheet's `padding-left:
    // 40px` and `margin: 16px 0`, which #1130 gave the lists.
    assert_near(left_in("w12", "document.getElementById('l12')"), 5, "li left: 5px in");
    assert_near(num("document.getElementById('l12').getBoundingClientRect().width"), 395, "li width");
    assert_near(num("document.getElementById('w13').getBoundingClientRect().height"), 26, "ul whole");
    assert_near(top_in("w13", "document.getElementById('u13')"), 3, "ul top: margin-block 3px");
    assert_near(num("document.getElementById('u13').getBoundingClientRect().height"), 20, "ul height");
    assert_near(top_in("w13", "document.getElementById('l13')"), 3, "li top: the ul's top");
    // The row's promise: a page that takes the indent off its lists with
    // `padding-inline-start: 0` has no indent.
    assert_near(left_in("w14", "document.getElementById('l14')"), 0, "li left: the indent is off");

    // The trial note 7762769115 in #1150: a CSS-wide keyword on a logical
    // margin or padding does to the side what the same keyword on the
    // physical longhand does. `all: revert` on a list gives back the
    // user-agent sheet's margins and indent (16px, 40px), and `margin-block:
    // revert` over an author rule rolls the two block sides back past it.
    TestPage rv(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    rv.load(R"HTML(<!doctype html>
<style>html,body{margin:0;padding:0}.w{width:400px;position:relative;overflow:hidden;line-height:20px;font-size:16px}
.l{margin-block-start:40px}</style>
<div class="w" id="r1"><ul id="ur" style="all: revert"><li id="lr">x</li></ul></div>
<div class="w" id="r2"><div class="l" id="dr" style="margin-block: revert">x</div></div>
</body></html>)HTML");
    JsInterpreter& rjs = rv.js;
    auto rnum = [&rjs](const std::string& expr) { return rjs.eval(expr).to_number(); };
    auto rtop = [&rnum](const char* wrapper, const std::string& node) {
        return rnum("(function(){var w=document.getElementById('" + std::string(wrapper) + "');" +
                    "return (" + node + ").getBoundingClientRect().top - w.getBoundingClientRect().top})()");
    };
    auto rleft = [&rnum](const char* wrapper, const std::string& node) {
        return rnum("(function(){var w=document.getElementById('" + std::string(wrapper) + "');" +
                    "return (" + node + ").getBoundingClientRect().left - w.getBoundingClientRect().left})()");
    };
    assert_near(rtop("r1", "document.getElementById('ur')"), 16, "ul top: all: revert keeps the margin");
    assert_near(rleft("r1", "document.getElementById('lr')"), 40, "li left: all: revert keeps the indent");
    assert_near(rnum("document.getElementById('r1').getBoundingClientRect().height"), 52, "ul whole");
    assert_near(rtop("r2", "document.getElementById('dr')"), 0,
                "div top: margin-block: revert rolls past the author rule");
}
