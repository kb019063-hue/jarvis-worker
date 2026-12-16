// Phase 1130, finding 1130: a list has the margins and the indent the HTML
// standard gives it in layout, not two bare lines at the page's edge.
//
// HTML §Rendering: `ul` and `ol` have a block's margins, 1em (16px) above and
// below, and their indent is `padding-inline-start: 40px`; a list inside a list
// has no vertical margin. Before the phase the layout sheet made `ul`, `ol` and
// `li` blocks and gave them neither the margin nor the padding.
//
// Chromium 158, measured on 11 December 2026 with `body { margin: 0; font:
// 16px/20px monospace }` (so a line is 20px in both engines): the list is 16px
// from the top, each item 40px in, a nested item 80px in with no margin above
// it, and the list after it 16px below it.
TEST(a_list_has_the_standards_indent_in_layout) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
</style>
<ul id="u"><li id="a">one<ul id="n"><li id="na">deep</li></ul></li><li id="b">two</li></ul>
<ol id="o"><li id="c">three</li></ol>
<p id="p">x</p>
<ul id="e"></ul>
</body></html>)HTML");

    auto rect = [&page](const char* id, const char* side) {
        const std::string script =
            "document.getElementById('" + std::string(id) + "').getBoundingClientRect()." + side;
        return page.js.eval(script).to_number();
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << "list " << what << ": got " << got << "px, want " << want << "px\n";
            assert(false);
        }
    };

    // The list's margin: 16px above it, and the list is 60px high (three lines).
    assert_near(rect("u", "top"), 16, "ul top: its 16px margin");
    assert_near(rect("u", "height"), 60, "ul height: three lines");
    // The indent: an item is 40px in, and a nested item 80px in.
    assert_near(rect("a", "left"), 40, "li left: the ul's 40px padding");
    assert_near(rect("na", "left"), 80, "nested li left: two paddings");
    // A list inside a list has no vertical margin: it starts under its item's line.
    assert_near(rect("n", "top"), 36, "nested ul top: no margin above it");
    assert_near(rect("b", "top"), 56, "second li top");
    // The ol after the ul is 16px below it, and its items are indented too.
    assert_near(rect("o", "top"), 92, "ol top: the ul's 16px margin below");
    assert_near(rect("c", "left"), 40, "ol li left");
    // The paragraph after the ol is 16px below it (a `p` has its own margin,
    // which is not this phase's to change).
    assert_near(rect("p", "top"), 128, "p top after the ol");
}
