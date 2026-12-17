// Phase 1146, finding 1146: a `blockquote` is indented 40px on each side and
// has 16px above and below, and a `pre` has 16px above and below, in layout.
//
// HTML §Rendering: `blockquote { margin: 1em 40px }` and `pre { margin: 1em 0 }`
// (1em is 16px here). Before the phase the layout sheet made both blocks and
// gave them no margin, so a quotation was drawn at the page's edge and a block of
// code touched the text above it.
//
// Chromium 158, measured on 15 December 2026 with `body { margin: 0; font:
// 16px/20px monospace }` and `div`s for the neighbours (a `p` has its own margin,
// which is another row's): the quotation is 36px down and 40px in, 720px wide,
// the block after it 16px below it (the quotation is the width of its block less 80px); the `pre` is 16px below the block before it;
// a quotation inside a quotation is 80px in, and the two margins collapse.
TEST(a_blockquote_and_a_pre_have_the_standards_margins) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
</style>
<div id="p">x</div>
<blockquote id="b">one</blockquote>
<div id="q">y</div>
<pre id="pr">two</pre>
<div id="r">z</div>
<blockquote id="bb"><blockquote id="bi">deep</blockquote></blockquote>
</body></html>)HTML");

    auto rect = [&page](const char* id, const char* side) {
        const std::string script =
            "document.getElementById('" + std::string(id) + "').getBoundingClientRect()." + side;
        return page.js.eval(script).to_number();
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << "block " << what << ": got " << got << "px, want " << want << "px\n";
            assert(false);
        }
    };

    // The quotation: 16px above it (under the one-line div), 40px in, 720px wide.
    assert_near(rect("b", "top"), 36, "blockquote top: its 16px margin");
    assert_near(rect("b", "left"), 40, "blockquote left: its 40px margin");
    // Its width is the page's less the two 40px margins, whatever the viewport is.
    assert_near(rect("b", "width"), rect("p", "width") - 80, "blockquote width: 40px either side");
    // The block after it is 16px below it.
    assert_near(rect("q", "top"), 72, "div after a blockquote: its 16px margin");
    // A pre has a vertical margin and no horizontal one.
    assert_near(rect("pr", "top"), 108, "pre top: its 16px margin");
    assert_near(rect("pr", "left"), 0, "pre left: no horizontal margin");
    assert_near(rect("r", "top"), 144, "div after a pre: its 16px margin");
    // A quotation in a quotation is indented twice, and the margins collapse.
    assert_near(rect("bb", "top"), 180, "nested blockquote top: margins collapse");
    assert_near(rect("bi", "left"), 80, "nested blockquote left: two margins");
}
