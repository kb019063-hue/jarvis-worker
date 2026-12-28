// Phase 1113, finding 1113: a table box's `height` is a minimum over the rows
// it lays out, not an exact height, and an empty table keeps it.
//
// CSS 2.1 §17.5.3: the height of a table is the greater of the value
// specified for the `height` property and the minimum height required by its
// rows, so a specified height never compresses the rows region. §17.6.2 puts
// the table box inside the wrapper box, which is what `getBoundingClientRect()`
// reports.
//
// Chromium 158.0.8127.0, measured on 11 December 2026 with `body { margin: 0 }`
// and `font: 16px/20px monospace`: an empty table with `height: 10px` is 10px
// high, one with `width: 40px; height: 12px` is 40px by 12px, and one holding
// a single line of text with `height: 10px` is 20px high — the row, not the
// specified 10px. The same table with no `height` is 20px, which is the
// control: the rows region was already measured correctly. `border-spacing`
// and cell padding are 0 on this page so the numbers are about the rows
// region itself; the default 2px spacing and 1px cell padding are not what
// this row is about. Without the padding override Chromium reports 22px for
// one line and 44px for two (Phase 1112).
//
// The page is loaded into a document with no tree yet (`TestPage::Built`): the
// parser appends the `<html>` element it builds, and a document that already
// has one would keep the stale element as `document.documentElement`, leaving
// the parsed content out of the layout tree entirely.
TEST(a_table_boxs_height_is_a_minimum_over_its_rows) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
  .w { width: 300px; }
  table { border-spacing: 0; }
  td { padding: 0; }
</style>
<div class="w"><table id="empty" style="height: 10px"></table></div>
<div class="w"><table id="sized" style="width: 40px; height: 12px"></table></div>
<div class="w"><table id="one-line" style="height: 10px"><tr><td>x</td></tr></table></div>
<div class="w"><table id="two-lines" style="height: 10px"><tr><td>x</td></tr><tr><td>y</td></tr></table></div>
<div class="w"><table id="automatic"><tr><td>x</td></tr></table></div>
<div class="w"><table id="border-box" style="height: 10px; box-sizing: border-box; padding: 4px"></table></div>
</body></html>)HTML");

    auto rect = [&page](const char* id, const char* side) {
        const std::string script =
            "document.getElementById('" + std::string(id) + "').getBoundingClientRect()." + side;
        return page.js.eval(script).to_number();
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << "table " << what << ": got " << got << "px, want " << want << "px\n";
            assert(false);
        }
    };

    // An empty table has no rows region to measure, so the specified height is
    // the only thing that gives it a height at all.
    assert_near(rect("empty", "height"), 10, "empty table with height: 10px");
    assert_near(rect("sized", "height"), 12, "empty table with width: 40px; height: 12px");
    assert_near(rect("sized", "width"), 40, "empty table with width: 40px");

    // One line needs 20px: a specified 10px is a floor, not a cap.
    assert_near(rect("one-line", "height"), 20, "one-line table with height: 10px");
    assert_near(rect("two-lines", "height"), 40, "two-line table with height: 10px");

    // The control: the same table with no `height` was already 20px.
    assert_near(rect("automatic", "height"), 20, "one-line table without a height");

    // `border-box` subtracts the padding before the floor is applied, so the
    // specified 10px is still the outer height.
    assert_near(rect("border-box", "height"), 10, "empty table with height: 10px; box-sizing: border-box; padding: 4px");
}
