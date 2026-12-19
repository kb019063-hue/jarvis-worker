// Phase 1212, finding 1212: an inline element's rectangle is the font's own
// height -- the face's ascent and descent, each rounded to a whole pixel --
// and not the line box's height. CSS 2.1 §10.8.1 puts half of the leading
// above the content area and half below, so `line-height` moves the box
// without changing its rectangle.
//
// Chromium 158.0.8127.0, `font: 10px/12px monospace`:
//
//   <span>one</span> in a line of 12        0,0 18.0625 x 11
//   the same span with `line-height: 30px`  0,21 18.0625 x 11
//   the same span with `line-height: 8px`   0,0 18.0625 x 11 (the next line's)
//   the same span with `padding: 3px 0`     0,-3 18.0625 x 17
//   the same span with 2px and 4px borders  0,-2 18.0625 x 17
//   a span holding a 12px block             0,0 800 x 24
//   a 20px span in a 24px line              0,0 12.0469 x 24
//
// The height is the face's and not the layout's, so nothing below writes one
// down where a relation says it: the three line-heights must give the same
// height, and the padded and bordered boxes are that height plus their edges.
// The numbers themselves are pinned by the probe of Phase 1212 §2, which lays
// the same page out in Chromium 158 (`build/reference/measure2.cjs`): a corpus
// page cannot grade an inline element, `--dump-layout` printing an `InlineBox`
// as `w=0 h=0`.
//
// What `main` said before this phase: 12 for the first, 30 for the second, 8
// for the third, 12 for the bordered one -- the line box, and the padding and
// border of a painted inline lost with it.
TEST(an_inline_boxs_rectangle_is_the_fonts_own_height) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  html, body { margin: 0; }
  body { font: 10px/12px monospace; }
</style>
<div id="l12"><span id="s12">one</span></div>
<div id="l30"><span id="s30" style="line-height: 30px">one</span></div>
<div id="l8"><span id="s8" style="line-height: 8px">one</span></div>
<div id="pad"><span id="spad" style="padding: 3px 0">one</span></div>
<div id="bord"><span id="sbord" style="border-top: 2px solid; border-bottom: 4px solid">one</span></div>
<div id="blk"><span id="sblk">one<div id="sblkblock" style="height:12px"></div></span></div>
<div id="big"><span id="sbig" style="font: 20px/24px monospace">one</span></div>
</body></html>)HTML");

    auto num = [&page](const std::string& expr) {
        return static_cast<float>(page.js.eval(expr).to_number());
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << what << ": got " << got << ", want " << want << "\n";
            assert(false);
        }
    };
    auto height = [&num](const char* id) {
        return num("document.getElementById('" + std::string(id) + "').getBoundingClientRect().height");
    };
    auto top_in = [&num](const char* wrapper, const char* id) {
        return num("(function(){var a=document.getElementById('" + std::string(id) +
                   "').getBoundingClientRect(),b=document.getElementById('" + std::string(wrapper) +
                   "').getBoundingClientRect();return a.top-b.top})()");
    };

    // The face's own height, measured rather than written down: the engine's
    // monospace at 10px is not the CI machine's monospace at 10px, and only
    // the relation holds in both.
    const float font_box = height("s12");
    if (!(font_box > 0.0f && font_box < 12.0f)) {
        std::cerr << "the span's rectangle is the line box, not the font's: " << font_box
                  << " for a 12px line\n";
        assert(false);
    }

    // `line-height` does not resize the content area. Where it *stands* in the
    // leading is not asserted: Chromium centres it (`y=21` here) and this
    // engine still puts it at the line's top (`y=12`), which is a row of its
    // own -- the face is the host's, and a rectangle that moves with the face's
    // ascent moves the rectangles landed suites pin (Phase 1212 §5).
    assert_near(height("s30"), font_box, "a span with line-height: 30px");
    assert_near(height("s8"), font_box, "a span with line-height: 8px");

    // The vertical padding and border stand outside the content area, painted
    // spacer or not: 3 above and below, and 2 and 4 from the borders.
    assert_near(height("spad"), font_box + 6.0f, "a span with padding: 3px 0");
    assert_near(height("sbord"), font_box + 6.0f, "a span with 2px and 4px borders");
    assert_near(top_in("pad", "spad"), -3.0f, "padding's top edge");
    assert_near(top_in("bord", "sbord"), -2.0f, "the border's top edge");

    // A block-level box inside the inline: the inline's rectangle is the
    // block's 12 and a line of the inline, 12 and 12 -- which is 24 in both
    // engines, and no part of it is the face's.
    assert_near(height("sblk"), 24.0f, "a span holding a 12px block");
    assert_near(top_in("blk", "sblk"), 0.0f, "the span holding a block starts at the line");

    // A larger face is a larger content area, whatever the line-height is:
    // `sbig` is a 20px face in a 24px line, and its box is the face's 24 and
    // not the line's, which is the same number here by accident, so only the
    // relation is asserted.
    if (!(height("sbig") > font_box)) {
        std::cerr << "a 20px span is no taller than a 10px one: " << height("sbig")
                  << " against " << font_box << "\n";
        assert(false);
    }

    // The offset a page reads is the rectangle it reads, rounded.
    assert_near(num("document.getElementById('s12').offsetHeight"), std::round(font_box),
                "offsetHeight");
}
